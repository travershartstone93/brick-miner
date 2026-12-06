#include "evidence.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace miner::program {
namespace {
struct Token {
  std::string text;
  bool control=false;
};
using Words=std::vector<Token>;
std::optional<Words> tokenize(std::string_view line) {
  Words out;
  std::string word;
  char quote=0;
  bool started=false;
  const auto flush=[&] {
    if(started) out.push_back({word,false});
    word.clear();started=false;
  };
  for(std::size_t i=0;i<line.size();++i) {
    const char c=line[i];
    if(!quote && c=='#' && !started) break;
    if(c==quote) {quote=0;continue;}
    if(quote=='\'') {word+=c;continue;}
    if(c=='$' || c=='`') return {};
    if(c=='\\') {
      if(++i==line.size()) return {};
      if(quote && line[i]!='\\' && line[i]!='"') word+='\\';
      word+=line[i];started=true;continue;
    }
    if(!quote && (c=='\'' || c=='"')) {quote=c;started=true;continue;}
    if(!quote && std::isspace(static_cast<unsigned char>(c))) {flush();continue;}
    if(!quote && std::string_view("<>|;&()").find(c)!=line.npos) {
      if((c=='<' || c=='>') && started && !word.empty() &&
         word.find_first_not_of("0123456789")==word.npos) return {};
      flush();
      std::string op(1,c);
      if(i+1<line.size() && line[i+1]==c && std::string_view("<>|&").find(c)!=line.npos) {
        op+=c;++i;
      }
      out.push_back({op,true});continue;
    }
    if(!quote && std::string_view("*?[]").find(c)!=line.npos) return {};
    started=true;word+=c;
  }
  if(quote) return {};
  flush();
  return out;
}

bool safe_name(const std::string &name) {
  return !name.empty() && name!="." && name!=".." && name.front()!='-' &&
      name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==name.npos;
}

std::optional<std::string> unescape(std::string_view text) {
  std::string out;
  for(std::size_t i=0;i<text.size();++i) {
    if(text[i]!='\\') {out+=text[i];continue;}
    if(++i==text.size()) return {};
    if(text[i]=='n') out+='\n';
    else if(text[i]=='r') out+='\r';
    else if(text[i]=='t') out+='\t';
    else if(text[i]=='\\') out+='\\';
    else if(text[i]=='0' && (i+1==text.size() || !std::isdigit(static_cast<unsigned char>(text[i+1])))) out+='\0';
    else return {};
  }
  return out;
}

std::optional<std::string> printf_data(const Words &words) {
  if(words.size()<2 || words.front().text!="printf" ||
      std::any_of(words.begin(),words.end(),[](const Token &w){return w.control;})) return {};
  const auto format=unescape(words[1].text);
  if(!format) return {};
  if(format->find('%')==format->npos && words.size()==2) return format;
  if(*format!="%s" && *format!="%s\n") return {};
  if(words.size()==2) return format->ends_with('\n')?"\n":"";
  std::string data;
  for(std::size_t i=2;i<words.size();++i) {
    data+=words[i].text;
    if(format->ends_with('\n')) data+='\n';
  }
  return data;
}

std::string hex(std::string_view bytes) {
  constexpr std::string_view digits="0123456789abcdef";
  std::string out;
  for(unsigned char c:bytes) {out+=digits[c>>4];out+=digits[c&15];}
  return out;
}
struct Literal {std::string data;unsigned line;};
struct Call {J input;unsigned line;};
using Files=std::map<std::string,Literal>;

void collect(const Source &source,const std::string &member,const std::set<std::string> &programs,J &accounts) {
  std::istringstream stream(source.read(member));
  Files files;
  std::map<std::string,Call> outputs;
  unsigned line=0;
  const auto clear=[&]{files.clear();outputs.clear();};
  for(std::string text;std::getline(stream,text);) {
    ++line;
    const auto start=line;
    auto parsed=tokenize(text);
    if(!parsed) {clear();continue;}
    auto &words=*parsed;
    if(words.empty()) continue;
    bool success_guard=false;
    if(words.size()>=3 && words[words.size()-2].control && words[words.size()-2].text=="||" &&
       (words.back().text=="fail=1" || words.back().text=="framework_failure_")) {
      words.resize(words.size()-2);success_guard=true;
    }
    if(words.size()==3 && (words[0].text=="compare" || words[0].text=="compare_") &&
       !words[1].control && !words[2].control) {
      const auto expected=files.find(words[1].text);
      const auto actual=outputs.find(words[2].text);
      if(expected!=files.end() && actual!=outputs.end()) {
        auto test=object({{"invocation",actual->second.input},
                          {"expected_stdout_hex",hex(expected->second.data)},
                          {"call_line",actual->second.line},{"expected_line",expected->second.line},
                          {"assertion",source.location(member,line)}});
        accounts[test["invocation"]["program"].asString()].append(test);
      }
      continue;
    }
    std::string target,stdin_hex,delimiter;
    Words command;
    bool bad=false,stdin_bound=false;
    for(std::size_t i=0;i<words.size();) {
      const auto &w=words[i++];
      if(!w.control || w.text=="|") {command.push_back(w);continue;}
      if(i==words.size() || words[i].control) {bad=true;break;}
      const auto file=words[i++].text;
      if(!safe_name(file)) {bad=true;break;}
      if(w.text==">" && target.empty()) target=file;
      else if(w.text=="<" && !stdin_bound && files.contains(file)) {
        stdin_hex=hex(files.at(file).data);stdin_bound=true;
      }
      else if(w.text=="<<" && delimiter.empty()) delimiter=file;
      else {bad=true;break;}
    }
    if(!delimiter.empty()) {
      std::string literal;
      bool terminated=false,opaque=false;
      for(std::string data;std::getline(stream,data);) {
        ++line;
        if(data==delimiter) {terminated=true;break;}
        if(data.find_first_of("$`\\")!=data.npos || literal.size()+data.size()>4096) opaque=true;
        if(!opaque) literal+=data+'\n';
      }
      if(!bad && terminated && !opaque && command.size()==1 && command[0].text=="cat" && !target.empty()) {
        outputs.erase(target);files[target]={literal,start};
      } else clear();
      continue;
    }
    if(bad || target.empty() || command.empty()) {clear();continue;}
    auto pipe=std::find_if(command.begin(),command.end(),[](const Token &w){return w.control;});
    const bool piped=pipe!=command.end();
    if(piped) {
      const auto data=printf_data(Words(command.begin(),pipe));
      if(!data || stdin_bound) {clear();continue;}
      stdin_hex=hex(*data);
      stdin_bound=true;
      command.erase(command.begin(),pipe+1);
    }
    files.erase(target);
    outputs.erase(target);
    if(command.empty() || std::any_of(command.begin(),command.end(),[](const Token &w){return w.control;})) {
      clear();continue;
    }
    if(const auto literal=printf_data(command);literal && literal->size()<=4096 && !piped) {
      files[target]={*literal,start};continue;
    }
    // Recognize a file-to-file fixture copy only when the source is already
    // independent literal data. Unknown commands end the bounded proof.
    if(!programs.contains(command[0].text) || !success_guard) {clear();continue;}
    auto args=array(),inputs=object();
    for(std::size_t i=1;i<command.size();++i) {
      const auto &arg=command[i].text;
      args.append(arg);
      if(files.contains(arg)) inputs[arg]=hex(files.at(arg).data);
    }
    outputs[target]={object({{"program",command[0].text},{"argv",args},{"stdin_hex",stdin_hex},{"stdin_bound",stdin_bound},
      {"files_hex",inputs},{"expected_exit",0}}),start};
  }
}
}

J literal_comparisons(const Source &source,const std::set<std::string> &programs) {
  auto results=object();
  for(const auto &[name,data]:source.files) {
    if((name.starts_with("tests/") || name.starts_with("testsuite/")) &&
       (name.ends_with(".sh") || Path(name).extension().empty()) && data.size()<=128*1024)
      collect(source,name,programs,results);
  }
  add_literal_tables(source,programs,results);
  return results;
}
}
