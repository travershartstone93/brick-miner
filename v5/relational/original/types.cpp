#include "types.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <regex>

namespace original_sql {
namespace {
const std::set<std::string> plain{"BOOLEAN","TINYINT","SMALLINT","INTEGER","BIGINT","HUGEINT","UTINYINT","USMALLINT",
    "UINTEGER","UBIGINT","UHUGEINT","FLOAT","DOUBLE","VARCHAR","BLOB","DATE","TIME","TIMESTAMP","INTERVAL","NULL"};
const std::set<std::string> numeric{"TINYINT","SMALLINT","INTEGER","BIGINT","HUGEINT","UTINYINT","USMALLINT",
    "UINTEGER","UBIGINT","UHUGEINT","FLOAT","DOUBLE","DECIMAL"};
std::string trim(std::string text) {
  const auto start=text.find_first_not_of(" \r\t\n");
  return start==text.npos?"":text.substr(start,text.find_last_not_of(" \r\t\n")-start+1);
}
std::optional<Type> parse_type(const std::string &text,unsigned depth) {
  if (depth>4 || text.size()>100 || text.empty()) return {};
  if (text.back()==']') {
    const auto begin=text.rfind('[');
    if (!begin || begin==text.npos) return {};
    const auto base=parse_type(text.substr(0,begin),depth+1);
    if (!base) return {};
    const auto length=text.substr(begin+1,text.size()-begin-2);
    if (length.empty()) return Type{"LIST",0,0,{*base}};
    if (length=="ANY") return Type{"ARRAY",0,0,{*base}};
    static const std::regex extent("[1-9][0-9]?");
    if (!std::regex_match(length,extent)) return {};
    return Type{"ARRAY",static_cast<unsigned>(std::stoi(length)),0,{*base}};
  }
  if (text.starts_with("LIST(") && text.ends_with(')')) {
    const auto child=parse_type(trim(text.substr(5,text.size()-6)),depth+1);
    if (!child) return {};
    return Type{"LIST",0,0,{*child}};
  }
  if (plain.contains(text)) return Type{text,0,0,{}};
  if (text=="ANY" || (text.size()==1 && text[0]>='A' && text[0]<='Z')) return Type{"TEMPLATE",0,0,{}};
  if (text=="DECIMAL") return Type{"DECIMAL",12,2,{}};
  static const std::regex decimal(R"(^DECIMAL\(([0-9]{1,2}),\s*([0-9]{1,2})\)$)");
  std::smatch found;
  if (!std::regex_match(text,found,decimal)) return {};
  const auto width=static_cast<unsigned>(std::stoi(found[1])),scale=static_cast<unsigned>(std::stoi(found[2]));
  if (width<1 || width>38 || scale>width) return {};
  return Type{"DECIMAL",width,scale,{}};
}
bool decimal_string(const std::string &s) {
  static const std::regex syntax(R"(^-?(?:0|[1-9][0-9]{0,37})(?:\.[0-9]{1,38})?$)");
  return s.size()<=42 && std::regex_match(s,syntax);
}
}
std::string uppercase(std::string text) {
  for (auto &c:text) if (c>='a' && c<='z') c=char(c-'a'+'A');
  return text;
}
std::string lowercase(std::string text) {
  for (auto &c:text) if (c>='A' && c<='Z') c=char(c-'A'+'a');
  return text;
}
std::optional<Type> read_type(const std::string &text) { return parse_type(uppercase(trim(text)),0); }

std::string Type::sql() const {
  if (base=="LIST") return child[0].sql()+"[]";
  if (base=="ARRAY") return child[0].sql()+"["+(size?std::to_string(size):"ANY")+"]";
  if (base=="DECIMAL") return "DECIMAL("+std::to_string(size)+","+std::to_string(scale)+")";
  return base;
}

bool concrete(const Type &t) {
  if (t.base=="TEMPLATE" || t.base=="NULL" || (t.base=="ARRAY" && (t.size<1 || t.size>8))) return false;
  return std::ranges::all_of(t.child,concrete);
}
Type instantiate(Type t,const Type &generic,unsigned array_size) {
  if (t.base=="TEMPLATE") return generic;
  if (t.base=="ARRAY" && t.size==0) t.size=array_size;
  for (auto &c:t.child) c=instantiate(std::move(c),generic,array_size);
  return t;
}

bool callable_name(std::string_view name) {
  if (name.empty() || name.size()>96) return false;
  static const std::regex ident("[a-zA-Z_][a-zA-Z0-9_]*");
  return std::regex_match(name.begin(),name.end(),ident);
}
bool number_like(const Type &t) { return numeric.contains(t.base); }

bool bounded(const J &v,unsigned depth) {
  if (depth>4) return false;
  if (v.isNull() || v.isBool()) return true;
  if (v.type()==Json::intValue || v.type()==Json::uintValue)
    return v.isInt64() && v.asInt64()>=-128 && v.asInt64()<=128;
  if (v.type()==Json::realValue) return std::isfinite(v.asDouble()) && std::abs(v.asDouble())<=128;
  if (v.isString()) return v.asString().size()<=128 && v.asString().find('\0')==std::string::npos;
  if (!v.isObject() || v.size()!=1) return false;
  const auto tag=v.getMemberNames().front();
  const auto &data=v[tag];
  if (tag=="array" || tag=="list" || tag=="series") {
    const auto limit=tag=="series"?16:8;
    return data.isArray() && data.size()<=unsigned(limit) && (tag!="array" || !data.empty()) &&
        (tag!="series" || (depth==0 && !data.empty())) &&
        std::ranges::all_of(data,[&](const auto &item){return bounded(item,depth+1);});
  }
  if (!data.isString()) return false;
  const auto text=data.asString();
  static const std::regex date(R"(^20[0-9]{2}-(?:0[1-9]|1[0-2])-(?:0[1-9]|[12][0-9]|3[01])$)");
  static const std::regex time(R"(^(?:[01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9](?:\.[0-9]{1,6})?$)");
  static const std::regex interval(R"(^-?(?:[0-9]|1[0-6]) (day|hour|minute|second)s?$)");
  if (tag=="date") return std::regex_match(text,date);
  if (tag=="time") return std::regex_match(text,time);
  if (tag=="timestamp") return text.size()>=19 && text[10]==' ' && std::regex_match(text.substr(0,10),date) &&
        std::regex_match(text.substr(11),time);
  if (tag=="interval") return std::regex_match(text,interval);
  if (tag=="blob") return text.size()<=64 && text.size()%2==0 && text.find_first_not_of("0123456789abcdefABCDEF")==text.npos;
  if (tag=="decimal" || tag=="integer") return decimal_string(text) && std::abs(std::stod(text))<=128;
  return false;
}

std::optional<Type> natural_type(const J &v,unsigned depth) {
  if (depth>4) return {};
  if (v.isNull()) return Type{"NULL",0,0,{}};
  if (v.isBool()) return Type{"BOOLEAN",0,0,{}};
  if (v.type()==Json::intValue || v.type()==Json::uintValue) {
    if (!v.isInt64()) return {};
    auto n=v.asInt64();
    return Type{n>=INT32_MIN && n<=INT32_MAX?"INTEGER":"BIGINT",0,0,{}};
  }
  if (v.type()==Json::realValue) return Type{"DOUBLE",0,0,{}};
  if (v.isString()) return Type{"VARCHAR",0,0,{}};
  if (!v.isObject() || v.size()!=1) return {};
  const auto tag=v.getMemberNames().front();
  if (tag=="blob" || tag=="date" || tag=="time" || tag=="timestamp" || tag=="interval")
    return Type{uppercase(tag),0,0,{}};
  if (tag=="list" || tag=="array") {
    const auto &items=v[tag];
    if (!items.isArray() || items.empty()) return {};
    const auto first=natural_type(items[0],depth+1);
    if (!first || first->base=="NULL") return {};
    for (const auto &item:items) {
      const auto actual=natural_type(item,depth+1);
      if (!actual || *actual!=*first) return {};
    }
    return Type{uppercase(tag),tag=="array"?items.size():0U,0,{*first}};
  }
  return {};
}
J wire_array(const std::string &tag,const J &items) {
  J value(Json::objectValue);
  value[tag]=items;
  return value;
}
}
