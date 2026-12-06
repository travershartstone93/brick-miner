#include "evidence.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <regex>
#include <sstream>

namespace miner::program {
namespace {
void bump(J &counts,const std::string &key) {counts[key]=counts[key].asUInt64()+1;}
std::vector<std::string> records(std::string_view text) {
  std::vector<std::string> result;
  for(std::size_t begin=0;begin<text.size();) {
    const auto cut=text.find('\n',begin);
    const auto end=cut==text.npos?text.size():cut+1;
    result.emplace_back(text.substr(begin,end-begin));
    begin=end;
  }
  return result;
}
std::string encode(std::string_view input) {
  constexpr std::string_view digits="0123456789abcdef";
  std::string out;
  for(unsigned char c:input) {out+=digits[c>>4];out+=digits[c&15];}
  return out;
}
std::string decode(std::string_view input) {
  constexpr std::string_view digits="0123456789abcdef";
  check(input.size()%2==0,"Malformed operand bytes");
  std::string output;
  for(std::size_t i=0;i<input.size();i+=2) {
    auto a=digits.find(input[i]),b=digits.find(input[i+1]);
    check(a!=digits.npos && b!=digits.npos,"Malformed operand bytes");
    output+=static_cast<char>(a*16+b);
  }
  return output;
}
struct Outcome {std::string group,expected,alternative;};
std::optional<unsigned> positive(std::string_view value) {
  unsigned count=0;
  const auto parsed=std::from_chars(value.data(),value.data()+value.size(),count);
  if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || count>4096) return {};
  return count;
}
std::optional<Outcome> text_reference(const J &input) {
  auto args=strings(input["argv"]);
  const auto name=input["program"].asString();
  const auto &files=input["files_hex"];
  auto data=decode(input["stdin_hex"].asString());
  bool bound=input["stdin_bound"].asBool();
  if(!args.empty() && files.isMember(args.back())) {
    data=decode(files[args.back()].asString()); args.pop_back();bound=true;
  }
  // A deliberately narrow common text model. For these operations only a
  // single input of ASCII, complete LF records is part of the witness.
  if(!bound ||
      std::any_of(data.begin(),data.end(),[](unsigned char c){return c>127 || (!c);})) return {};
  if((name=="head" || name=="tail") && !args.empty() && args.front().starts_with("-c")) {
    std::string_view count=args.front();
    count.remove_prefix(2);
    if(count.empty() && args.size()==2) count=args[1];
    else if(args.size()!=1) return {};
    const auto amount=positive(count);
    if(!amount) return {};
    const auto n=std::min<std::size_t>(data.size(),*amount);
    const auto front=data.substr(0,n),back=data.substr(data.size()-n);
    return name=="head"?Outcome{"bytes.take_prefix",front,back}:Outcome{"bytes.take_suffix",back,front};
  }
  if(name=="expand") {
    unsigned period=8;
    if(args.size()==1 && args[0].starts_with("--tabs=")) {
      const auto n=positive(std::string_view(args[0]).substr(7));
      if(!n || !*n || *n>80) return {};
      period=*n;
    } else if(!args.empty()) return {};
    std::string output;
    unsigned col=0;
    for(char c:data) {
      if(c=='\t') {
        const auto offset=period-col%period;
        output.append(offset,' ');col+=offset;
      } else if(c=='\n') {output+=c;col=0;}
      else if(c>=32 && c<127) {output+=c;++col;}
      else return {};
    }
    return Outcome{"text.expand_periodic_ascii_tab_stops",output,data};
  }
  if(name!="uniq" && !data.ends_with('\n')) return {};
  auto lines=records(data);
  const auto n=lines.size();
  if(name=="sort" && args.empty()) {
    std::stable_sort(lines.begin(),lines.end());
    return Outcome{"text.sort_records.c_byte_order",join(lines,""),data};
  }
  if(name=="tac" && args.empty()) {
    std::reverse(lines.begin(),lines.end());
    return Outcome{"text.reverse_record_order.lf",join(lines,""),data};
  }
  if(name=="uniq" && args.empty()) {
    for(auto &line:lines) if(!line.ends_with('\n')) line+='\n';
    lines.erase(std::unique(lines.begin(),lines.end()),lines.end());
    return Outcome{"text.collapse_adjacent_equal_records.lf",join(lines,""),data};
  }
  if(name=="wc" && args==Strings{"-l"} && files.empty())
    return Outcome{"text.count_lf_delimiters",std::to_string(n)+"\n",std::to_string(data.size())+"\n"};
  if(name=="sed" && args.size()==2 && args[0]=="-n") {
    const std::regex pattern(R"(^([01]),/([A-Za-z0-9]+)/p$)");
    std::smatch match;
    if(!std::regex_match(args[1],match,pattern)) return {};
    const auto token=match[2].str();
    const auto prefix=[&](std::size_t first_check) {
      std::string output;
      for(std::size_t i=0;i<lines.size();++i) {
        output+=lines[i];
        if(i>=first_check && lines[i].find(token)!=lines[i].npos) break;
      }
      return output;
    };
    const auto start=match[1]=="0"?0u:1u;
    return Outcome{"text.print_line_range_ending_at_literal_match",prefix(start),prefix(1-start)};
  }
  if(name=="head" || name=="tail") {
    unsigned count=10;
    if(args.size()==2 && args[0]=="-n") {
      const auto n=positive(args[1]);
      if(!n) return {};
      count=*n;
    } else if(!args.empty()) return {};
    const auto width=std::min<std::size_t>(n,count);
    std::vector<std::string> first(lines.begin(),lines.begin()+width),last(lines.end()-width,lines.end());
    return name=="head"?Outcome{"text.select_first_records.lf",join(first,""),join(last,"")}:
                          Outcome{"text.select_last_records.lf",join(last,""),join(first,"")};
  }
  return {};
}

std::optional<J> manual(const Source &source,const std::string &program) {
  for(const auto &[member,body]:source.files) {
    if(!member.ends_with(".texi")) continue;
    std::istringstream lines(body);
    unsigned line=0;
    for(std::string text;std::getline(lines,text);) {
      ++line;
      if((program=="sed" && text.starts_with("@node Range Addresses")) ||
         text=="@node "+program+" invocation" || text.starts_with("@section "+program+":") ||
         text.starts_with("@section @command{"+program+"}:"))
        return source.location(member,line);
    }
  }
  return {};
}

struct Program {
  std::string name,member;
  unsigned line;
};
std::map<std::string,Program> entry_points(const Source &source) {
  std::map<std::string,Program> programs;
  const std::regex main(R"((^|\n)[ \t]*(int[ \t]+)?main[ \t]*\([ \t]*(int|void))");
  for(const auto &[member,body]:source.files) {
    const auto path=Path(member);
    if(!member.starts_with("src/") && path.has_parent_path() && path.parent_path().string()!=source.registration["source_id"].asString()) continue;
    const auto ext=path.extension().string();
    if(ext!=".c" && ext!=".cc" && ext!=".cpp") continue;
    std::smatch found;
    if(!std::regex_search(body,found,main)) continue;
    const auto pos=static_cast<std::size_t>(found.position());
    const auto line=static_cast<unsigned>(std::count(body.begin(),body.begin()+pos,'\n'))+(pos?2:1);
    auto name=path.stem().string();
    if(name=="main") {
      const auto &proposal=source.registration["archive_root"].asString();
      const auto suffix="-"+source.registration["revision"].asString();
      if(!proposal.ends_with(suffix)) continue;
      name=proposal.substr(0,proposal.size()-suffix.size());
    }
    check(programs.emplace(name,Program{name,member,line}).second,"Ambiguous source entry for "+name);
  }
  return programs;
}

J matched_witnesses(const Source &source,const Program &program,const J &comparisons) {
  auto out=array();
  const auto description=manual(source,program.name);
  if(!description) return out;
  std::set<std::string> fingerprints;
  for(const auto &test:comparisons) {
    const auto &invocation=test["invocation"];
    const auto result=text_reference(invocation);
    if(!result || result->expected==result->alternative ||
       encode(result->expected)!=test["expected_stdout_hex"].asString() ||
       !fingerprints.insert(dump(invocation,false)).second) continue;
    out.append(object({{"input",invocation},{"expected",object({{"stdout_hex",encode(result->expected)},{"exit",0}})},
      {"operation_group",result->group},{"competing_behavior",object({{"stdout_hex",encode(result->alternative)}})},
      {"origin",object({{"kind","independent_rule"},{"method","bounded C++ LF-record algebra checked against literal upstream comparison"},
         {"evidence",array({*description,test["assertion"]})},{"test_extraction",test}})}}));
  }
  return out;
}

J closed_integer_witnesses(const Source &source,const J &record) {
  auto witnesses=array();
  if(record["parameters"]!=array({"long long","long long"}) || record["return_type"]!="long long") return witnesses;
  const auto member=record["source"].asString();
  const auto line=record["line"].asUInt();
  std::istringstream in(source.read(member));
  std::string fragment;
  for(unsigned current=1;current<line+15;++current) {
    std::string text;
    if(!std::getline(in,text)) break;
    if(current<line) continue;
    fragment+=text.substr(0,text.find("//"));
    fragment+=' ';
  }
  const std::regex shape(R"(long\s+long\s+[a-zA-Z_]\w*\s*\(\s*long\s+long\s+([a-zA-Z_]\w*)\s*,\s*long\s+long\s+([a-zA-Z_]\w*)\s*\)\s*\{\s*if\(\s*\1\s*<\s*0\s*\)\s*\1\s*=\s*-\1;\s*if\(\s*\2\s*<\s*0\s*\)\s*\2\s*=\s*-\2;\s*while\(\s*true\s*\)\s*\{\s*if\(\s*\2\s*\)\s*\1\s*%=\s*\2;\s*else\s+return\s+\1;\s*if\(\s*\1\s*\)\s*\2\s*%=\s*\1;\s*else\s+return\s+\2;\s*\}\s*\})");
  if(!std::regex_search(fragment,shape)) return witnesses;
  for(const auto &[a,b]:std::vector<std::pair<int,int>>{{21,15},{-28,12},{0,-9},{-11,-13},{0,0}}) {
    const auto x=std::abs(a),y=std::abs(b);
    int expected=0;
    for(int divisor=1;divisor<=std::max(x,y);++divisor)
      if(x%divisor==0 && y%divisor==0) expected=divisor;
    witnesses.append(object({{"input",array({a,b})},{"expected",expected},
       {"competing_behavior",object({{"operation","minimum_absolute_operand"},{"expected",std::min(x,y)}})},
       {"origin",object({{"kind","independent_rule"},{"method","finite enumeration of common divisors after a generic Euclidean recurrence match"},
         {"evidence",array({source.location(member,line)})}})}}));
  }
  return witnesses;
}

J scan_rows(const Source &source,const J &scanned,const J &prior) {
  auto result=array();
  const auto inventory=pinned_json(scanned["inventory"]);
  const auto report=pinned_json(scanned["report"]);
  check(report["mode"]=="scan_only" && report["inventory_sha256"]==scanned["inventory"]["sha256"] &&
        report["checks"].empty() && report["executed_targets"].asInt()==0,
        "Ordinary project scan lacks matching scan-only evidence");
  const auto folder=verify_pin(scanned["inventory"]).parent_path()/"candidates";
  const auto &entry=source.registration;
  for(const auto &record:inventory) {
    const auto member=record["source"].asString(), symbol=record["symbol"].asString();
    const auto definition=source.location(member,record["line"].asUInt());
    const auto id=sha(dump(array({"unllm.program-part/1",entry["archive"]["sha256"],definition,symbol,record["signature"]}),false));
    auto row=object({{"candidate_id",id},{"source_id",entry["source_id"]},{"route","source_module"},
      {"definition",definition},{"symbol",symbol},
      {"abi",object({{"signature",record["signature"]},{"parameters",record["parameters"]},{"result",record["return_type"]}})}});
    if(record["status"]=="extracted") {
      auto closure=array();
      for(const auto &loc:record["slices"]) closure.append(source.location(loc["source"].asString(),loc["line"].asUInt()));
      const auto header=folder/record["id"].asString()/"candidate.hpp";
      for(const auto &loc:closure) {
        const auto name=loc["member"].asString();
        const auto original=folder/record["id"].asString()/"original"/name;
        check(sha(bytes(original))==loc["sha256"].asString(),"Ordinary scan closure differs from signed source");
      }
      row["closure"]=closure;
      row["materialization"]=object({{"kind","ordinary_project_closure"},{"inventory",scanned["inventory"]},
         {"header",object({{"path",header.string()},{"sha256",sha(bytes(header))}})}});
      const auto independent=closed_integer_witnesses(source,record);
      if(!independent.empty()) {
        row["operation_group"]="integer.gcd";
        row["semantics"]=object({{"domain","signed operands -1024 through 1024 excluding unbounded machine inputs"},
          {"result","greatest nonnegative common divisor, including zero when both operands are zero"}});
        row["witnesses"]=independent;
      }
      const auto separator=symbol.rfind("::");
      const auto bare=separator==symbol.npos?symbol:symbol.substr(separator+2);
      const auto &duplicate=prior.isMember(symbol)?prior[symbol]:prior[bare];
      if(!duplicate.isNull() || !independent.empty()) {
        row["disposition"]="baseline_overlap";row["reason"]="Operation is already prepared in the pinned predecessor ledger";
        row["overlap"]=duplicate.isNull()?object({{"group","integer.gcd"},{"basis","bounded subset of prior GMP common-divisor contract"}}):duplicate;
      } else {
        row["disposition"]="witness_unproved";row["reason"]="Signed source closure has no independent semantics for this ABI";
      }
    } else {
      row["disposition"]="closure_unproved";
      row["reason"]=record.get("reason","Definition has no standalone ABI").asString();
    }
    result.append(row);
  }
  return result;
}
}

