#include "source_evidence.hpp"

#include <algorithm>
#include <cctype>
#include <dlfcn.h>
#include <regex>
#include <sstream>

namespace numeric_parts::evidence {
namespace {
bool identifier(std::string_view name) {
  static const std::regex form("[A-Za-z_][A-Za-z0-9_]*");
  return std::regex_match(name.begin(),name.end(),form);
}

Location location(const Module &unit,std::string_view text,Node node) {
  const auto line=1+std::count(text.begin(),text.begin()+ts_node_start_byte(node),'\n');
  return {unit.member,unit.digest,static_cast<unsigned>(line)};
}

std::string join_module(const Module &context,std::string type) {
  if (!type.starts_with('.')) return type;
  auto pkg=context.name;
  if (!context.package) {
    const auto dot=pkg.rfind('.');
    if (dot==pkg.npos) return {};
    pkg.resize(dot);
  }
  std::size_t offset=1;
  while (offset<type.size() && type[offset]=='.') {
    const auto dot=pkg.rfind('.');
    if (dot==pkg.npos) return {};
    pkg.resize(dot);
    ++offset;
  }
  if (offset<type.size()) pkg+="."+type.substr(offset);
  return pkg;
}

std::optional<std::pair<std::string,std::string>> import_name(const std::string &piece) {
  static const std::regex alias(R"(^\s*([A-Za-z_][A-Za-z0-9_.]*)(?:\s+as\s+([A-Za-z_][A-Za-z0-9_]*))?\s*$)");
  std::smatch found;
  if (!std::regex_match(piece,found,alias)) return {};
  return std::pair{found[1].str(),found[2].matched?found[2].str():""};
}

void assign_unknown(const Module &unit,Node statement,std::set<std::string> &out,unsigned depth=0) {
  if (depth>8) return;
  const auto tag=kind(statement);
  if (tag=="import_from_statement" || tag=="import_statement") {
    Bindings imports;
    if (read_import(unit,unit.text,statement,imports))
      for (const auto &[local,item]:imports) out.insert(local);
    return;
  }
  if (tag=="assignment" || tag=="augmented_assignment" || tag=="named_expression") {
    const auto left=field(statement,"left");
    if (kind(left)=="identifier") out.insert(view(unit.text,left));
    return;
  }
  if (tag=="function_definition" || tag=="class_definition") {
    out.insert(view(unit.text,field(statement,"name")));
    return;
  }
  for (const auto child:children(statement)) assign_unknown(unit,child,out,depth+1);
}

void bindings(Module &unit) {
  for (const auto outer:children(ts_tree_root_node(unit.tree.get()))) {
    const auto tag=kind(outer);
    if (tag=="import_statement" || tag=="import_from_statement") {
      if (std::ranges::any_of(children(outer),[](Node entry){return kind(entry)=="wildcard_import";}))
        unit.wildcard_import=true;
      Bindings incoming;
      read_import(unit,unit.text,outer,incoming);
      for (const auto &[name,target]:incoming) {
        if (unit.definitions.contains(name) || unit.imports.contains(name)) unit.uncertain.insert(name);
        unit.imports[name]=target;
      }
      continue;
    }
    const auto node=tag=="decorated_definition"?field(outer,"definition"):outer;
    if (kind(node)=="function_definition" || kind(node)=="class_definition") {
      const auto name=view(unit.text,field(node,"name"));
      if (!identifier(name)) continue;
      if (unit.definitions.contains(name) || unit.imports.contains(name)) unit.uncertain.insert(name);
      unit.definitions[name]=Definition{{unit.name,name},location(unit,unit.text,outer),node,outer,unit.runtime_match};
      continue;
    }
    // An ordered, static alias is recoverable when both sides are plain
    // names. A conditional or runtime assignment stays unavailable.
    if (tag=="expression_statement" && !children(node).empty()) {
      const auto assign=children(node).front();
      const auto lhs=field(assign,"left"),rhs=field(assign,"right");
      if (kind(assign)=="assignment" && kind(lhs)=="identifier" &&
          kind(rhs)=="identifier" && view(unit.text,lhs)!=view(unit.text,rhs)) {
        auto name=view(unit.text,lhs);
        if (unit.definitions.contains(name) || unit.imports.contains(name)) unit.uncertain.insert(name);
        unit.imports[name]=Binding{{unit.name,view(unit.text,rhs)},location(unit,unit.text,assign)};
        continue;
      }
    }
    assign_unknown(unit,outer,unit.uncertain);
  }
}

std::optional<J> primitive_integer(std::string data) {
  std::erase(data,'_');
  if (data.empty() || data.size()>22) return {};
  try {
    std::size_t end=0;
    const auto base=data.starts_with("0b")?2:data.starts_with("0o")?8:data.starts_with("0x")?16:10;
    const auto body=base==10?data:data.substr(2);
    const auto result=std::stoll(body,&end,base);
    if (end!=body.size()) return {};
    return J(Json::Int64(result));
  } catch (...) { return {}; }
}

std::optional<Value> pack(std::string_view tag,const J &children) {
  auto ts=array(), results=array();
  for (const auto &item:children) {
    ts.append(item[0]);
    results.append(item[1]);
  }
  std::string label=tag=="List"?"list":"tuple";
  return Value{object({{"type",std::string(tag)},{"items",ts}}),object({{label,results}})};
}
}

Parser::Parser(const Path &path) {
  library_=dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL);
  if (!library_) {
    const auto err=dlerror();
    throw std::runtime_error("Cannot load the signed grammar: "+std::string(err?err:"unknown loader error"));
  }
  using Grammar=const TSLanguage *(*)();
  const auto grammar=reinterpret_cast<Grammar>(dlsym(library_,"tree_sitter_python"));
  parser_=ts_parser_new();
  check(grammar && parser_ && ts_parser_set_language(parser_,grammar()),"Unsupported parser ABI or grammar");
}
Parser::~Parser() {
  if (parser_) ts_parser_delete(parser_);
  if (library_) dlclose(library_);
}
Tree Parser::read(std::string_view source) const {
  check(source.size()<=2*1024*1024,"Syntax input exceeds per-member bound");
  return Tree(ts_parser_parse_string(parser_,nullptr,source.data(),source.size()));
}

