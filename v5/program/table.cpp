#include "evidence.hpp"

#include <cctype>
#include <regex>
#include <sstream>

namespace miner::program {
namespace {
struct Lexeme {std::string text;unsigned line;char kind;};
using Code=std::vector<Lexeme>;

Code lex(std::string_view input) {
  Code result;
  unsigned line=1;
  for(std::size_t i=0;i<input.size();) {
    const auto first=input[i++];
    if(first=='\n') {++line;continue;}
    if(std::isspace(static_cast<unsigned char>(first))) continue;
    if(first=='#') {
      const auto next=input.find('\n',i);
      i=next==input.npos?input.size():next;
      continue;
    }
    if(first=='\'' || first=='"') {
      std::string value;
      bool good=true,closed=false;
      const auto origin=line;
      for(;i<input.size();++i) {
        const auto c=input[i];
        if(c==first) {++i;closed=true;break;}
        if(c=='\n') ++line;
        if(first=='"' && (c=='$' || c=='@')) good=false;
        if(c!='\\' || i+1==input.size()) {value+=c;continue;}
        const auto next=input[++i];
        if(next=='\\' || next==first) value+=next;
        else if(first=='\'') {value+='\\';value+=next;}
        else if(next=='n') value+='\n';
        else if(next=='t') value+='\t';
        else if(next=='r') value+='\r';
        else if(next=='0' && (i+1==input.size() || !std::isdigit(static_cast<unsigned char>(input[i+1])))) value+='\0';
        else good=false;
      }
      result.push_back({value,origin,(closed && good)?'s':'?'});
    } else if(std::isalnum(static_cast<unsigned char>(first)) || first=='_' || first=='-') {
      const auto start=i-1;
      while(i<input.size() &&
          (std::isalnum(static_cast<unsigned char>(input[i])) || std::string_view("_-+.").find(input[i])!=input.npos)) ++i;
      result.push_back({std::string(input.substr(start,i-start)),line,'w'});
    } else result.push_back({std::string(1,first),line,'p'});
  }
  return result;
}
bool at(const Code &c,std::size_t i,std::string_view text) {
  return i<c.size() && c[i].kind!='s' && c[i].kind!='?' && c[i].text==text;
}
std::size_t end(const Code &c,std::size_t start,std::string_view open,std::string_view close) {
  unsigned depth=0;
  for(auto i=start;i<c.size();++i) {
    if(at(c,i,open)) ++depth;
    if(at(c,i,close) && depth && --depth==0) return i;
  }
  return c.size();
}
std::string encode(std::string_view bytes) {
  constexpr std::string_view digits="0123456789abcdef";
  std::string out;
  for(unsigned char c:bytes) {out+=digits[c>>4];out+=digits[c&15];}
  return out;
}
Strings words(const std::string &literal,bool &sound) {
  if(literal.find_first_of("'\"\\$`&;|<>*?[]")!=literal.npos) {sound=false;return {};}
  std::istringstream input(literal);
  Strings result;
  for(std::string token;input>>token;) result.push_back(token);
  return result;
}

std::optional<J> tuple(const Source &source,const std::string &file,const std::string &program,
                       const Code &c,std::size_t start,std::size_t last) {
  if(start+2>=last || c[start+1].kind!='s' || !at(c,start+2,",")) return {};
  Strings args;
  J given,expected;
  for(auto i=start+3;i<last;) {
    if(at(c,i,",")) {++i;continue;}
    if(c[i].kind=='s') {
      bool sound=true;
      append(args,words(c[i++].text,sound));
      if(!sound) return {};
      continue;
    }
    if(at(c,i,"qw") && at(c,i+1,"(")) {
      const auto stop=end(c,i+1,"(",")");
      if(stop>=last) return {};
      for(auto n=i+2;n<stop;++n) {
        if(c[n].kind!='w') return {};
        args.push_back(c[n].text);
      }
      i=stop+1;continue;
    }
    if(!at(c,i,"{") || i+5>=last || !at(c,i+2,"=") || !at(c,i+3,">")) return {};
    const auto stop=end(c,i,"{","}");
    if(stop!=i+5 || c[i+4].kind!='s') return {};
    if(at(c,i+1,"IN") && given.isNull()) given=encode(c[i+4].text);
    else if(at(c,i+1,"OUT") && expected.isNull()) expected=encode(c[i+4].text);
    else return {};
    i=stop+1;
  }
  if(!expected.isString() || expected.asString().size()>8192 || given.asString().size()>8192) return {};
  return object({{"invocation",object({{"program",program},{"argv",string_array(args)},
    {"stdin_hex",given.asString()},{"stdin_bound",given.isString()},{"files_hex",object()},{"expected_exit",0}})},
    {"expected_stdout_hex",expected},{"call_line",c[start].line},{"expected_line",c[start].line},
    {"assertion",source.location(file,c[start].line)},{"upstream_case",c[start+1].text}});
}
}

void add_literal_tables(const Source &source,const std::set<std::string> &programs,J &results) {
  const std::regex driver(R"(\bmy[ \t]+\$prog[ \t]*=[ \t]*'([a-z0-9_-]+)'[ \t]*;)");
  for(const auto &[member,body]:source.files) {
    if(!member.starts_with("tests/") || !member.ends_with(".pl") || body.size()>128*1024) continue;
    std::smatch match;
    if(!std::regex_search(body,match,driver) || !programs.contains(match[1].str())) continue;
    const auto name=match[1].str();
    const auto tokens=lex(body);
    for(std::size_t i=0;i+3<tokens.size();++i) {
      if(!at(tokens,i,"@") || !at(tokens,i+1,"Tests") || !at(tokens,i+2,"=") || !at(tokens,i+3,"(")) continue;
      const auto stop=end(tokens,i+3,"(",")");
      if(stop==tokens.size()) break;
      for(auto j=i+4;j<stop;++j) if(at(tokens,j,"[")) {
        const auto last=end(tokens,j,"[","]");
        if(last>=stop) break;
        if(const auto row=tuple(source,member,name,tokens,j,last)) results[name].append(*row);
        j=last;
      }
      i=stop;
    }
  }
}
}