J evidence(const J &registry,const std::string &pin,const J &partition,const std::string &partition_pin,
           std::string_view phase) {
  check(registry["schema"]=="unllm.program-source-registry/1" &&
        partition["schema"]=="unllm.program-source-partition/1" && partition["registry_sha256"]==pin,
        "Source registry and partition differ");
  check(phase=="development" || phase=="holdout" || phase=="full","Invalid phase");
  const auto projects=registry["sources"];
  check(projects.isArray() && !projects.empty() && projects.size()<=32,"Invalid source count");
  auto sources=array(),candidates=array(),counts=object();
  std::set<std::string> ids,archive_hashes,groups,net_witnesses,media_inventory,media_doc_and_tests;
  const auto primary=pinned_json(registry["ordinary_registry"],8);
  const auto prior=pinned_json(registry["overlap"],16);
  for(const auto &artifact:prior["catalog_manifests"]) verify_pin(artifact);
  for(const auto &artifact:prior["prepared_manifests"]) verify_pin(artifact);
  for(const auto &entry:projects) {
    const auto id=entry["source_id"].asString(),side=partition["sources"][id].asString();
    check(!id.empty() && ids.insert(id).second && archive_hashes.insert(entry["archive"]["sha256"].asString()).second &&
        (side=="development" || side=="holdout"),"Duplicate or unfrozen source "+id);
    const auto &authority=entry["approval"];
    bool approved=false;
    for(const auto &source:primary["sources"]) if(source["id"]==authority["registry_source"] &&
        (source["approval"]=="local-pilot" || source["approval"]=="discovery-only")) approved=true;
    check(approved && authority["scope"].isString() && authority["reference"].isString(),
          "Missing applicable source intake scope for "+id);
    if(phase!="full" && phase!=side) continue;
    auto source=materialize(entry);
    auto summary=source.registration;
    summary["partition"]=side;summary["disposition"]="source_intake_only";
    const auto discovered=entry_points(source);
    auto program_names=std::set<std::string>{};
    for(const auto &[name,lead]:discovered) program_names.insert(name);
    const auto all_tests=literal_comparisons(source,program_names);
    if(entry["scan"].isObject()) {
      for(auto row:scan_rows(source,entry["scan"],prior["symbols"])) {
        bump(counts,row["disposition"].asString());
        if(!row["witnesses"].empty()) {
          groups.insert(row["operation_group"].asString());
          counts["independent_closed_source_controls"]=counts["independent_closed_source_controls"].asUInt64()+row["witnesses"].size();
        }
        candidates.append(std::move(row));
      }
    }
    for(const auto &[name,program]:discovered) {
      const auto def=source.location(program.member,program.line);
      const auto case_id=sha(dump(array({"unllm.program-entry/1",entry["archive"]["sha256"],def,name}),false));
      const auto &raw=all_tests[name];
      const auto witnesses=matched_witnesses(source,program,raw);
      counts["literal_comparisons"]=counts["literal_comparisons"].asUInt64()+raw.size();
      counts["independently_corroborated_cases"]=counts["independently_corroborated_cases"].asUInt64()+witnesses.size();
      std::map<std::string,std::set<std::string>> outcomes;
      for(const auto &test:witnesses)
        outcomes[test["operation_group"].asString()].insert(dump(test["expected"],false));
      for(const auto &[group,values]:outcomes) if(values.size()>=2) {
        groups.insert(group);
        if(!prior["operation_groups"].isMember(group)) net_witnesses.insert(group);
      }
      auto row=object({{"candidate_id",case_id},{"source_id",id},{"route","source_module"},
          {"definition",def},{"symbol",name},{"abi",object({{"kind","source_program_entry"}})},
          {"operation_group",witnesses.empty()?J():witnesses[0]["operation_group"]},
          {"disposition","closure_unproved"},{"reason","Whole program lead needs frozen build, dependency closure and ordinary materialization"},
          {"source_comparisons",raw},{"witnesses",witnesses}});
      const auto group=row["operation_group"].asString();
      if(prior["operation_groups"].isMember(group)) {
        row["disposition"]="baseline_overlap";
        row["reason"]="Operation is already covered by the predecessor contract";
        row["overlap"]=object({{"predecessor",prior["operation_groups"][group]}});
      }
      bump(counts,row["disposition"].asString());
      candidates.append(row);
      bump(counts,"program_entry_leads");
    }
    const auto media=registered_media_modules(source);
    for(const auto &row:media) {
      const auto key=row["inventory_group"].asString();
      media_inventory.insert(key);
      if(row["documentation"].isObject() && row["build_location"].isObject() && !row["upstream_regression_references"].empty())
        media_doc_and_tests.insert(key);
      const auto group=row["operation_group"].asString();
      if(row["witnesses"].size()>=2) {
        groups.insert(group);
        if(!prior["operation_groups"].isMember(group)) net_witnesses.insert(group);
      }
      counts["independent_media_domain_controls"]=counts["independent_media_domain_controls"].asUInt64()+row["witnesses"].size();
      bump(counts,"registered_media_module_leads");
      bump(counts,row["disposition"].asString());
      candidates.append(row);
    }
    summary["tested_sources"]=all_tests.size();
    summary["program_entries"]=discovered.size();
    summary["registered_media_modules"]=media.size();
    sources.append(summary);
  }
  check(ids.size()==partition["sources"].size(),"Frozen split and source universe do not reconcile");
  counts["projects"]=sources.size();
  counts["candidates"]=candidates.size();
  std::set<std::string> ready;
  for(const auto &candidate:candidates)
    if(candidate["disposition"]=="reference_ready") ready.insert(candidate["operation_group"].asString());
  counts["distinct_reference_groups"]=Json::UInt64(ready.size());
  counts["distinct_signatures_with_independent_witnesses"]=Json::UInt64(groups.size());
  counts["unmatched_groups_with_independent_witnesses_but_no_closure"]=Json::UInt64(net_witnesses.size());
  counts["normalized_media_inventory_groups"]=Json::UInt64(media_inventory.size());
  counts["media_inventory_groups_with_docs_and_stored_regression"]=Json::UInt64(media_doc_and_tests.size());
  counts["executed_targets"]=0;
  return object({{"schema","unllm.program-source-evidence/1"},{"registry_sha256",pin},{"partition_sha256",partition_pin},
      {"phase",std::string(phase)},{"sources",sources},{"candidates",candidates},{"counts",counts}});
}
}
