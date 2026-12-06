#include "evidence.hpp"

#include <algorithm>
#include <cctype>
#include <regex>

namespace relational {
namespace {
std::string stripped(std::string text) {
  for (std::size_t i=0;i<text.size();++i) {
    if (text[i]=='"' || text[i]=='\'') {
      const char delimiter=text[i];
      while (++i<text.size()) {
        if (text[i]=='\\') ++i;
        else if (text[i]==delimiter) break;
      }
      continue;
    }
    const bool line=text.compare(i,2,"//")==0, block=text.compare(i,2,"/*")==0;
    if (!line && !block) continue;
    const auto end=line?text.find('\n',i):text.find("*/",i+2);
    const auto stop=end==text.npos?text.size():end+(block?2:0);
    for (;i<stop;++i) if (text[i]!='\n') text[i]=' ';
    if (i==text.size()) break;
  }
  return text;
}

std::optional<std::size_t> close(const std::string &text,std::size_t start) {
  const char left=text.at(start);
  const char right=left=='('?')':left=='{'?'}':']';
  unsigned depth=0;
  char quote=0;
  for (std::size_t i=start;i<text.size();++i) {
    const char c=text[i];
    if (quote) {
      if (c=='\\') ++i;
      else if (c==quote) quote=0;
    } else if (c=='"' || c=='\'') quote=c;
    else if (c==left) ++depth;
    else if (c==right && !--depth) return i;
  }
  return {};
}

std::vector<std::string> parts(std::string_view input) {
  std::vector<std::string> out;
  std::string stack;
  std::size_t start=0;
  char quote=0;
  for (std::size_t i=0;i<input.size();++i) {
    const auto c=input[i];
    if (quote) {
      if (c=='\\') ++i;
      else if (c==quote) quote=0;
    } else if (c=='"' || c=='\'') quote=c;
    else if (c=='(' || c=='{' || c=='[' || c=='<') stack.push_back(c);
    else if (c==')' || c=='}' || c==']' || c=='>') {
      if (stack.empty()) return {};
      stack.pop_back();
    } else if (c==',' && stack.empty()) {
      out.push_back(trim(input.substr(start,i-start)));
      start=i+1;
    }
  }
  if (!stack.empty() || quote) return {};
  out.push_back(trim(input.substr(start)));
  return out;
}

std::optional<Type> logical(const std::string &text,unsigned depth=0) {
  if (depth>8) return {};
  static const std::regex ordinary(R"(^\s*LogicalType\s*::\s*([A-Z][A-Z_0-9]*)(?:\s*\(([\s\S]*)\))?\s*$)");
  std::smatch match;
  if (!std::regex_match(text,match,ordinary)) return {};
  const auto base=lower(match[1].str());
  if (!match[2].matched) return Type{base,{}};
  if (base=="list") {
    const auto child=logical(match[2].str(),depth+1);
    if (child) return Type{base,{*child}};
  }
  if (base=="template") {
    static const std::regex parameter(R"lit(^\s*"([a-zA-Z_][a-zA-Z0-9_]*)"\s*$)lit");
    std::smatch name;
    const auto quoted=match[2].str();
    if (std::regex_match(quoted,name,parameter)) return Type{base,{{name[1].str(),{}}}};
  }
  if (base=="decimal") {
    static const std::regex decimal(R"(^\s*([0-9]{1,2})\s*,\s*([0-9]{1,2})\s*$)");
    std::smatch widths;
    const auto raw=match[2].str();
    if (std::regex_match(raw,widths,decimal)) {
      const auto width=std::stoi(widths[1]),scale=std::stoi(widths[2]);
      if (width>=1 && width<=38 && scale<=width) return Type{base,{{std::to_string(width),{}},{std::to_string(scale),{}}}};
    }
  }
  return {};
}

std::optional<Signature> literal_signature(std::string_view args,const Origin &origin) {
  auto fields=parts(args);
  if (!fields.empty() && fields[0].starts_with('"') && fields[0].ends_with('"')) fields.erase(fields.begin());
  if (fields.size()<3 || !fields[0].starts_with('{') || !fields[0].ends_with('}')) return {};
  const auto result=logical(fields[1]);
  if (!result) return {};
  std::vector<Type> in;
  auto raw=trim(std::string_view(fields[0]).substr(1,fields[0].size()-2));
  if (!raw.empty()) {
    for (const auto &piece:parts(raw)) {
      const auto type=logical(piece);
      if (!type) return {};
      in.push_back(*type);
    }
    if (in.empty()) return {};
  }
  const auto callback=fields[2];
  if (callback.empty() || in.size()>12) return {};
  return Signature{std::move(in),*result,callback,origin,
      callback=="nullptr" || (fields.size()>3 && fields[3]!="nullptr")};
}

const std::string &signed_member(const Members &members,const J &entry,const char *path) {
  const auto name=entry[path].asString();
  check(members.contains(name) && entry["sha256"]==sha(members.at(name)),"Factory member digest changed: "+name);
  return members.at(name);
}

unsigned at_line(const std::string &s,std::size_t start) {
  return 1+std::count(s.begin(),s.begin()+start,'\n');
}

std::optional<std::pair<std::size_t,std::size_t>> body(const std::string &source,const J &decl,const J &implementation) {
  const auto name=decl["class"].asString(),method=decl["method"].asString();
  static const std::regex word("[A-Za-z_][A-Za-z0-9_]*");
  check(std::regex_match(name,word) && std::regex_match(method,word),"Unsafe factory symbol");
  const std::regex definition("\\b"+name+"\\s*::\\s*"+method+"\\s*\\(\\s*\\)\\s*\\{");
  for (std::sregex_iterator it(source.begin(),source.end(),definition),end;it!=end;++it) {
    const auto start=it->position()+it->length()-1;
    const auto line=at_line(source,it->position());
    if (line!=implementation["line"].asUInt()) continue;
    if (const auto stop=close(source,start)) return std::pair{start,*stop};
  }
  return {};
}

J type_example(const Invocation &call,const Origin &at) {
  auto values=array(),types=array();
  for (const auto &literal:call.arguments) {
    values.append(literal.value);
    types.append(literal.type.name());
  }
  return object({{"name",call.name},{"arguments",values},{"sql_types",types},{"at",at.json()},
      {"status","signed_input_example_no_independent_result"}});
}

struct LoopType {
  std::string variable;
  std::vector<std::string> types;
  std::size_t from,to;
};

std::vector<LoopType> type_loops(const std::string &text) {
  static const std::regex loop(R"(\bfor\s*\(\s*(?:const\s+)?auto\s*&?\s*([A-Za-z_][A-Za-z_0-9]*)\s*:\s*\{)");
  std::vector<LoopType> result;
  for (std::sregex_iterator it(text.begin(),text.end(),loop),last;it!=last;++it) {
    const auto open=it->position()+it->length()-1;
    const auto end=close(text,open);
    if (!end) continue;
    auto arguments=parts(std::string_view(text).substr(open+1,*end-open-1));
    if (arguments.empty() || arguments.size()>16 ||
        !std::ranges::all_of(arguments,[](const auto &one){return logical(one).has_value();})) continue;
    const auto brace=text.find_first_not_of(" \t\n\r",*end+1);
    if (brace==text.npos || text[brace]!=')') continue;
    const auto start=text.find_first_not_of(" \t\n\r",brace+1);
    if (start==text.npos || text[start]!='{') continue;
    const auto stop=close(text,start);
    if (stop) result.push_back({(*it)[1].str(),std::move(arguments),start,*stop});
  }
  return result;
}
}

J Signature::json() const {
  auto in=array();
  for (const auto &arg:arguments) in.append(arg.name());
  return object({{"arguments",in},{"result",result.name()},{"callback_expression",callback},
      {"requires_bind_callback",has_bind},{"at",origin.json()}});
}

Factory verify_factory(const Members &members,const J &row) {
  Factory result{row,{},object(),array()};
  const auto &meta=row["source"],&identity=row["declaration"],&impl=row["implementation"];
  const auto &raw=signed_member(members,meta,"member");
  const auto registration=parse(raw);
  check(registration.isArray() && meta["index"].isUInt() && meta["index"].asUInt()<registration.size() &&
        dump(registration[meta["index"].asUInt()],false)==dump(row["metadata"],false) &&
        row["name"]==row["metadata"]["name"],"Census registration differs from signed metadata");
  if (identity.isObject()) {
    const auto header=lines(signed_member(members,identity,"member"));
    const auto line=identity["line"].asUInt();
    check(line>0 && line<=header.size() && header[line-1].find(identity["class"].asString())!=std::string::npos,
        "Factory declaration line differs from signed native source");
  }
  static const std::regex literal(R"(\bScalarFunction\s*(?:[A-Za-z_][A-Za-z0-9_]*\s*)?\()");
  if (impl.isObject()) {
    const auto source=stripped(signed_member(members,impl,"file"));
    if (const auto loc=body(source,identity,impl)) {
      const auto [start,end]=*loc;
      const auto text=source.substr(start+1,end-start-1);
      result.effects["factory_body_sha256"]=sha(text);
      result.effects["factory_body"]=object({{"member",impl["file"]},{"sha256",impl["sha256"]},{"line",impl["line"]}});
      auto flags=array();
      const std::vector<std::pair<std::string,std::string>> expressions{
        {"volatile",R"(\bVOLATILE\b|\bHasSideEffects\b|\bSetSideEffects\b)"},
        {"query_scoped",R"(\bCONSISTENT_WITHIN_QUERY\b|\bGetCurrentTimestamp\b)"},
        {"session_context",R"(\bClientContext\b|\bGetSetting\b|\bGetConfig\b|\bGetDatabase\b)"},
        {"external_access",R"(\bFileSystem\b|\bReadFile\b|\bWriteFile\b|\bOpenFile\b|\bHTTPUtil\b)"},
        {"custom_null_or_errors",R"(\bSPECIAL_HANDLING\b|\bSetFallible\b|\bCAN_THROW\b)"},
        {"dynamic_binding",R"(\bSetBindCallback\b|\bSetBindScalarFunctionCallback\b|\bSetFunctionCallback\b)"}
      };
      for (const auto &[flag,pattern]:expressions)
        if (std::regex_search(text,std::regex(pattern))) flags.append(flag);
      result.effects["registration_markers"]=flags;
      result.effects["transitive_runtime_effects"]="requires_native_callback_and_dependency_review";
      const auto add=[&](std::string_view raw,const Origin &origin) {
        const auto candidate=literal_signature(raw,origin);
        if (!candidate) return;
        if (std::ranges::none_of(result.signatures,[&](const Signature &s){
          return s.arguments==candidate->arguments && s.result==candidate->result &&
              s.callback==candidate->callback && s.has_bind==candidate->has_bind;
        })) result.signatures.push_back(*candidate);
      };
      const auto loops=type_loops(text);
      for (std::sregex_iterator it(text.begin(),text.end(),literal),last;it!=last;++it) {
        const auto open=static_cast<std::size_t>(it->position()+it->length()-1);
        const auto stop=close(text,open);
        if (!stop) continue;
        const auto origin=Origin{impl["file"].asString(), impl["sha256"].asString(),at_line(source,start+1+open)};
        const auto raw=text.substr(open+1,*stop-open-1);
        const auto region=std::ranges::find_if(loops,[&](const auto &loop){return open>=loop.from && open<loop.to;});
        if (region==loops.end()) {
          add(raw,origin);
        } else {
          const std::regex variable("\\b"+region->variable+"\\b");
          for (const auto &type:region->types) add(std::regex_replace(raw,variable,type),origin);
        }
      }
      static const std::regex braced(R"(^\s*return\s*\{)");
      std::smatch direct;
      if (identity["method"]=="GetFunction" && std::regex_search(text,direct,braced)) {
        const auto open=direct.length()-1;
        const auto stop=close(text,open);
        if (stop && trim(std::string_view(text).substr(*stop+1))==";")
          add(std::string_view(text).substr(open+1,*stop-open-1),
              Origin{impl["file"].asString(),impl["sha256"].asString(),at_line(source,start+1+open)});
      }
    } else {
      result.effects["source_structure"]="factory_body_not_recognized";
    }
  }
  const auto origin=Origin{meta["member"].asString(),meta["sha256"].asString(),0};
  const auto add=[&](const J &record) {
    auto examples=record.get("examples",array());
    if (record["example"].isString()) examples.append(record["example"]);
    for (const auto &snippet:examples) {
      if (!snippet.isString()) continue;
      if (const auto call=example(snippet.asString())) {
        auto item=type_example(*call,origin);
        item["metadata_index"]=meta["index"];
        item["sql"]=snippet;
        result.typed_examples.append(item);
      }
    }
  };
  add(row["metadata"]);
  for (const auto &variant:row["metadata"]["variants"]) add(variant);
  return result;
}
}
