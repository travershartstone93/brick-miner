#include "evidence.hpp"

#include <algorithm>
#include <cctype>
#include <regex>
#include <sstream>

namespace miner::program {
namespace {
struct Definition {std::string member,symbol,name;unsigned line;};

std::map<std::string,unsigned> headings(const Source &source,const std::string &file) {
  std::istringstream in(source.read(file));
  std::map<std::string,unsigned> result;
  unsigned line=0;
  for(std::string text;std::getline(in,text);) {
    ++line;
    if(text.starts_with("@section ")) result.try_emplace(text.substr(9),line);
  }
  return result;
}

J examples(const Source &source,const std::string &name) {
  auto output=array();
  const auto stem="fate-filter-"+name;
  for(const auto &[member,body]:source.files) {
    if(!member.starts_with("tests/fate/") || !member.ends_with(".mak") || body.find(stem)==body.npos) continue;
    std::istringstream lines(body);
    unsigned line=0;
    for(std::string text;std::getline(lines,text);) {
      ++line;
      if(!text.starts_with(stem) || text.size()<=stem.size() ||
          (text[stem.size()]!='-' && text[stem.size()]!=':')) continue;
      const auto colon=text.find(':'),cmd=text.find("CMD",colon);
      if(colon==text.npos || cmd==text.npos) continue;
      const auto ref="tests/ref/fate/"+text.substr(5,colon-5);
      if(!source.files.contains(ref)) continue;
      output.append(object({{"test",source.location(member,line)},{"stored_reference",source.location(ref)},
        {"interpretation","upstream regression output with independence unestablished"}}));
      if(output.size()==4) return output;
    }
  }
  return output;
}

J math_examples(const Source &source,const Definition &definition,const J &manual) {
  auto cases=array();
  if(manual.isNull()) return cases;
  const auto first=manual["line"].asUInt();
  unsigned line=0;
  std::istringstream doc(source.read("doc/filters.texi"));
  std::string paragraph;
  for(std::string text;std::getline(doc,text);) {
    if(++line<=first) continue;
    if(text.starts_with("@section ") || line>first+65) break;
    paragraph+=text+'\n';
  }

  const auto append=[&](const std::string &group,const J &input,const J &expected,const J &wrong,const std::string &formula) {
    cases.append(object({{"operation_group",group},{"input",input},{"expected",expected},{"competing_behavior",wrong},
      {"origin",object({{"kind","independent_rule"},{"method",formula},{"evidence",array({manual})}})}}));
  };

  const auto &name=definition.name;
  if(name=="volume" && paragraph.find("@var{output_volume} = @var{volume} * @var{input_volume}")!=paragraph.npos) {
    for(int gain:{2,-1}) {
      auto input=array({1,-3,5,-7}),expect=array(),wrong=array();
      for(const auto &amplitude:input) {
        expect.append(amplitude.asInt()*gain);
        wrong.append(amplitude.asInt()+gain);
      }
      append("audio.pcm.unclipped_scalar_gain",
          object({{"gain",gain},{"samples",input},{"sample_format","flt"},{"channels",1}}),
          expect,wrong,"multiply bounded PCM amplitudes by the signed manual's scalar gain");
    }
  }

  // A reflection is derived from the documented axis. Use a nonsquare
  // coordinate grid, where rendering the competing axis changes values.
  const bool horizontal=name=="hflip" && paragraph.find("horizontally")!=paragraph.npos;
  const bool vertical=name=="vflip" && paragraph.find("vertically")!=paragraph.npos;
  if(horizontal || vertical) for(unsigned width:{2u,4u}) {
    const unsigned height=3;
    auto input=array(),expect=array(),wrong=array();
    for(unsigned y=0;y<height;++y) for(unsigned x=0;x<width;++x) {
      input.append(10*y+x);
      const auto reflected_x=width-x-1,reflected_y=height-y-1;
      expect.append(horizontal?10*y+reflected_x:10*reflected_y+x);
      wrong.append(vertical?10*y+reflected_x:10*reflected_y+x);
    }
    append("video.gray8.rectangular_reflection",
           object({{"width",width},{"height",height},{"pixels",input},{"axis",horizontal?"columns":"rows"}}),
           expect,wrong,"independent integer-coordinate reflection with the competing axis as control");
  }
  return cases;
}

std::string uppercase(std::string title) {
  for(auto &c:title) c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return title;
}
}

J registered_media_modules(const Source &source) {
  auto out=array();
  if(!source.files.contains("libavfilter/allfilters.c") || !source.files.contains("libavfilter/Makefile") ||
     !source.files.contains("doc/filters.texi")) return out;
  const auto &registry=source.read("libavfilter/allfilters.c");
  const auto &rules=source.read("libavfilter/Makefile");
  const auto titles=headings(source,"doc/filters.texi");
  const std::regex descriptor(R"((^|\n)const[ \t]+FFFilter[ \t]+(ff_(af|vf)_[a-z0-9_]+)[ \t]*=[ \t]*\{)");
  const std::regex public_name(R"re(\.p\.name[ \t]*=[ \t]*"([a-z0-9_]+)")re");
  std::map<std::pair<std::string,std::string>,Definition> definitions;
  for(const auto &[member,body]:source.files) {
    if(!member.starts_with("libavfilter/") || !member.ends_with(".c")) continue;
    for(std::sregex_iterator cursor(body.begin(),body.end(),descriptor),end;cursor!=end;++cursor) {
      const auto &match=*cursor;
      const auto module=match[2].str(),kind=match[3].str();
      const auto pos=static_cast<std::size_t>(match.position());
      const auto from=pos+match.length(),until=body.find("\n};",from);
      if(until==body.npos || until-from>16384 || registry.find("extern const FFFilter "+module+";")==registry.npos) continue;
      const auto initializer=body.substr(from,until-from);
      std::smatch named;
      if(!std::regex_search(initializer,named,public_name)) continue;
      const auto name=named[1].str();
      const auto line=static_cast<unsigned>(std::count(body.begin(),body.begin()+pos,'\n'))+(pos?2:1);
      check(definitions.emplace(std::pair{kind,name},Definition{member,module,name,line}).second,
            "Ambiguous public media registration "+kind+"/"+name);
    }
  }
  const auto alias=[&](const std::string &kind,const std::string &name) {
    for(const auto *suffix:{"_vulkan","_opencl","_vaapi","_cuda","_qsv","_npp","_videotoolbox","_d3d11","_amf","_metal"}) {
      if(!name.ends_with(suffix)) continue;
      const auto base=name.substr(0,name.size()-std::string_view(suffix).size());
      if(definitions.contains({kind,base})) return base;
    }
    return name;
  };
  for(const auto &[key,d]:definitions) {
    const auto &[kind,name]=key;
    const auto canonical=alias(kind,name);
    const auto config="CONFIG_"+uppercase(name)+"_FILTER";
    const auto build=rules.find("OBJS-$("+config+")");
    const auto title=titles.find(name);
    const auto doc=title==titles.end()?J():source.location("doc/filters.texi",title->second);
    const auto cases=examples(source,name);
    const auto witnesses=math_examples(source,d,doc);
    const auto definition=source.location(d.member,d.line);
    auto row=object({{"candidate_id",sha(dump(array({"unllm.program-registered-module/1",
       source.registration["archive"]["sha256"],definition,d.symbol}),false))},
       {"source_id",source.registration["source_id"]},{"route","source_module"},{"definition",definition},
       {"symbol",d.symbol},{"public_name",name},{"inventory_group",kind+"/"+canonical},
       {"abi",object({{"kind","FFFilter registration inside libavfilter"},{"configuration",config},
         {"media",kind=="af"?"audio":"video"}})},{"documentation",doc},{"upstream_regression_references",cases},
       {"witnesses",witnesses},{"operation_group",witnesses.empty()?J():witnesses[0]["operation_group"]},
       {"disposition","closure_unproved"},
       {"reason","Registered source module needs an approved dependency closure and ordinary callable worker"}});
    if(build!=rules.npos) row["build_location"]=source.location("libavfilter/Makefile",
       static_cast<unsigned>(std::count(rules.begin(),rules.begin()+build,'\n'))+1);
    if(canonical!=name) row["normalized_provider_alias_of"]=canonical;
    out.append(row);
  }
  return out;
}
}
