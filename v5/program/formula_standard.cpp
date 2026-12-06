#include "formula.hpp"

#include <libxml/HTMLparser.h>
#include <libxml/tree.h>
#include <QString>
#include <algorithm>
#include <memory>
#include <regex>

namespace miner::program {
namespace {
std::string node_text(xmlNodePtr node) {
  auto *raw=xmlNodeGetContent(node);
  const auto text=QString::fromUtf8(reinterpret_cast<const char *>(raw)).simplified().toStdString();
  xmlFree(raw);
  return text;
}
bool tag(xmlNodePtr node,const char *name) {
  return node->type==XML_ELEMENT_NODE && xmlStrEqual(node->name,BAD_CAST name);
}
std::string compact(std::string_view text) {return QString::fromUtf8(text.data(),text.size()).simplified().toStdString();}
std::string upper(const std::string &text) {return QString::fromStdString(text).toUpper().toStdString();}

std::string kind(std::string_view text) {
  for(const auto &[prefix,normalized]:std::vector<std::pair<std::string_view,std::string_view>>{
    {"NumberSequenceList","numbers"},{"NumberSequence","numbers"},{"ReferenceList","range"},{"Reference","range"},
    {"Array","array"},{"TextSequenceList","texts"},{"TextSequence","texts"},
    {"LogicalSequenceList","booleans"},{"LogicalSequence","booleans"},{"DateSequence","dates"},
    {"Sequence","numbers"},{"Logical","boolean"},{"Boolean","boolean"},{"Integer","integer"},
    {"PositiveInteger","integer"},{"Number","number"},{"Basis","basis"},{"Time","date"},{"Date","date"},{"Text","text"},
    {"String","text"},{"Complex","complex"},{"Scalar","scalar"},{"Any","scalar"},{"Value","scalar"},
    {"Database","database"},{"Field","field"},{"Criteria","criteria_table"},{"Criterion","criterion"},
    {"BytePosition","integer"},{"ByteLength","integer"}})
    if(text.starts_with(prefix)) return std::string(normalized);
  return {};
}
void parameters(FormulaStandard &entry,const std::string &operation) {
  const auto &syntax=entry.syntax;
  auto left=syntax.find('('),right=syntax.rfind(')');
  if(left==syntax.npos || left>=right || compact(std::string_view(syntax).substr(0,left))!=operation) return;
  bool optional=false;
  for(auto begin=left+1;begin<right;) {
    const auto cut=std::min(syntax.find(';',begin),right);
    auto desc=compact(std::string_view(syntax).substr(begin,cut-begin));
    begin=cut+1;
    if(desc.empty() || desc=="..." || desc=="]" || desc=="}") continue;
    if(desc.front()=='[') optional=true;
    const bool next_optional=desc.back()=='[';
    if(next_optional) desc=compact(std::string_view(desc).substr(0,desc.size()-1));
    const auto pos=desc.find_first_not_of("[{ ");
    if(pos==desc.npos) continue;
    desc=desc.substr(pos);
    if(desc.starts_with("ForceArray ")) desc=desc.substr(11);
    auto type=kind(desc);
    if(type.empty()) return;
    const auto space=desc.find(' ');
    auto name=space==desc.npos?std::string():desc.substr(space+1);
    name=compact(name.substr(0,name.find_first_of("[{}]")));
    entry.parameters.push_back({type,name,optional});
    if(next_optional || desc.find('[')!=desc.npos) optional=true;
  }
}
void read_headings(xmlNodePtr start,std::map<std::string,FormulaStandard> &out) {
  const std::regex title(R"(^(6\.[0-9]+\.[0-9]+) ([A-Z][A-Z0-9.]*)$)");
  for(auto node=start;node;node=node->next) {
    if(tag(node,"h3")) {
      const auto text=node_text(node);
      std::smatch m;
      if(std::regex_match(text,m,title)) {
        FormulaStandard result;
        result.section=m[1].str();result.line=std::max<long>(1,xmlGetLineNo(node));
        for(auto e=node->next;e && !tag(e,"h3") && !tag(e,"h2");e=e->next) if(tag(e,"p")) {
          const auto line=node_text(e);
          if(line.starts_with("Summary:") && result.summary.empty()) result.summary=compact(std::string_view(line).substr(8));
          if(line.starts_with("Syntax:") && result.syntax.empty()) result.syntax=compact(std::string_view(line).substr(7));
          if(line.starts_with("Returns:") && result.result.empty()) result.result=compact(std::string_view(line).substr(8));
        }
        parameters(result,m[2].str());
        out.try_emplace(m[2].str(),std::move(result));
      }
    }
    if(node->children) read_headings(node->children,out);
  }
}

J val(const FormulaParameter &field,unsigned row,unsigned col) {
  const auto label=upper(field.name);
  const int integers[]={2,5,-3,1,4,8,0,6,12,3,10,7,9,20,11,17};
  const double numbers[]={2,5,-3,1,4,.25,0,6,12,.5,10,7,.95,20,11,.05};
  const auto i=(row+3*col)%16;
  if(field.kind=="boolean") return bool((row>>(col%5))&1);
  if(field.kind=="database") {
    const auto base=static_cast<int>(row);
    return array({array({"Value","Group"}),array({base+2,"Single"}),array({base+5,"Multiple"}),
      array({base+8,"Multiple"}),array({base+11,"Other"})});
  }
  if(field.kind=="field") return "Value";
  if(field.kind=="criteria_table") return array({array({"Group"}),array({row%2?"Single":"Multiple"})});
  if(field.kind=="criterion") return row%2?">2":"<7";
  if(field.kind=="booleans") return array({J(row%2==0),J(row%3==0),J(row%5==0),J(true)});
  if(field.kind=="text") {
    const std::string strings[]={"Alpha","aBc","  spaced  ","17","MCM","0A","","north","aa","TéST","true","2.5","x y","*","off","1+2i"};
    return strings[i];
  }
  if(field.kind=="complex") {
    const std::string numbers[]={"1+2i","3-4i","2","-1+i"};
    return numbers[i%4];
  }
  if(field.kind=="date") return 44000+17*row+31*col;
  if(field.kind=="dates") return array({44000+3*row,44030+4*row,44100+row,44200+row});
  if(field.kind=="texts") return row%2?array({"b","a","b",""}):array({"x","y","z","y"});
  if(field.kind=="basis" || label=="BASIS") return row%5;
  if(label=="FREQUENCY") return 1u<<(row%3);
  if(field.kind=="integer" || label.find("INDEX")!=label.npos) return integers[i];
  if(field.kind=="scalar" && row%5==4) return "sample "+std::to_string(col);
  if(field.kind=="numbers" || field.kind=="range" || field.kind=="array") {
    const int a=integers[i],b=integers[(i+4)%16],c=integers[(i+9)%16];
    if(row%3==0 || field.kind=="array") return array({array({a,b}),array({c,c+3})});
    return array({a,b,c,2*col+1});
  }
  if(label.find("PROB")!=label.npos || label=="RATE" || label=="ALPHA" || label=="PERCENTILE") {
    const double probabilities[]={.1,.25,.7,.95,.5,.05,.82,.4};
    return probabilities[i%8];
  }
  return numbers[i];
}
}

std::map<std::string,FormulaStandard> openformula(const Path &path) {
  const auto html=bytes(path);
  using Tree=std::unique_ptr<xmlDoc,decltype(&xmlFreeDoc)>;
  Tree document(htmlReadMemory(html.data(),static_cast<int>(html.size()),nullptr,nullptr,
        HTML_PARSE_NONET|HTML_PARSE_NOERROR|HTML_PARSE_NOWARNING|HTML_PARSE_BIG_LINES),xmlFreeDoc);
  check(bool(document),"Cannot parse pinned OpenFormula HTML");
  std::map<std::string,FormulaStandard> out;
  read_headings(xmlDocGetRootElement(document.get()),out);
  check(out.size()>=350,"Normative OpenFormula heading inventory is incomplete");
  return out;
}

J formula_arguments(const FormulaStandard &s,std::string_view abi) {
  auto out=array();
  if(s.syntax.empty() || s.parameters.empty()) return out;
  const auto mandatory=static_cast<unsigned>(std::count_if(s.parameters.begin(),s.parameters.end(),
      [](const FormulaParameter &p){return !p.optional;}));
  unsigned lower=mandatory,upper=s.parameters.size();
  if(!abi.empty()) {
    const auto optional=abi.find('|');
    const auto exact_min=static_cast<unsigned>(optional==abi.npos?abi.size():optional);
    const auto exact_max=static_cast<unsigned>(optional==abi.npos?abi.size():abi.size()-1);
    lower=std::max(lower,exact_min);upper=std::min(upper,exact_max);
  }
  if(lower>upper || upper==0 || upper>12) return out;
  std::set<std::string> unique;
  for(unsigned row=0;row<32;++row) {
    const auto n=row<16?std::max(1u,lower):upper;
    auto args=array();
    for(unsigned i=0;i<n;++i) args.append(val(s.parameters[i],row,i));
    if(unique.insert(dump(args,false)).second) out.append(args);
  }
  if(lower==upper && lower>=2 && s.parameters[0].kind==s.parameters[1].kind) {
    for(Json::ArrayIndex i=0;i<std::min<Json::ArrayIndex>(3,out.size());++i) {
      auto reversed=out[i];
      std::swap(reversed[0],reversed[1]);
      if(unique.insert(dump(reversed,false)).second) out.append(reversed);
    }
  }
  return out;
}
}
