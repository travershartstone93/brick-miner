#include "gir_annotations.hpp"
#include <algorithm>
#include <charconv>
#include <regex>

namespace gir_annotation {
std::string_view attr(pugi::xml_node node, const char *name) { return node.attribute(name).value(); }

bool identifier(std::string_view text) {
  return !text.empty() && (std::isalpha(static_cast<unsigned char>(text.front())) || text.front() == '_') &&
      std::all_of(text.begin(),text.end(),[](unsigned char c){ return std::isalnum(c) || c == '_'; });
}

J location(pugi::xml_node node, const std::string &member, const std::vector<std::size_t> &breaks) {
  const auto offset = node.offset_debug();
  auto result = object({{"member",member}});
  if (offset >= 0)
    result["xml_line"] = Json::UInt64(std::upper_bound(breaks.begin(),breaks.end(),
        static_cast<std::size_t>(offset)) - breaks.begin() + 1);
  if (node.attribute("filename")) result["supplier_file"] = node.attribute("filename").value();
  if (node.attribute("line")) result["supplier_line"] = node.attribute("line").value();
  return result;
}

namespace {
J claim(const std::string &status, const J &value = {}, const std::string &basis = {}) {
  auto result = object({{"status",status}});
  if (!value.isNull()) result["value"] = value;
  if (!basis.empty()) result["basis"] = basis;
  return result;
}

J flag(pugi::xml_node node,const char *name) {
  if (!node.attribute(name)) return claim("unknown");
  const auto s = attr(node,name);
  if (s == "0" || s == "1") return claim("explicit",s == "1",name);
  return claim("contradiction",std::string(s),name);
}

J decimal_attr(pugi::xml_node node, const char *name) {
  if (!node.attribute(name)) return claim("unknown");
  const auto s = attr(node,name);
  std::uint64_t number = 0;
  const auto parsed = std::from_chars(s.data(),s.data()+s.size(),number);
  if (parsed.ec != std::errc{} || parsed.ptr != s.data()+s.size())
    return claim("contradiction",std::string(s),name);
  return claim("explicit",Json::UInt64(number),name);
}

J merged_flag(pugi::xml_node node, const char *name, bool use_legacy, bool default_value) {
  auto primary = flag(node,name);
  const auto legacy = use_legacy ? flag(node,"allow-none") : claim("unknown");
  if (legacy["status"] == "contradiction") return legacy;
  if (legacy["status"] == "explicit") {
    if (primary["status"] == "explicit" && primary["value"] != legacy["value"])
      return claim("contradiction",array({primary,legacy}),"disagreeing modern and legacy claims");
    if (primary["status"] == "unknown") return legacy;
  }
  if (primary["status"] == "unknown") return claim("parser_default",default_value,parser_policy);
  return primary;
}

J doc(pugi::xml_node node, const std::string &member, const std::vector<std::size_t> &breaks) {
  const auto field = node.child("doc");
  if (!field) return claim("unknown");
  const std::string text = field.child_value();
  return object({{"status","explicit"},{"value",text},{"location",location(field,member,breaks)}});
}

J role(pugi::xml_node node, const std::string &member, const std::vector<std::size_t> &breaks) {
  const std::string kind = node.name();
  const auto is_return = kind == "return-value";
  auto direction = is_return ? claim("explicit","return","return-value") :
      node.attribute("direction") ? claim("explicit",node.attribute("direction").value(),"direction") :
      claim("parser_default","in",parser_policy);
  if (!is_return && direction["value"] != "in" && direction["value"] != "out" && direction["value"] != "inout")
    direction["status"] = "contradiction";
  const bool out = direction["value"] == "out" || direction["value"] == "inout";
  auto transfer = node.attribute("transfer-ownership") ?
      claim("explicit",node.attribute("transfer-ownership").value(),"transfer-ownership") : claim("unknown");
  if (transfer["status"] == "explicit" && transfer["value"] != "none" &&
      transfer["value"] != "full" && transfer["value"] != "container")
    transfer["status"] = "contradiction";
  const auto array_type = node.child("array"), typed = array_type ? array_type : node.child("type");
  auto annotation = object({{"name",is_return ? "$return" : node.attribute("name").value()},
      {"kind",kind},{"direction",direction},{"ownership",transfer},
      {"c_type",typed.attribute("c:type").value()},{"gir_type",typed.attribute("name").value()},
      {"nullable",merged_flag(node,"nullable",!is_return && !out,false)},
      {"optional",is_return ? claim("not_applicable") : merged_flag(node,"optional",out,false)},
      {"caller_allocates",flag(node,"caller-allocates")},{"scope",node.attribute("scope").value()},
      {"closure",decimal_attr(node,"closure")},{"destroy",decimal_attr(node,"destroy")},
      {"skip",flag(node,"skip")},{"doc",doc(node,member,breaks)},{"location",location(node,member,breaks)}});
  if (array_type) {
    const bool c_array = !array_type.attribute("name");
    auto zero = flag(array_type,"zero-terminated");
    const auto length = decimal_attr(array_type,"length"), size = decimal_attr(array_type,"fixed-size");
    if (zero["status"] == "unknown" && c_array)
      zero = claim("parser_default",!array_type.attribute("length") && !array_type.attribute("fixed-size"),parser_policy);
    annotation["array"] = object({{"c_array",c_array},{"element_gir_type",array_type.child("type").attribute("name").value()},
        {"element_c_type",array_type.child("type").attribute("c:type").value()},{"termination",zero},
        {"length_index",length},{"fixed_size",size},{"location",location(array_type,member,breaks)}});
  }
  return annotation;
}

void link_length(J &item, const J &regular_parameters, const J &all_parameters) {
  if (!item.isMember("array")) return;
  auto &array = item["array"];
  auto &length = array["length_index"];
  if (length["status"] != "explicit") return;
  const auto index = length["value"].asUInt64();
  if (index >= regular_parameters.size()) {
    length = claim("contradiction",length["value"],"length index outside non-instance parameters");
    return;
  }
  const auto parameter_index = regular_parameters[static_cast<Json::ArrayIndex>(index)].asUInt();
  if (item["c_argument_index"] == parameter_index) {
    length = claim("contradiction",length["value"],"array references itself as its length");
    return;
  }
  length["resolved_parameter"] = object({{"name",all_parameters[parameter_index]["name"]},
      {"c_argument_index",parameter_index},{"index_excludes_instance_parameter",true}});
}

std::string type_words(std::string_view input) {
  std::string text;
  static const std::regex type(R"(^[[:space:]]*[[:alpha:]_][[:alnum:]_[:space:]*]*$)");
  const std::string raw(input);
  if (!std::regex_match(raw,type)) return {};
  bool space = false;
  for (unsigned char c : input) {
    if (std::isspace(c)) space = !text.empty();
    else {
      if (space && c != '*' && text.back() != '*') text += ' ';
      text += char(c);
      space = false;
    }
  }
  return text;
}

Strings prototype(std::string_view signature) {
  const auto split = signature.find('(');
  if (split == signature.npos || !signature.ends_with(')')) return {};
  const auto result = type_words(signature.substr(0,split));
  if (result.empty()) return {};
  Strings types{result};
  auto args = signature.substr(split+1,signature.size()-split-2);
  if (args.empty() || args == "void") return types;
  while (!args.empty()) {
    const auto end = args.find(',');
    auto argument = type_words(args.substr(0,end));
    if (argument.empty()) return {};
    types.push_back(std::move(argument));
    if (end == args.npos) break;
    args.remove_prefix(end+1);
  }
  return types;
}

bool marked_contradiction(const J &value) {
  if (value.isObject() && value["status"] == "contradiction") return true;
  if (value.isObject() || value.isArray())
    for (const auto &item : value)
      if (marked_contradiction(item)) return true;
  return false;
}
} // namespace

J facts(pugi::xml_node node, const std::string &member, const std::vector<std::size_t> &breaks) {
  auto params = array(), regular = array();
  bool unsupported_parameter = false;
  for (const auto parameter : node.child("parameters").children()) {
    const std::string_view kind = parameter.name();
    if (kind != "parameter" && kind != "instance-parameter") {
      if (parameter.type() == pugi::node_element) unsupported_parameter = true;
      continue;
    }
    if (parameter.child("varargs")) unsupported_parameter = true;
    if (kind == "parameter") regular.append(params.size());
    auto value = role(parameter,member,breaks);
    value["c_argument_index"] = params.size();
    params.append(std::move(value));
  }
  auto result = role(node.child("return-value"),member,breaks);
  for (auto &parameter : params) link_length(parameter,regular,params);
  link_length(result,regular,params);
  auto aliases = object();
  for (const auto *field : {"moved-to","shadowed-by","shadows","renamed-to"})
    if (node.attribute(field)) aliases[field] = node.attribute(field).value();
  return object({{"name",node.attribute("name").value()},{"node_kind",node.name()},
      {"location",location(node,member,breaks)},{"source_position",location(node.child("source-position"),member,breaks)},
      {"introspectable",flag(node,"introspectable")},{"throws",flag(node,"throws")},{"aliases",aliases},
      {"unsupported_parameter_shape",unsupported_parameter},{"return",result},{"parameters",params},
      {"doc",doc(node,member,breaks)}});
}

J match_abi(const J &lead, const J &annotation, bool unique_archive_basename) {
  auto abi = object({{"status","unknown"},{"header_signature",lead["signature"]},
      {"header_canonical_signature",lead["canonical_signature"]},{"gir_types",array()}});
  if (annotation["introspectable"]["value"] == false)
    return object({{"status","excluded"},{"reason","gir_not_introspectable"}});
  if (annotation["unsupported_parameter_shape"].asBool())
    return object({{"status","excluded"},{"reason","unsupported_gir_parameter_shape"}});
  if (marked_contradiction(annotation))
    return object({{"status","contradiction"},{"reason","gir_metadata_conflict"}});
  const auto observed = prototype(lead["signature"].asString());
  if (observed.empty()) {
    abi["reason"] = "unsupported_declarator";
    return abi;
  }
  if (annotation["source_position"].isMember("supplier_file")) {
    const auto source = annotation["source_position"]["supplier_file"].asString();
    const auto packaged = lead["member"].asString();
    const auto line = annotation["source_position"]["supplier_line"].asString();
    const bool same_line = line == lead["line"].asString();
    const bool direct = !source.empty() && (packaged == source || packaged.ends_with("/"+source));
    const bool relocated = unique_archive_basename && same_line && !source.empty() &&
        Path(source).filename() == Path(packaged).filename();
    if ((!direct && !relocated) || (!line.empty() && !same_line)) {
      abi["status"] = "contradiction";
      abi["reason"] = "gir_source_position_differs";
      return abi;
    }
    abi["source_position_join"] = direct ? "same_relative_header" : "unique_packaged_basename_at_same_line";
  }
  Strings projected{type_words(annotation["return"]["c_type"].asString())};
  for (const auto &parameter : annotation["parameters"])
    projected.push_back(type_words(parameter["c_type"].asString()));
  if (annotation["throws"]["value"] == true) {
    projected.push_back("GError**");
    abi["implicit_error_type"] = "GError**";
  }
  abi["gir_types"] = string_array(projected);
  if (std::find(projected.begin(),projected.end(),"") != projected.end()) {
    abi["reason"] = "gir_c_type_missing_or_unsupported";
    return abi;
  }
  if (observed != projected) {
    abi["status"] = observed.size() == projected.size() ? "unresolved" : "contradiction";
    abi["reason"] = observed.size() == projected.size() ? "c_type_spelling_differs" : "c_argument_count_differs";
    return abi;
  }
  abi["status"] = "exact_c_prototype";
  abi["runtime_abi"] = "unmeasured";
  return abi;
}
}