bool present(Node node) { return !ts_node_is_null(node); }
std::string_view kind(Node node) { return present(node)?ts_node_type(node):""; }
Node field(Node node,std::string_view name) {
  return present(node)?ts_node_child_by_field_name(node,name.data(),name.size()):Node{};
}
std::vector<Node> children(Node node) {
  std::vector<Node> out;
  if (present(node))
    for (unsigned i=0;i<ts_node_named_child_count(node);++i) {
      const auto child=ts_node_named_child(node,i);
      if (kind(child)!="comment") out.push_back(child);
    }
  return out;
}
std::string trim(std::string_view value) {
  const auto first=value.find_first_not_of(" \n\t\r");
  if (first==value.npos) return {};
  return std::string(value.substr(first,value.find_last_not_of(" \n\t\r")-first+1));
}
std::string view(std::string_view text,Node node) {
  if (!present(node)) return {};
  return std::string(text.substr(ts_node_start_byte(node),ts_node_end_byte(node)-ts_node_start_byte(node)));
}
J Location::json() const { return object({{"member",member},{"sha256",digest},{"line",line}}); }

bool read_import(const Module &context,std::string_view source,Node node,Bindings &bindings) {
  if (kind(node)!="import_statement" && kind(node)!="import_from_statement") return false;
  auto clause=view(source,node);
  // List punctuation and continuation whitespace in an actual import node
  // are inert. This code never parses or evaluates an imported module's body.
  std::erase(clause,'(');
  std::erase(clause,')');
  std::erase(clause,'\\');
  const std::regex from(R"(^from\s+([A-Za-z0-9_.]+)\s+import\s+([\s\S]+)$)");
  const std::regex bare(R"(^import\s+([\s\S]+)$)");
  std::smatch match;
  const bool relative=std::regex_match(clause,match,from);
  std::string module;
  if (relative) module=join_module(context,match[1].str());
  else if (!std::regex_match(clause,match,bare)) return false;
  if (relative && module.empty()) return false;
  std::istringstream pieces(match[relative?2:1].str());
  for (std::string part;std::getline(pieces,part,',');) {
    const auto named=import_name(part);
    if (!named) continue;
    const auto &[name,alias]=*named;
    if (relative) bindings[alias.empty()?name:alias]=Binding{{module,name},location(context,source,node)};
    else {
      const auto first=name.substr(0,name.find('.'));
      bindings[alias.empty()?first:alias]=Binding{{alias.empty()?first:name,""},location(context,source,node)};
    }
  }
  return true;
}

