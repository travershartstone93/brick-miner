#include "measurement_discovery.hpp"
#include "upstream_documentation.hpp"
#include "pilot.hpp"
#include <limits>
#include <regex>
#include <sstream>
#include <tuple>

namespace v5 {
namespace {
constexpr unsigned max_witnesses = 12;
constexpr unsigned alias_window = 96;

using Lines = std::vector<std::string>;
Lines lines_of(const std::string &text) {
  std::istringstream in(text);
  Lines result(1); // Physical source lines are one-based.
  for (std::string line; std::getline(in, line);)
    result.push_back(std::move(line));
  return result;
}

const std::string &at(const Lines &lines, unsigned number) {
  check(number > 0 && number < lines.size(), "Measured API source line outside header");
  return lines[number];
}

std::string range_extent(const std::string &end) {
  static const std::regex expression(R"(\{\s*return\s+begin\(\)\s*\+\s*([A-Za-z_][A-Za-z0-9_]*)\(\);\s*\}\s*$)");
  std::smatch match;
  return std::regex_search(end, match, expression) ? match[1].str() : "";
}

std::string iterator_alias(const J &method) {
  static const std::regex prototype(R"(([A-Za-z_][A-Za-z0-9_]*) \(\) const(?: noexcept)?)");
  const auto signature = method["signature"].asString();
  std::smatch match;
  return std::regex_match(signature, match, prototype) ? match[1].str() : "";
}

bool integer_extent(const J &method) {
  static const std::regex prototype(R"((?:qsizetype|size_t|std::size_t|ptrdiff_t|std::ptrdiff_t|int|unsigned int|long|unsigned long) \(\) const(?: noexcept)?)");
  return std::regex_match(method["signature"].asString(), prototype);
}

unsigned char_alias_line(const Lines &lines, unsigned begin, const std::string &alias) {
  const std::regex declaration("^\\s*(?:typedef\\s+const\\s+char\\s*\\*\\s*" + alias +
                              "|using\\s+" + alias + "\\s*=\\s*const\\s+char\\s*\\*)\\s*;\\s*$");
  unsigned found = 0;
  for (unsigned i = begin > alias_window ? begin - alias_window : 1; i < begin; ++i) {
    if (!std::regex_match(at(lines,i),declaration))
      continue;
    if (found)
      return 0;
    found = i;
  }
  return found;
}

J site(const J &row, const Lines &lines, const std::string &member, const J &pin) {
  const auto line = row["line"].asUInt();
  const auto &text = at(lines,line);
  return object({{"member",member},{"member_sha256",pin},{"line",line},
      {"column",row["column"]},{"line_sha256",sha(text)},{"source_line",text},
      {"owner",row["owner"]},{"symbol",row["symbol"]},{"signature",row["signature"]},{"kind",row["kind"]}});
}

bool named_at(const J &row, const Lines &lines, const std::string &name) {
  const auto &line = at(lines,row["line"].asUInt());
  const auto column = row["column"].asUInt();
  return column > 0 && column <= line.size() && line.compare(column - 1, name.size() + 1, name + "(") == 0;
}

J byte_witness(const std::string &member, const J &pin, const Lines &lines,
               const J &begin, const J &end, const J &extent) {
  const auto &owner = end["owner"];
  if (owner.asString().empty() || begin["owner"] != owner || extent["owner"] != owner ||
      begin["kind"] != "CXXMethod" || end["kind"] != "CXXMethod" || extent["kind"] != "CXXMethod" ||
      begin["symbol"] != owner.asString() + "::begin" || end["symbol"] != owner.asString() + "::end" ||
      begin["signature"] != end["signature"] || !integer_extent(extent))
    return {};
  const auto first = begin["line"].asUInt(), last = end["line"].asUInt();
  if (first >= last || last - first > alias_window)
    return {};
  const auto alias = iterator_alias(end), extent_name = range_extent(at(lines,last));
  if (alias.empty() || extent_name.empty() || extent["symbol"] != owner.asString() + "::" + extent_name)
    return {};
  const auto alias_line = char_alias_line(lines,first,alias);
  if (!alias_line || std::numeric_limits<unsigned char>::digits != 8)
    return {};
  if (!named_at(begin,lines,"begin") || !named_at(end,lines,"end") || !named_at(extent,lines,extent_name))
    return {};
  const auto &type = at(lines,alias_line);
  return object({{"rule","const_char_pointer_range_extent"},{"unit","byte"},
      {"extent",site(extent,lines,member,pin)},{"begin",site(begin,lines,member,pin)},
      {"end",site(end,lines,member,pin)},
      {"iterator_alias",object({{"line",alias_line},{"line_sha256",sha(type)},{"source_line",type}})}});
}

// Keep matching confined to short definitions at scanner-identified declaration sites.
struct Definition {
  std::string parameters, body;
  J fragment;
};

Definition definition(const Lines &lines, const J &row, const std::string &result_type) {
  const auto first = row["line"].asUInt();
  const auto symbol = row["symbol"].asString(), owner = row["owner"].asString();
  if (owner.empty() || !symbol.starts_with(owner + "::"))
    return {};
  const auto name = symbol.substr(owner.size() + 2);
  const auto declaration = result_type + " " + symbol;
  if (!at(lines,first).starts_with(declaration + "(") || !named_at(row,lines,name))
    return {};
  std::string text;
  for (unsigned i = first; i < lines.size() && i - first < 10; ++i) {
    text += lines[i] + "\n";
    const auto open = text.find('{',declaration.size());
    const auto semicolon = text.find(';',declaration.size());
    if (semicolon < open)
      return {};
    const auto close = open == std::string::npos ? open : text.find('}',open + 1);
    if (close != std::string::npos)
      return {text.substr(declaration.size(),open - declaration.size()),text.substr(open + 1,close - open - 1),
          object({{"first_line",first},{"last_line",i},{"source_sha256",sha(text)},{"source",text}})};
  }
  return {};
}

std::string utf_string_result(const J &method) {
  const auto signature = method["signature"].asString();
  for (const auto *type : {"std::u16string","std::u32string"})
    if (signature == std::string(type) + " () const")
      return type;
  return {};
}

J conversion_shape(const Lines &lines, const Definition &conversion, bool utf32) {
  static const std::regex const_receiver(R"(\(\) const\s*)");
  static const std::regex copy_units(
      R"(\s*return\s+std::u16string\(reinterpret_cast<const char16_t\s*\*>\(\w+\(\)\),\s*\w+\(\)\);\s*)");
  static const std::regex converted_units(
      R"(\s*std::u32string\s+(\w+)\((\w+)\(\),\s*char32_t\(0\)\);)"
      R"(\s*const\s+(\w+)\s+(\w+)\s*=\s*(\w+)\(reinterpret_cast<const char16_t\s*\*>\(\w+\(\)\),\s*\2\(\),\s*\1\.data\(\)\);)"
      R"(\s*\1\.resize\(\4\);\s*return\s+\1;\s*)");
  if (!std::regex_match(conversion.parameters,const_receiver))
    return {};
  if (!utf32)
    return std::regex_match(conversion.body,copy_units) ? object({{"kind","copies_utf16_units"}}) : J();

  std::smatch match;
  if (!std::regex_match(conversion.body,match,converted_units))
    return {};
  const std::regex helper("\\s*static\\s+" + match[3].str() + "\\s+" + match[5].str() +
      "\\(const char16_t\\s*\\*\\s*\\w+,\\s*" + match[3].str() + "\\s+\\w+,\\s*char32_t\\s*\\*\\s*\\w+\\);\\s*");
  unsigned found = 0;
  for (unsigned i = 1; i < conversion.fragment["first_line"].asUInt(); ++i) {
    if (std::regex_match(lines[i],helper)) {
      if (found)
        return {};
      found = i;
    }
  }
  return found ? object({{"kind","transcodes_utf16_into_utf32_elements"},{"helper_declaration_line",found},
      {"helper_declaration",lines[found]},{"helper_declaration_sha256",sha(lines[found])}}) : J();
}

J composition_witness(const std::string &member, const J &pin, const Lines &lines,
                      const J &convert, const J &consumer) {
  const auto type = utf_string_result(convert), owner = convert["owner"].asString();
  if (type.empty() || owner.empty() || convert["kind"] != "CXXMethod" || consumer["kind"] != "CXXMethod" ||
      consumer["owner"] != owner || consumer["signature"] != owner + " (const " + type + " &)")
    return {};
  const bool utf32 = type == "std::u32string";
  const auto conversion = definition(lines,convert,type);
  const auto shape = conversion_shape(lines,conversion,utf32);
  if (shape.isNull())
    return {};
  const auto use = definition(lines,consumer,owner);
  const std::regex argument("\\(const " + type + "\\s*&\\s*(\\w+)\\)\\s*");
  std::smatch match;
  if (!std::regex_match(use.parameters,match,argument))
    return {};
  const auto receiver = match[1].str();
  const std::regex length_use("\\s*return\\s+\\w+\\(" + receiver +
      "\\.data\\(\\),\\s*\\w+\\(" + receiver + "\\.size\\(\\)\\)\\);\\s*");
  if (!std::regex_match(use.body,length_use))
    return {};
  return object({{"rule","utf_string_conversion_then_element_count"},
      {"unit",utf32 ? "unicode_code_point" : "utf16_code_unit"},
      {"condition",utf32 ? "Well-formed UTF-16 and conversion preserves one UTF-32 element per decoded scalar."
                         : "Counts UTF-16 units; a supplementary scalar can occupy two units."},
      {"input_representation","utf16_code_units"},{"intermediate_type",type},
      {"intermediate_element_unit",utf32 ? "utf32_code_unit" : "utf16_code_unit"},
      {"conversion",object({{"declaration",site(convert,lines,member,pin)},{"definition",conversion.fragment},
                             {"shape",shape}})},
      {"element_count",object({{"receiver_type",type},{"member_function","size"},
          {"evidence_kind","signed_typed_call_site_and_standard_string_element_extent"},
          {"usage_declaration",site(consumer,lines,member,pin)},{"usage_definition",use.fragment}})}});
}

J compositions(const J &declarations, const std::map<std::string, std::string> &headers,
               const std::string &scope, const J &pins) {
  using Key = std::pair<std::string,std::string>;
  std::map<Key,std::vector<const J *>> methods;
  for (const auto &row : declarations)
    if (row["kind"] == "CXXMethod")
      methods[{row["member"].asString(),row["owner"].asString()}].push_back(&row);
  auto found = array();
  std::set<std::tuple<std::string,std::string,std::string>> seen;
  for (const auto &convert : declarations) {
    const auto type = utf_string_result(convert);
    if (type.empty() || convert["kind"] != "CXXMethod")
      continue;
    const auto file = convert["member"].asString(), owner = convert["owner"].asString();
    const auto full = scope + "/" + file;
    const auto key = std::make_tuple(file,convert["symbol"].asString(),type);
    if (seen.contains(key))
      continue;
    const auto lines = lines_of(headers.at(file));
    for (const auto *use : methods.at({file,owner})) {
      const auto proof = composition_witness(full,pins[full],lines,convert,*use);
      if (proof.isNull())
        continue;
      found.append(proof);
      seen.insert(key);
      break;
    }
    if (found.size() == max_witnesses)
      break;
  }
  return found;
}

J screen(const J &request, const J &witnesses, unsigned raw_matches) {
  auto evidence = array();
  unsigned matches = 0;
  for (auto item : witnesses) {
    const bool fits = item["unit"] == request["unit"]["id"];
    matches += fits;
    item["relation_to_requested_unit"] = fits ? "matches" : "different_unit";
    evidence.append(std::move(item));
  }
  return object({{"schema",legacy_measurement_screen_schema},{"request",request},{"raw_ranked_matches",raw_matches},
      {"state",matches ? "plausible_unit_lead" : "measurement_evidence_gap"},
      {"matching_unit_leads",matches},{"signed_unit_witnesses",evidence},
      {"scope","Bounded static recognition of octet extents from signed C++ pointer ranges. Other measures require their own evidence."},
      {"unresolved",matches
          ? array({"record adapter and exact per-input ordering", "runtime ABI and behavior"})
          : array({"no supported signed declaration establishes the requested quantity",
                   "lexical hits do not establish a measured unit"})},
      {"qualification_authorized",false}});
}

J composition_screen(const J &request, const J &direct, const J &composed, unsigned raw_matches) {
  auto result = screen(request,direct,raw_matches);
  result["schema"] = measurement_screen_schema;
  auto links = array();
  unsigned matches = 0;
  for (auto link : composed) {
    const bool fits = link["unit"] == request["unit"]["id"];
    matches += fits;
    link["relation_to_requested_unit"] = fits ? "conditional_match" : "different_unit";
    links.append(std::move(link));
  }
  result["signed_composition_witnesses"] = links;
  result["matching_composition_leads"] = matches;
  result["matching_unit_leads"] = result["matching_unit_leads"].asUInt() + matches;
  result["scope"] = "Signed static octet extents and bounded UTF string conversion followed by element count.";
  if (matches) {
    result["state"] = "conditional_composition_lead";
    result["unresolved"] = array({"record input encoding and bridge to UTF-16",
        "malformed-input behavior","runtime ABI and conversion behavior","per-record adapter and ordering"});
  }
  return result;
}
} // namespace

J measurement_request(const J &task, const J &vocabulary, const std::string &vocabulary_pin) {
  const auto &input = task["input"], &output = task["output"];
  const auto unit = output["unit"].asString(), role = output["role"].asString();
  if (task["version"] != "unllm.semantic-task/1" || task["input_type"] != "text/plain" ||
      task["output_type"] != "application/json" || !task["parameters"].empty() ||
      input["port"] != "strings" || input["role"] != "ordered_text_records" || input["cardinality"] != "sequence" ||
      output["port"] != "integers" || output["cardinality"] != "per_input_item" ||
      !((unit == "byte" && role == "record_byte_length") ||
        (unit == "unicode_code_point" && role == "record_code_point_length")))
    return {};
  const auto &quantity = vocabulary["units"][unit], &measure = vocabulary["roles"][role];
  const auto &items = vocabulary["cardinalities"]["per_input_item"];
  check(quantity.isString() && measure.isString() && items.isString(),
        "Measured request lacks typed unit, role or cardinality in the pinned vocabulary");
  return object({{"vocabulary_sha256",vocabulary_pin},{"typed_task_sha256",compact_hash(task)},
      {"unit",object({{"id",unit},{"description",quantity}})},
      {"role",object({{"id",role},{"description",measure}})},
      {"cardinality",object({{"id","per_input_item"},{"description",items}})},
      {"input_encoding",input.isMember("domain") ? object({{"state","domain_declared"},{"domain",input["domain"]}})
                                                 : object({{"state","unspecified"}})}});
}

J screen_measurements(const J &request, const J &declarations,
                      const std::map<std::string, std::string> &headers,
                      const std::string &scope, const J &pins, unsigned raw_matches,
                      std::string_view schema) {
  using Key = std::tuple<std::string,std::string,std::string>;
  std::map<Key,std::vector<const J *>> methods;
  for (const auto &row : declarations)
    if (row["kind"] == "CXXMethod")
      methods[{row["member"].asString(),row["owner"].asString(),row["name"].asString()}].push_back(&row);
  auto witnesses = array();
  std::set<std::pair<std::string,std::string>> witnessed;
  std::map<std::string,Lines> line_cache;
  for (const auto &row : declarations) {
    if (row["kind"] != "CXXMethod" || row["name"] != "end" || iterator_alias(row).empty())
      continue;
    const auto member = row["member"].asString(), owner = row["owner"].asString();
    const auto pos = line_cache.find(member);
    const auto &lines = pos == line_cache.end() ? line_cache.emplace(member,lines_of(headers.at(member))).first->second
                                               : pos->second;
    const auto extent_name = range_extent(at(lines,row["line"].asUInt()));
    if (extent_name.empty() || witnessed.contains({member,owner}))
      continue;
    const auto begin = methods.find({member,owner,"begin"}), extent = methods.find({member,owner,extent_name});
    if (begin == methods.end() || extent == methods.end())
      continue;
    const auto full = scope + "/" + member;
    for (const auto *origin : begin->second)
      for (const auto *count : extent->second) {
        auto item = byte_witness(full,pins[full],lines,*origin,row,*count);
        if (!item.isNull() && witnessed.emplace(member,owner).second)
          witnesses.append(std::move(item));
      }
    if (witnesses.size() == max_witnesses)
      break;
  }
  if (schema == legacy_measurement_screen_schema)
    return screen(request,witnesses,raw_matches);
  check(schema == measurement_screen_schema, "Unknown measured API screen schema");
  return composition_screen(request,witnesses,compositions(declarations,headers,scope,pins),raw_matches);
}

void verify_measurement_screen(const J &request, const Path &archive, const J &report, std::string_view schema) {
  if (request.isNull()) {
    check(!report.isMember("measurement_screen"), "Unexpected measured API evidence");
    return;
  }
  const auto &saved = report["measurement_screen"];
  const auto &witnesses = saved["signed_unit_witnesses"], &pins = report["coverage"]["header_sha256"];
  const bool with_composition = schema == measurement_screen_schema;
  check((with_composition || schema == legacy_measurement_screen_schema) && saved["schema"].asString() == schema,
        "Frozen measured API screen schema changed");
  check(witnesses.isArray() && witnesses.size() <= max_witnesses, "Invalid frozen measured API witnesses");
  const auto &links = saved["signed_composition_witnesses"];
  check(!with_composition || (links.isArray() && links.size() <= max_witnesses),
        "Invalid frozen measured API composition witnesses");
  std::set<std::string> members;
  const auto add_member = [&](const J &row) {
    const auto member = row["member"].asString();
    check(!member.empty() && member.starts_with(report["coverage"]["scope"].asString() + "/") &&
          pins[member].isString(), "Measured API witness is outside signed declaration coverage");
    members.insert(member);
  };
  for (const auto &item : witnesses)
    add_member(item["extent"]);
  if (with_composition)
    for (const auto &item : links)
      add_member(item["conversion"]["declaration"]);
  const auto contents = members.empty() ? std::map<std::string,std::string>() : packaged_evidence_members(archive,members);
  auto checked = array();
  std::set<std::pair<std::string,std::string>> seen;
  for (const auto &item : witnesses) {
    const auto &extent = item["extent"];
    const auto name = extent["member"].asString();
    const auto &bytes = contents.at(name);
    check(sha(bytes) == pins[name].asString() && seen.emplace(name,extent["owner"].asString()).second,
          "Measured API witness bytes or owner changed");
    auto proof = byte_witness(name,pins[name],lines_of(bytes),item["begin"],item["end"],extent);
    check(!proof.isNull(), "Frozen measured API witness lacks a signed octet extent");
    checked.append(std::move(proof));
  }
  auto checked_links = array();
  seen.clear();
  if (with_composition)
    for (const auto &item : links) {
      const auto &convert = item["conversion"]["declaration"];
      const auto member = convert["member"].asString();
      const auto &bytes = contents.at(member);
      check(sha(bytes) == pins[member].asString() && seen.emplace(member,convert["symbol"].asString()).second,
            "Measured API composition member or declaration changed");
      auto proof = composition_witness(member,pins[member],lines_of(bytes),convert,item["element_count"]["usage_declaration"]);
      check(!proof.isNull(), "Frozen measured API composition lacks a signed conversion or count use");
      checked_links.append(std::move(proof));
    }
  const auto raw_matches = report["ranking"]["direct_matches"].asUInt();
  const auto expected = with_composition ? composition_screen(request,checked,checked_links,raw_matches)
                                        : screen(request,checked,raw_matches);
  check(dump(saved) == dump(expected),
        "Frozen measured API evidence differs from its typed request or signed witnesses");
}
} // namespace v5
