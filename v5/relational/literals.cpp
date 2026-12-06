#include "evidence.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <limits>
#include <regex>

namespace relational {
namespace {
enum class Kind { word, string, number, symbol, end };
struct Token {
  Kind kind;
  std::string text;
};
struct Rejected {};

bool digit(char c) { return c>='0' && c<='9'; }
bool alpha(char c) { return (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_'; }
void require(bool ok) { if (!ok) throw Rejected{}; }

std::vector<Token> lex(std::string_view text) {
  require(text.size()<=32768 && text.find("${")==text.npos && text.find("__BUILD_DIRECTORY__")==text.npos &&
      text.find("__TEST_DIR__")==text.npos);
  std::vector<Token> result;
  for (std::size_t i=0;i<text.size();) {
    const char c=text[i];
    if (c==' ' || c=='\t' || c=='\r' || c=='\n') { ++i; continue; }
    if (text.substr(i,2)=="--") {
      const auto end=text.find('\n',i);
      i=end==text.npos?text.size():end+1;
      continue;
    }
    if (c=='\'') {
      std::string string;
      bool closed=false;
      for (++i;i<text.size();++i) {
        if (text[i]!='\'') { string+=text[i]; continue; }
        if (i+1<text.size() && text[i+1]=='\'') { string+='\''; ++i; continue; }
        ++i;
        closed=true;
        break;
      }
      require(closed && string.size()<=4096 && string.find('\0')==string.npos);
      result.push_back({Kind::string,std::move(string)});
    } else if (alpha(c)) {
      const auto start=i++;
      while (i<text.size() && (alpha(text[i]) || digit(text[i]))) ++i;
      result.push_back({Kind::word,lower(std::string(text.substr(start,i-start)))});
    } else if (digit(c) || (c=='.' && i+1<text.size() && digit(text[i+1]))) {
      const auto start=i++;
      while (i<text.size() && digit(text[i])) ++i;
      if (c!='.' && i+1<text.size() && text[i]=='.' && digit(text[i+1])) {
        ++i;
        while (i<text.size() && digit(text[i])) ++i;
      }
      if (i<text.size() && (text[i]=='e' || text[i]=='E')) {
        ++i;
        if (i<text.size() && (text[i]=='+' || text[i]=='-')) ++i;
        require(i<text.size() && digit(text[i]));
        while (i<text.size() && digit(text[i])) ++i;
      }
      result.push_back({Kind::number,std::string(text.substr(start,i-start))});
    } else {
      const auto size=text.substr(i,2)=="::"?2:1;
      result.push_back({Kind::symbol,std::string(text.substr(i,size))});
      i+=size;
    }
    require(result.size()<4096);
  }
  result.push_back({Kind::end,{}});
  return result;
}

bool temporal(const std::string &base) {
  return base=="date" || base=="time" || base=="timestamp" || base=="interval";
}

std::optional<std::int64_t> integer(std::string_view text) {
  std::int64_t value=0;
  const auto result=std::from_chars(text.data(),text.data()+text.size(),value);
  if (result.ec!=std::errc{} || result.ptr!=text.data()+text.size()) return {};
  return value;
}

std::optional<double> real(std::string_view text) {
  double value=0;
  const auto result=std::from_chars(text.data(),text.data()+text.size(),value,std::chars_format::general);
  if (result.ec!=std::errc{} || result.ptr!=text.data()+text.size() || !std::isfinite(value)) return {};
  return value==0.0?0.0:value;
}

bool datetime(const std::string &base,const std::string &value) {
  using namespace std::chrono;
  if (base=="interval") {
    static const std::regex simple(R"(^-?[0-9]{1,8} (year|month|week|day|hour|minute|second|millisecond|microsecond)s?$)");
    return std::regex_match(value,simple);
  }
  const auto date=base!="time",time=base!="date";
  static const std::regex calendar(R"(^([0-9]{4})-([0-9]{2})-([0-9]{2})$)");
  static const std::regex clock(R"(^(?:[01][0-9]|2[0-3]):[0-5][0-9]:[0-5][0-9](?:\.[0-9]{1,6})?$)");
  if (date) {
    std::smatch parsed;
    const auto prefix=value.substr(0,10);
    if (!std::regex_match(prefix,parsed,calendar) || parsed[1]=="0000" ||
        !year_month_day(year(std::stoi(parsed[1])),month(std::stoi(parsed[2])),day(std::stoi(parsed[3]))).ok()) return false;
  }
  if (!time) return value.size()==10;
  if (!date) return std::regex_match(value,clock);
  return value.size()>11 && (value[10]==' ' || value[10]=='T') && std::regex_match(value.substr(11),clock);
}

int int_width(std::string_view type) {
  if (type=="tinyint") return 8;
  if (type=="smallint") return 16;
  if (type=="integer") return 32;
  if (type=="bigint") return 64;
  if (type=="hugeint") return 128;
  return 0;
}
std::optional<J> wide_integer(std::string_view text) {
  const bool negative=text.starts_with("-");
  const auto digits=negative?text.substr(1):text;
  if (digits.empty() || digits.size()>39 || !std::ranges::all_of(digits,digit) ||
      (digits.size()>1 && digits.starts_with('0'))) return {};
  const std::string_view max=negative?"170141183460469231731687303715884105728":"170141183460469231731687303715884105727";
  if (digits.size()==max.size() && digits>max) return {};
  return object({{"integer",std::string(text)}});
}
J wire_integer(std::int64_t n) {
  constexpr std::int64_t exact=9007199254740991LL;
  return n>=-exact && n<=exact?J(Json::Int64(n)):object({{"integer",std::to_string(n)}});
}

std::optional<J> wire_decimal(std::string text,const Type &type) {
  const auto width=std::stoi(type.arguments.at(0).base),scale=std::stoi(type.arguments.at(1).base);
  const auto sign=text.starts_with("-");
  if (sign) text.erase(0,1);
  auto parts=split(text,'.');
  if (parts.size()>2) return {};
  auto whole=parts[0];
  auto decimal=parts.size()==2?parts[1]:std::string{};
  if (whole.empty() && decimal.empty()) return {};
  if (!std::ranges::all_of(whole,digit) || !std::ranges::all_of(decimal,digit)) return {};
  const auto first=whole.find_first_not_of('0');
  whole=first==whole.npos?"0":whole.substr(first);
  if (decimal.size()>unsigned(scale)) {
    if (decimal.find_first_not_of('0',scale)!=decimal.npos) return {};
    decimal.resize(scale);
  }
  if (whole!="0" && whole.size()>unsigned(width-scale)) return {};
  decimal.resize(scale,'0');
  return object({{"decimal",(sign && (whole!="0" || decimal.find_first_not_of('0')!=decimal.npos)?"-":"")+
      whole+(scale?"."+decimal:"")}});
}

Type core_type(std::string base) {
  if (base=="int" || base=="int4" || base=="signed") base="integer";
  if (base=="int8" || base=="long") base="bigint";
  if (base=="int2" || base=="short") base="smallint";
  if (base=="string" || base=="text" || base=="char") base="varchar";
  if (base=="bool" || base=="logical") base="boolean";
  if (base=="numeric") base="decimal";
  if (base=="real") base="float";
  return {std::move(base),{}};
}

std::optional<std::int64_t> integral(const Literal &literal) {
  if (literal.value.isInt64()) return literal.value.asInt64();
  if (literal.value.isObject() && literal.value.isMember("integer"))
    return integer(literal.value["integer"].asString());
  return {};
}

std::optional<Literal> cast_value(const Literal &source,const Type &type) {
  if (source.type==type || type.base=="any") return source;
  if (!transport_supported(type)) return {};
  if (source.value.isNull()) return Literal{type,J()};
  if (int_width(type.base)) {
    const auto parsed=source.type.base=="varchar"?integer(source.value.asString()):integral(source);
    if (!parsed) {
      if (type.base!="hugeint" || source.type.base!="varchar") return {};
      const auto wide=wide_integer(source.value.asString());
      if (wide) return Literal{type,*wide};
      return {};
    }
    const auto width=int_width(type.base);
    if (width<64 && (*parsed<-(std::int64_t(1)<<(width-1)) || *parsed>=(std::int64_t(1)<<(width-1)))) return {};
    return Literal{type,wire_integer(*parsed)};
  }
  if (type.base=="decimal") {
    std::string text;
    if (const auto n=integral(source)) text=std::to_string(*n);
    else if (source.type.base=="decimal") text=source.value["decimal"].asString();
    else if (source.type.base=="varchar") text=source.value.asString();
    else return {};
    if (const auto value=wire_decimal(text,type)) return Literal{type,*value};
    return {};
  }
  if (type.base=="double" || type.base=="float") {
    std::string text;
    if (const auto n=integral(source)) text=std::to_string(*n);
    else if (source.type.base=="decimal") text=source.value["decimal"].asString();
    else if (source.type.base=="varchar") text=source.value.asString();
    else if (source.type.base=="double") return Literal{type,static_cast<double>(static_cast<float>(source.value.asDouble()))};
    else return {};
    if (const auto x=real(text)) {
      const auto v=type.base=="float"?static_cast<double>(static_cast<float>(*x)):*x;
      if (std::isfinite(v)) return Literal{type,v};
    }
    return {};
  }
  if (type.base=="list" && source.type.base=="list") {
    auto out=array();
    for (const auto &raw:source.value["list"]) {
      const auto converted=cast_value({source.type.arguments[0],raw},type.arguments[0]);
      if (!converted) return {};
      out.append(converted->value);
    }
    return Literal{type,object({{"list",out}})};
  }
  if (temporal(type.base) && source.type.base=="varchar") {
    auto value=source.value.asString();
    if (type.base=="timestamp" && datetime("date",value)) value+=" 00:00:00";
    if (!datetime(type.base,value)) return {};
    if (type.base=="timestamp") value[10]=' ';
    return Literal{type,object({{type.base,value}})};
  }
  return {};
}

struct Parser {
  const std::vector<Token> &tokens;
  std::size_t position=0;
  bool at(std::string_view what) const {
    return (tokens[position].kind==Kind::word || tokens[position].kind==Kind::symbol) && tokens[position].text==what;
  }
  bool take(std::string_view what) {
    if (!at(what)) return false;
    ++position;
    return true;
  }
  void expect(std::string_view what) { require(take(what)); }
  std::string consume(Kind kind) {
    require(tokens[position].kind==kind);
    return tokens[position++].text;
  }
  bool end() const { return tokens[position].kind==Kind::end; }

  Type type() {
    auto result=core_type(consume(Kind::word));
    if (result.base=="double") take("precision");
    if (result.base=="decimal") {
      expect("(");
      auto width=integer(consume(Kind::number));
      expect(",");
      auto scale=integer(consume(Kind::number));
      expect(")");
      require(width && scale && *width>=1 && *width<=38 && *scale>=0 && *scale<=*width);
      result.arguments={{std::to_string(*width),{}},{std::to_string(*scale),{}}};
    }
    while (take("[")) {
      expect("]");
      result={"list",{result}};
    }
    require(transport_supported(result));
    return result;
  }

  Literal datum(const Scope &scope={},unsigned depth=0) {
    require(depth<8);
    Literal out;
    if (take("cast")) {
      expect("(");
      out=datum(scope,depth+1);
      expect("as");
      const auto declared=type();
      expect(")");
      const auto value=cast_value(out,declared);
      require(value.has_value());
      out=*value;
    } else if (take("[")) {
      std::vector<Literal> items;
      if (!take("]")) {
        do {
          require(items.size()<64);
          items.push_back(datum(scope,depth+1));
        } while(take(","));
        expect("]");
      }
      Type child{"null",{}};
      for (const auto &item:items) {
        if (item.type.base=="null") continue;
        if (child.base=="null" || (int_width(child.base) && int_width(item.type.base)>int_width(child.base)))
          child=item.type;
        require(item.type==child || (int_width(item.type.base) && int_width(child.base)));
      }
      auto values=array();
      for (const auto &item:items) values.append(item.value);
      out={{"list",{child}},object({{"list",values}})};
    } else if (take("null")) {
      out={{"null",{}},J()};
    } else if (at("true") || at("false")) {
      out={{"boolean",{}},J(consume(Kind::word)=="true")};
    } else if (tokens[position].kind==Kind::string) {
      out={{"varchar",{}},J(consume(Kind::string))};
    } else if ((at("-") || at("+")) && tokens[position+1].kind!=Kind::number) {
      const bool negate=take("-");
      if (!negate) expect("+");
      out=datum(scope,depth+1);
      const auto n=integral(out);
      require(n && (!negate || *n!=std::numeric_limits<std::int64_t>::min()));
      const auto x=negate?-*n:*n;
      const auto width=int_width(out.type.base);
      require(width>=32 && (width>=64 || (x>=std::numeric_limits<int>::min() && x<=std::numeric_limits<int>::max())));
      out.value=wire_integer(x);
    } else if (tokens[position].kind==Kind::number || at("-") || at("+")) {
      const auto sign=take("-")?"-":(take("+"),"");
      const auto value=sign+consume(Kind::number);
      if (const auto n=integer(value)) {
        out={{*n>=std::numeric_limits<int>::min() && *n<=std::numeric_limits<int>::max()?"integer":"bigint",{}},wire_integer(*n)};
      } else if (value.find_first_of("eE")!=value.npos) {
        const auto n=real(value);
        require(n.has_value());
        out={{"double",{}},J(*n)};
      } else if (value.find('.')==value.npos) {
        const auto wide=wide_integer(value);
        require(wide.has_value());
        out={{"hugeint",{}},*wide};
      } else {
        const auto bare=value.starts_with("-")?value.substr(1):value;
        const auto parts=split(bare,'.');
        require(parts.size()==2 && bare.size()<=39);
        Type type{"decimal",{{std::to_string(bare.size()-1),{}},{std::to_string(parts[1].size()),{}}}};
        const auto result=wire_decimal(value,type);
        require(result.has_value());
        out={type,*result};
      }
    } else if (take("(")) {
      out=datum(scope,depth+1);
      expect(")");
    } else {
      const auto word=consume(Kind::word);
      if (temporal(word) && tokens[position].kind==Kind::string) {
        const auto literal=Literal{{"varchar",{}},J(consume(Kind::string))};
        const auto converted=cast_value(literal,{word,{}});
        require(converted.has_value());
        out=*converted;
      } else {
        require(scope.contains(word));
        out=scope.at(word);
      }
    }
    while (take("::")) {
      const auto converted=cast_value(out,type());
      require(converted.has_value());
      out=*converted;
    }
    return out;
  }

  Invocation call(const Scope &scope={}) {
    auto name=consume(Kind::word);
    expect("(");
    std::vector<Literal> values;
    if (!take(")")) {
      do {
        require(values.size()<12);
        values.push_back(datum(scope));
      } while (take(","));
      expect(")");
    }
    return {name,std::move(values)};
  }
};

std::vector<std::vector<Token>> columns(const std::vector<Token> &input) {
  std::vector<std::vector<Token>> parts(1);
  std::vector<std::string> nesting;
  for (const auto &token:input) {
    if (token.kind==Kind::end) break;
    const auto &s=token.text;
    if (token.kind==Kind::symbol) {
      if (s=="(" || s=="[" || s=="{") nesting.push_back(s=="("?")":s=="["?"]":"}");
      if (s==")" || s=="]" || s=="}") {
        require(!nesting.empty() && s==nesting.back());
        nesting.pop_back();
      }
      if (s=="," && nesting.empty()) { parts.emplace_back(); continue; }
    }
    parts.back().push_back(token);
  }
  require(nesting.empty() && parts.size()<=32);
  for (auto &part:parts) {
    require(!part.empty());
    part.push_back({Kind::end,{}});
  }
  return parts;
}

std::optional<Invocation> column(const std::vector<Token> &tokens,const Scope &scope) {
  try {
    Parser parser{tokens};
    auto call=parser.call(scope);
    if (parser.take("as")) parser.consume(Kind::word);
    require(parser.end());
    return call;
  } catch (const Rejected &) { return {}; }
}

std::optional<Literal> anchor(const std::vector<Token> &tokens,const Scope &scope) {
  if (tokens.empty() || tokens.front().kind!=Kind::word || !scope.contains(tokens.front().text)) return {};
  try {
    Parser parser{tokens};
    auto value=parser.datum(scope);
    if (parser.take("as")) parser.consume(Kind::word);
    require(parser.end());
    return value;
  } catch (const Rejected &) { return {}; }
}

std::vector<Scope> bindings(const std::vector<Token> &tokens,bool &require_anchor) {
  Parser parser{tokens};
  parser.expect("(");
  parser.expect("values");
  std::vector<std::vector<Literal>> rows;
  do {
    require(rows.size()<64);
    parser.expect("(");
    std::vector<Literal> cells;
    do {
      require(cells.size()<16);
      cells.push_back(parser.datum());
    } while (parser.take(","));
    parser.expect(")");
    rows.push_back(std::move(cells));
  } while (parser.take(","));
  parser.expect(")");
  parser.take("as");
  parser.consume(Kind::word);
  parser.expect("(");
  std::vector<std::string> names;
  do {
    require(names.size()<16);
    names.push_back(parser.consume(Kind::word));
  } while (parser.take(","));
  parser.expect(")");
  std::optional<std::string> order;
  if (parser.take("order")) {
    parser.expect("by");
    order=parser.consume(Kind::word);
    parser.take("asc");
  }
  require(parser.end());
  require_anchor=rows.size()>1 && !order;
  std::vector<Scope> out;
  std::set<std::int64_t> unique;
  for (const auto &row:rows) {
    require(row.size()==names.size());
    Scope scope;
    for (unsigned j=0;j<names.size();++j) require(scope.emplace(names[j],row[j]).second);
    if (order) {
      require(scope.contains(*order));
      const auto key=integral(scope.at(*order));
      require(key && unique.insert(*key).second);
    }
    out.push_back(std::move(scope));
  }
  if (order) std::ranges::sort(out,[&](const auto &a,const auto &b){
    return *integral(a.at(*order))<*integral(b.at(*order));
  });
  return out;
}

std::optional<J> typed_output(const Type &type,std::string_view raw,unsigned depth) {
  if (depth>8) return {};
  if (type.base=="varchar" && (raw=="NULL" || raw=="(empty)" || raw.find("\\0")!=raw.npos)) return {};
  if (raw=="NULL") return J();
  if (type.base=="varchar") {
    if (raw.size()>4096 || raw.find('\0')!=raw.npos) return {};
    return J(raw=="(empty)"?"":std::string(raw));
  }
  if (int_width(type.base)) {
    const auto n=integer(raw);
    if (!n) return type.base=="hugeint"?wide_integer(raw):std::nullopt;
    const auto width=int_width(type.base);
    if (width<64 && (*n<-(std::int64_t(1)<<(width-1)) || *n>=(std::int64_t(1)<<(width-1)))) return {};
    return wire_integer(*n);
  }
  if (type.base=="boolean") {
    if (raw=="1" || raw=="true") return J(true);
    if (raw=="0" || raw=="false") return J(false);
    return {};
  }
  if (type.base=="decimal") return wire_decimal(std::string(raw),type);
  if (temporal(type.base) && datetime(type.base,std::string(raw))) return object({{type.base,std::string(raw)}});
  if (type.base=="list" && type.arguments.size()==1 && type.arguments[0].base!="varchar" &&
      raw.starts_with("[") && raw.ends_with("]")) {
    auto output=array();
    const auto data=raw.substr(1,raw.size()-2);
    if (data.empty()) return object({{"list",output}});
    unsigned nesting=0;
    std::size_t offset=0;
    for (std::size_t i=0;i<=data.size();++i) {
      if (i==data.size() || (data[i]==',' && !nesting)) {
        auto value=typed_output(type.arguments[0],trim(data.substr(offset,i-offset)),depth+1);
        if (!value || output.size()>=64) return {};
        output.append(*value);
        offset=i+1;
      } else if (data[i]=='[') ++nesting;
      else if (data[i]==']') {
        if (!nesting) return {};
        --nesting;
      }
    }
    if (!nesting) return object({{"list",output}});
  }
  return {};
}
}

std::string Type::name() const {
  if (arguments.empty()) return base;
  auto out=base+"(";
  for (unsigned i=0;i<arguments.size();++i) {
    if (i) out+=",";
    out+=arguments[i].name();
  }
  return out+")";
}

bool transport_supported(const Type &type) {
  if (temporal(type.base) || int_width(type.base) || type.base=="varchar" || type.base=="boolean" ||
      type.base=="float" || type.base=="double" || type.base=="null") return true;
  if (type.base=="decimal") return type.arguments.size()==2;
  return type.base=="list" && type.arguments.size()==1 && transport_supported(type.arguments[0]);
}

unsigned signed_width(const Type &type) { return int_width(type.base); }

std::optional<J> output_value(const Type &type,std::string_view field,char slt_type) {
  if (slt_type=='?' || field.starts_with("<REGEX>:") || field.starts_with("<!REGEX>:") ||
      field.find("${")!=field.npos || field.find("__BUILD_DIRECTORY__")!=field.npos ||
      field.find("__TEST_DIR__")!=field.npos) return {};
  if (type.base=="float" || type.base=="double") return {};
  return typed_output(type,field,0);
}

std::optional<Invocation> example(std::string_view expression) {
  try {
    const auto tokens=lex(expression);
    Parser parser{tokens};
    auto call=parser.call();
    parser.take(";");
    require(parser.end());
    return call;
  } catch (const Rejected &) {
    return {};
  }
}

std::optional<std::vector<Projection>> select(std::string_view statement) {
  try {
    auto tokens=lex(statement);
    if (tokens.size()>1 && tokens[tokens.size()-2].text==";" && tokens[tokens.size()-2].kind==Kind::symbol)
      tokens.erase(tokens.end()-2);
    require(tokens.size()>=3 && tokens.front().kind==Kind::word);
    auto scopes=std::vector<Scope>(1);
    bool require_anchor=false;
    std::vector<Token> expressions(tokens.begin()+1,tokens.end());
    if (tokens.front().text=="values") {
      require(tokens[1].text=="(" && tokens[tokens.size()-2].text==")");
      expressions.erase(expressions.begin());
      expressions.erase(expressions.end()-2);
    } else {
      require(tokens.front().text=="select");
      int level=0;
      for (std::size_t i=0;i<expressions.size();++i) {
        const auto &token=expressions[i];
        if (token.kind==Kind::symbol) {
          if (token.text=="(" || token.text=="[" || token.text=="{") ++level;
          if (token.text==")" || token.text=="]" || token.text=="}") --level;
        }
        if (!level && token.kind==Kind::word && token.text=="from") {
          scopes=bindings({expressions.begin()+i+1,expressions.end()},require_anchor);
          expressions.erase(expressions.begin()+i,expressions.end()-1);
          break;
        }
      }
    }
    const auto cells=columns(expressions);
    std::vector<Projection> output;
    for (const auto &scope:scopes) {
      Projection row;
      row.require_anchor=require_anchor;
      for (const auto &cell:cells) {
        row.calls.push_back(column(cell,scope));
        row.anchors.push_back(anchor(cell,scope));
      }
      output.push_back(std::move(row));
    }
    return output;
  } catch (const Rejected &) {
    return {};
  }
}
}