SourceIndex::SourceIndex(Files files,const std::string &root,const J &installed,const Parser &parser) {
  for (auto &[name,text]:files) {
    auto path=name;
    if (!root.empty()) {
      const auto prefix=root+"/";
      if (!path.starts_with(prefix)) continue;
      path.erase(0,prefix.size());
    }
    if (!path.ends_with(".py") || text.find('\0')!=text.npos) continue;
    const auto &evidence=installed[path];
    const auto digest=sha(text);
    const auto unchanged=evidence.isString() && evidence.asString()==digest;
    auto mod=path.substr(0,path.size()-3);
    const bool package=mod.ends_with("/__init__");
    if (package) mod.resize(mod.size()-9);
    std::replace(mod.begin(),mod.end(),'/','.');
    auto tree=parser.read(text);
    if (!tree || ts_node_has_error(ts_tree_root_node(tree.get()))) continue;
    auto [it,inserted]=modules_.emplace(mod,Module{mod,name,std::move(text),digest,package,unchanged,
        std::move(tree),{},{},{}});
    check(inserted,"Repeated source module identity "+mod);
    bindings(it->second);
  }
}

Resolution SourceIndex::resolve(Ref ref) const {
  Resolution out;
  std::set<Ref> seen;
  while (seen.size()<16 && !ref.name.empty() && seen.insert(ref).second && modules_.contains(ref.module)) {
    const auto &mod=module(ref);
    if (mod.wildcard_import || mod.uncertain.contains(ref.name)) break;
    if (mod.definitions.contains(ref.name)) {
      out.definition=&mod.definitions.at(ref.name);
      return out;
    }
    if (!mod.imports.contains(ref.name)) break;
    const auto &alias=mod.imports.at(ref.name);
    out.chain.append(object({{"at",alias.location.json()},{"module",alias.target.module},{"symbol",alias.target.name},
        {"runtime_match",mod.runtime_match}}));
    ref=alias.target;
  }
  return out;
}

std::optional<Value> inert(std::string_view source,Node node,const Inert &locals,unsigned depth) {
  if (depth>8 || !present(node)) return {};
  const auto tag=kind(node);
  const auto text=view(source,node);
  if (tag=="identifier" && locals.contains(text)) return locals.at(text);
  if (tag=="integer") {
    if (const auto n=primitive_integer(text))
      return Value{object({{"type","integer"},{"value",n->asString()}}),*n};
    return {};
  }
  if (tag=="true" || tag=="false")
    return Value{object({{"type","bool"},{"value",tag=="true"}}),J(tag=="true")};
  if (tag=="none") return Value{object({{"type","none"}}),J()};
  if (tag=="unary_operator") {
    const auto child=field(node,"argument");
    if (!present(child)) return {};
    const auto marker=trim(source.substr(ts_node_start_byte(node),ts_node_start_byte(child)-ts_node_start_byte(node)));
    if ((marker=="-" || marker=="+") && present(child))
      if (const auto value=inert(source,child,locals,depth+1);value && value->result.isInt64() &&
          value->result.asInt64()>-9007199254740991ll && value->result.asInt64()<9007199254740991ll) {
        const auto n=value->result.asInt64();
        return Value{object({{"type",marker=="-"?"USub":"UAdd"},{"operand",value->transport}}),J(Json::Int64(marker=="-"?-n:n))};
      }
    return {};
  }
  if (tag=="parenthesized_expression" && children(node).size()==1)
    return inert(source,children(node).front(),locals,depth+1);
  if (tag=="list" || tag=="tuple" || tag=="expression_list") {
    auto packed=array();
    for (const auto elem:children(node)) {
      const auto value=inert(source,elem,locals,depth+1);
      if (!value || packed.size()>=16) return {};
      packed.append(array({value->transport,value->result}));
    }
    return pack(tag=="list"?"List":"Tuple",packed);
  }
  return {};
}

std::optional<J> transport_value(const J &value) {
  if (value.isNull()) return object({{"type","none"}});
  if (value.isBool()) return object({{"type","bool"},{"value",value}});
  if (value.isInt64() && value.asInt64()>=-128 && value.asInt64()<=128)
    return object({{"type","integer"},{"value",value.asString()}});
  if (!value.isObject() || value.size()!=1) return {};
  const auto tag=value.getMemberNames()[0];
  const auto &body=value[tag];
  if (tag=="symbol" && body.isString() && body.asString().size()==1 &&
      body.asString()[0]>='a' && body.asString()[0]<='z')
    return object({{"type","symbol"},{"name",body}});
  if (tag!="list" && tag!="tuple") return {};
  if (!body.isArray() || body.size()>8) return {};
  auto items=array();
  for (const auto &item:body) {
    const auto converted=transport_value(item);
    if (!converted) return {};
    items.append(*converted);
  }
  return object({{"type",tag=="list"?"List":"Tuple"},{"items",items}});
}

std::string value_type(const J &node) {
  if (node.isInt64()) return "integer";
  if (node.isBool()) return "boolean";
  if (node.isNull()) return "null";
  if (node.isObject() && node.size()==1) return node.getMemberNames()[0];
  return "unsupported";
}
}
