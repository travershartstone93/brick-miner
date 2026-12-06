#include "formula.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <regex>
#include <sstream>

namespace miner::program {
namespace {
std::string upper(std::string value) {
  for(auto &c:value) c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return value;
}
unsigned line_at(const std::string &body,std::size_t pos) {
  return static_cast<unsigned>(std::count(body.begin(),body.begin()+pos,'\n'))+1;
}

unsigned definition_line(const std::string &body,const std::string &callback) {
  const auto declarator=std::regex("\\n"+callback+"[ \\t]*\\(");
  for(std::sregex_iterator it(body.begin(),body.end(),declarator),end;it!=end;++it) {
    auto at=static_cast<std::size_t>(it->position()+it->length());
    unsigned depth=1;
    for(;at<body.size() && depth;++at) {
      if(body[at]=='(') ++depth;
      else if(body[at]==')') --depth;
    }
    at=body.find_first_not_of(" \n\t\r",at);
    if(at!=body.npos && body[at]=='{') return line_at(body,it->position()+1);
  }
  return 0;
}

std::string active_code(const std::string &body) {
  auto text=body;
  std::istringstream lines(body);
  std::vector<bool> disabled;
  std::size_t offset=0;
  for(std::string line;std::getline(lines,line);) {
    const auto i=line.find_first_not_of(" \t");
    const auto trimmed=i==line.npos?std::string():line.substr(i);
    if(trimmed.starts_with("#if")) disabled.push_back(trimmed=="#if 0");
    else if(trimmed.starts_with("#endif") && !disabled.empty()) disabled.pop_back();
    if(std::any_of(disabled.begin(),disabled.end(),[](bool v){return v;}))
      std::fill_n(text.begin()+offset,line.size(),' ');
    offset+=line.size()+1;
  }
  return text;
}

J inventory(const Source &source,const std::map<std::string,FormulaStandard> &standard,
            const J &split,std::string_view phase,const J &standard_pin) {
  const std::regex descriptors(R"re(\{\s*"([a-zA-Z0-9_.]+)"\s*,\s*(?:"([a-zA-Z|]*)"|(NULL))\s*,\s*(\w+)\s*,\s*(\w+)\s*,\s*(\w+)\s*,\s*([^{}]{0,600})\})re");
  const std::regex table(R"(GnmFuncDescriptor\s+(?:const\s+)?(\w+)\s*\[\s*\]\s*=\s*\{)");
  const std::regex registered(R"re(<function\s+name="([a-zA-Z0-9_.]+)"\s*/>)re");
  auto candidates=array();
  std::set<std::string> seen;
  for(const auto &[member,archived]:source.files) {
    if(!member.starts_with("plugins/") || !member.ends_with("/functions.c")) continue;
    const auto folder=Path(member).parent_path();
    const auto plugin=folder.filename().string();
    const auto policy=split[plugin].asString();
    check(policy=="development" || policy=="holdout","Plugin missing from frozen partition: "+plugin);
    if(phase!="full" && policy!=phase) continue;
    const auto body=active_code(archived);
    const auto registration=(folder/"plugin.xml.in").string();
    if(!source.files.contains(registration)) continue;
    const auto &xml=source.read(registration);
    std::map<std::string,unsigned> loader;
    for(std::sregex_iterator i(xml.begin(),xml.end(),registered),end;i!=end;++i)
      loader[(*i)[1].str()]=line_at(xml,i->position());
    std::map<std::size_t,std::pair<std::size_t,std::string>> descriptors_by_offset;
    for(std::sregex_iterator i(body.begin(),body.end(),table),end;i!=end;++i) {
      const auto start=static_cast<std::size_t>(i->position()+i->length());
      const auto stop=body.find("\n};",start);
      if(stop!=body.npos) descriptors_by_offset.emplace(start,std::pair{stop,(*i)[1].str()});
    }
    // Names and callback fields are enumerated from the signed descriptor,
    // then checked against the program's own plugin service registration.
    for(std::sregex_iterator i(body.begin(),body.end(),descriptors),end;i!=end;++i) {
      const auto &match=*i;
      const auto site=static_cast<std::size_t>(match.position());
      auto owner=descriptors_by_offset.upper_bound(site);
      if(owner==descriptors_by_offset.begin() || (--owner)->second.first<site) continue;
      const auto &descriptor_symbol=owner->second.second;
      const auto name=match[1].str(),abi=match[2].str(),help=match[4].str(),
          by_value=match[5].str(),by_node=match[6].str(),flags=match[7].str();
      if(!loader.contains(name)) continue;
      const auto callback=by_value=="NULL"?by_node:by_value;
      const auto loc=source.location(member,line_at(body,match.position()));
      const auto cid=sha(dump(array({"unllm.openformula-candidate/1",source.registration["archive"]["sha256"],
          loc,plugin,name,callback}),false));
      check(seen.insert(cid).second,"Duplicate boxed callback identity");
      const auto function=callback=="NULL"?0:definition_line(body,callback);
      auto row=object({{"candidate_id",cid},{"plugin",plugin},{"partition",policy},{"registered_name",name},
         {"entry",loc},{"registration",source.location(registration,loader[name])},
         {"descriptor_symbol",descriptor_symbol},{"callback",callback},{"help_symbol",help},{"argument_abi",abi},
         {"callback_mode",by_value=="NULL"?"expression_nodes":"boxed_values"},{"source_flags",flags},
         {"abi_header",source.location("src/func.h")},
         {"definition",function?source.location(member,function):J()}});
      const auto help_pattern=std::regex(help+R"re(\s*\[\s*\]\s*=\s*\{\s*\{\s*GNM_FUNC_HELP_NAME\s*,\s*(?:[NF]_\()?"((?:[^"\\]|\\.){1,512})")re");
      std::smatch synopsis;
      if(help!="NULL" && std::regex_search(body,synopsis,help_pattern))
        row["source_semantics"]=object({{"summary",synopsis[1].str()},
            {"evidence",source.location(member,line_at(body,synopsis.position()))}});
      auto op=upper(name);
      if(op.starts_with("ODF.") && !standard.contains(op)) op=op.substr(4);
      const auto found=standard.find(op);
      if(found!=standard.end()) {
        const auto &r=found->second;
        row["standard"]=object({{"operation",op},{"section",r.section},{"line",r.line},
            {"sha256",standard_pin["sha256"]},{"summary",r.summary},{"syntax",r.syntax},{"result",r.result}});
      }
      if(!function) row["disposition"]="callback_definition_unproved";
      else if(found==standard.end()) row["disposition"]="no_exact_standard_name";
      else if(flags.find("GNM_FUNC_VOLATILE")!=flags.npos) row["disposition"]="volatile_function";
      else if(found->second.result.starts_with("Array") || found->second.result.starts_with("Matrix") ||
              found->second.result.starts_with("Reference"))
        row["disposition"]="array_return_outside_scalar_reference";
      else row["disposition"]="pending_reference";
      candidates.append(row);
    }
  }
  return candidates;
}

std::string short_name(std::string spelling) {
  for(const auto *prefix:{"native_std_algorithm_","native_std_","native_","math.","gsl.gsl_","gsl_","mpfr_","gmp_"}) {
    const auto length=std::string_view(prefix).size();
    if(spelling.starts_with(prefix)) {spelling=spelling.substr(length);break;}
  }
  return upper(spelling);
}

std::set<std::string> predecessor(const J &comparison) {
  std::set<std::string> result;
  for(const auto &p:comparison["catalog_manifests"]) {
    const auto manifest=pinned_json(p);
    const auto catalog=Path(p["path"].asString()).parent_path()/"contracts.json";
    const auto contracts=pinned_json(object({{"path",catalog.string()},{"sha256",manifest["files"]["contracts.json"]}}));
    for(const auto &c:contracts) {
      result.insert(short_name(c["capability_id"].asString()));
      const auto scoped=c["interface"]["callable"].asString();
      const auto sep=scoped.rfind("::");
      result.insert(short_name(sep==scoped.npos?scoped:scoped.substr(sep+2)));
    }
  }
  for(const auto &p:comparison["prepared_manifests"]) {
    const auto input=pinned_json(p);
    for(const auto *field:{"operations","gsl_proposed","cblas_conditional"}) {
      for(const auto &key:input[field].getMemberNames()) result.insert(short_name(key));
    }
    if(input["allowed_groups"].isArray())
      for(const auto &key:input["allowed_groups"]) if(key.isString()) result.insert(short_name(key.asString()));
  }
  if(result.contains("MINIMUM")) result.insert("MIN");
  if(result.contains("MAXIMUM")) result.insert("MAX");
  if(result.contains("CEIL")) result.insert("CEILING");
  // The native natural logarithm covers the shared finite LN domain.
  if(result.contains("LOG")) result.insert("LN");
  if(result.contains("ATANH")) result.insert("FISHER");
  if(result.contains("TANH")) result.insert("FISHERINV");
  if(result.contains("LGAMMA") || result.contains("LOG_ABS_GAMMA")) result.insert("GAMMALN");
  for(char kind:{'I','J','K','Y'})
    if(result.contains(std::string("CYLINDRICAL_BESSEL_")+kind)) result.insert(std::string("BESSEL")+kind);
  return result;
}

J runtime_outline(const Source &source,const Path &scratch,J &candidates) {
  const auto &entry=source.registration;
  const auto binary=verify_pin(entry["provenance"]["binary"],32);
  RunOptions options;
  options.cwd=scratch;options.max_output_bytes=16*1024*1024;options.wall_ms=18000;
  const auto list=run({"/usr/bin/bsdtar","-tf",binary},options);
  std::set<std::string> installed;
  std::istringstream lines(list);
  for(std::string name;std::getline(lines,name);) installed.insert(name);
  const auto inspect=[&](const std::string &member,const std::string &name) {
    if(!installed.contains(member)) return J();
    const auto data=run({"/usr/bin/bsdtar","-xOf",binary,member},options);
    const auto scratch_elf=scratch/(name+".elf");
    save(scratch_elf,data);
    const auto symbols=run({"/usr/bin/readelf","--dyn-syms","--wide",scratch_elf},options);
    const auto messages=run({"/usr/bin/readelf","--dynamic","--wide",scratch_elf},options);
    auto defined=std::set<std::string>{};
    std::istringstream table(symbols);
    for(std::string line;std::getline(table,line);) {
      std::istringstream fields(line);
      std::string index,value,size,type,binding,visibility,section,symbol;
      if(fields>>index>>value>>size>>type>>binding>>visibility>>section>>symbol &&
          type=="OBJECT" && binding=="GLOBAL" && visibility=="DEFAULT" && section!="UND") defined.insert(symbol);
    }
    auto dependencies=array();
    std::istringstream dynamic(messages);
    for(std::string line;std::getline(dynamic,line);) {
      const auto l=line.find('['),r=line.find(']',l);
      if(line.find("(NEEDED)")!=line.npos && l!=line.npos && r!=line.npos) dependencies.append(line.substr(l+1,r-l-1));
    }
    fs::remove(scratch_elf);
    return object({{"member",member},{"sha256",sha(data)},{"needed",dependencies},
       {"global_objects",string_array(Strings(defined.begin(),defined.end()))}});
  };
  auto found=object();
  const auto prefix="usr/lib/gnumeric/"+entry["revision"].asString()+"/plugins/";
  for(auto &candidate:candidates) {
    const auto plugin=candidate["plugin"].asString();
    if(!found.isMember(plugin)) found[plugin]=inspect(prefix+plugin+"/plugin.so",plugin);
    const auto descriptors=strings(found[plugin]["global_objects"]);
    const auto descriptor=candidate["descriptor_symbol"].asString();
    candidate["signed_descriptor_exported"]=std::find(descriptors.begin(),descriptors.end(),descriptor)!=descriptors.end();
    if(candidate["signed_descriptor_exported"].asBool()) candidate["runtime_module"]=found[plugin]["member"];
    else if(candidate["disposition"]=="pending_reference") candidate["disposition"]="signed_module_export_unproved";
  }
  const auto host="usr/lib/libspreadsheet-"+entry["revision"].asString()+".so";
  return object({{"modules",found},{"spreadsheet_host",inspect(host,"spreadsheet-host")},
      {"scope","static ELF evidence only; ordinary plugin load and transitive runtime closure pending"}});
}

unsigned cells(const J &a) {
  if(!a.isArray()) return 1;
  unsigned n=0;
  for(const auto &v:a) n+=cells(v);
  return n;
}
J observe(const Path &oracle,const Path &standard,const Path &scratch,const J &requests,
          std::vector<J> &receipts) {
  unsigned batch_n=0,cell_count=0;
  auto batch=array();
  std::map<std::string,J> results;
  const auto flush=[&] {
    if(batch.empty()) return;
    const auto id=std::to_string(++batch_n);
    const auto file=scratch/("requests-"+id+".json"),receipt=scratch/("observations-"+id+".json");
    write(file,batch);
    RunOptions options;
    options.cwd=scratch;
    options.environment={{"TMPDIR",scratch.string()},{"LC_ALL","C.UTF-8"}};
    options.wall_ms=68000;options.max_output_bytes=8*1024*1024;options.own_process_group=true;
    const auto outcome=run({oracle,standard,file},options);
    save(receipt,outcome);
    const auto items=parse(outcome);
    check(items.isArray() && items.size()==batch.size(),"Incomplete independent oracle batch");
    for(Json::ArrayIndex i=0;i<items.size();++i) {
      const auto &row=items[i],&expected=batch[i];
      check(row["id"]==expected["id"] && row["operation"]==expected["operation"] && row.isMember("observed") &&
            results.emplace(row["id"].asString(),row["observed"]).second,"Wrong independent oracle observation identity");
    }
    receipts.push_back(object({{"requests",sha(bytes(file))},{"observations",sha(outcome)},{"cases",batch.size()}}));
    batch=array();cell_count=0;
  };
  for(const auto &request:requests) {
    const auto n=cells(request["arguments"]);
    if(batch.size()==512 || cell_count+n>8000) flush();
    batch.append(request);cell_count+=n;
  }
  flush();
  auto indexed=object();
  for(const auto &[id,value]:results) indexed[id]=value;
  return indexed;
}

bool safely_distinct(const J &a,const J &b) {
  if(a.isNumeric() && b.isNumeric())
    return std::abs(a.asDouble()-b.asDouble())>1e-10*std::max({1.0,std::abs(a.asDouble()),std::abs(b.asDouble())});
  return a.type()==b.type() && (a.isString() || a.isBool()) && a!=b;
}
}

J formula_manifest(const J &packet,const std::string &pin,const J &partition,std::string_view phase,const Path &scratch) {
  check(packet["schema"]=="unllm.program-openformula-input/1" &&
       partition["schema"]=="unllm.program-openformula-partition/1" && partition["packet_sha256"]==pin &&
       (phase=="development" || phase=="holdout" || phase=="full"),"Unfrozen boxed formula input");
  const auto authority=pinned_json(packet["opportunity"],1);
  check(authority["source"]["sha256"]==packet["source"]["archive"]["sha256"] &&
    authority["binary"]["sha256"]==packet["source"]["provenance"]["binary"]["sha256"] &&
    authority["independent_standard"]==packet["standard"],"Formula input crosses the approved source scope");
  const auto oracle=verify_pin(packet["oracle"]["tool"],2),standard=verify_pin(packet["standard"],4);
  const auto runtime=verify_pin(packet["oracle"]["runtime"],1);
  RunOptions check_options;
  check_options.wall_ms=10000;check_options.max_output_bytes=1024*1024;
  run({"/usr/bin/sha256sum","--strict","--quiet","--check",runtime},check_options);
  const auto known=predecessor(pinned_json(packet["overlap"],2));
  const auto spec=openformula(standard);
  const auto source=materialize(packet["source"]);
  if(packet["packaging_patch"].isObject()) {
    const auto patch=verify_pin(packet["packaging_patch"],1);
    const auto recipe=verify_pin(source.registration["provenance"]["recipe"],1);
    const auto text=bytes(recipe);
    check(text.find(packet["packaging_patch"]["sha256"].asString())!=text.npos &&
          text.find("revert-warnings.patch")!=text.npos && bytes(patch).starts_with("--- configure.ac.orig"),
          "Packager patch differs from the authenticated source recipe");
  }
  auto candidates=inventory(source,spec,partition["plugins"],phase,packet["standard"]),requests=array();
  const auto binaries=runtime_outline(source,scratch,candidates);
  const std::set<std::string> ambient{"DDE","WEBSERVICE","INDIRECT","HYPERLINK","RAND","RANDBETWEEN",
       "NOW","TODAY","INFO","CELL","RTD"};
  std::set<std::string> case_ids;
  for(auto &row:candidates) {
    if(row["disposition"]!="pending_reference") continue;
    const auto name=row["standard"]["operation"].asString();
    if(ambient.contains(name)) {row["disposition"]="ambient_operation";continue;}
    const auto args=formula_arguments(spec.at(name),row["argument_abi"].asString());
    if(args.empty()) {row["disposition"]="no_bounded_normative_parameter_projection";continue;}
    for(const auto &input:args) {
      const auto id=sha(dump(array({"unllm.openformula-reference-case/1",name,input}),false));
      if(case_ids.insert(id).second) requests.append(object({{"id",id},{"operation",name},{"arguments",input}}));
      row["cases"].append(object({{"id",id},{"arguments",input}}));
    }
  }
  check(requests.size()<=18000,"Frozen formula case budget exceeded");
  std::vector<J> batches;
  const auto observations=observe(oracle,standard,scratch,requests,batches);
  std::map<std::string,std::string> ready,shared_callbacks;
  auto counts=object(),statuses=object();
  unsigned positives=0,normative=0,boxed=0,expr=0,exported=0,boxed_ready=0,documented_ready=0;
  for(auto &row:candidates) {
    if(row["signed_descriptor_exported"].asBool()) ++exported;
    const auto name=row["standard"]["operation"].asString();
    if(!name.empty()) {
      ++normative;
      if(row["callback_mode"]=="boxed_values") ++boxed;
      else ++expr;
    }
    if(row["disposition"]=="pending_reference") {
      for(auto &test:row["cases"]) {
        test["expected"]=observations[test["id"].asString()];
        if(!test["expected"].isObject()) ++positives;
      }
      const J *a=nullptr,*b=nullptr;
      for(const auto &left:row["cases"]) for(const auto &right:row["cases"])
        if(!a && safely_distinct(left["expected"],right["expected"])) {a=&left;b=&right;}
      if(a && b) {
        const auto callable=row["plugin"].asString()+"/"+row["callback"].asString();
        row["distinguishing_cases"]=array({(*a)["id"],(*b)["id"]});
        row["reference_status"]="distinct_same_type_results";
        if(known.contains(name)) row["disposition"]="exact_prepared_or_catalog_name_overlap";
        else if(const auto found=ready.find(name);found!=ready.end()) {
          row["disposition"]="duplicate_standard_identity";
          row["equivalent_operation_candidate"]=found->second;
        } else if(const auto found=shared_callbacks.find(callable);found!=shared_callbacks.end()) {
          row["disposition"]="shared_native_callback";
          row["equivalent_operation_candidate"]=found->second;
        } else {
          const auto id=row["candidate_id"].asString();
          ready[name]=id;
          shared_callbacks[callable]=id;
          if(row["callback_mode"]=="boxed_values") ++boxed_ready;
          if(row["source_semantics"].isObject()) ++documented_ready;
          row["disposition"]="independent_reference_prepared_runtime_and_semantic_review_pending";
        }
      } else row["disposition"]="no_distinct_nonerror_result_pair";
    }
    const auto status=row["disposition"].asString();
    statuses[status]=statuses[status].asUInt64()+1;
  }
  auto receipt=array();
  for(const auto &batch:batches) receipt.append(batch);
  counts=object({{"sites_scanned",candidates.size()},{"normative_joins",normative},{"boxed_value_joins",boxed},
    {"signed_descriptor_exports_joined",exported},
    {"expression_node_joins",expr},{"independent_requests",requests.size()},{"nonerror_candidate_observations",positives},
    {"independent_distinct_reference_groups_after_exact_overlap_screen",Json::UInt64(ready.size())},
    {"boxed_value_reference_groups_after_exact_overlap_screen",boxed_ready},
    {"groups_with_signed_provider_synopsis_and_distinct_reference",documented_ready},
    {"target_executions",0},{"ordinary_eligible",0}});
  return object({{"schema","unllm.program-openformula-discovery/1"},{"phase",std::string(phase)},{"input_sha256",pin},
     {"source_archive_sha256",packet["source"]["archive"]["sha256"]},{"source",source.registration},
     {"packaging_patch",packet["packaging_patch"]},
     {"runtime_outline",binaries},
     {"standard",packet["standard"]},{"oracle",packet["oracle"]},{"declarations",candidates},
     {"counts",counts},{"dispositions",statuses},{"reference_batches",receipt}});
}

J boxed_selection(const J &manifest,const std::string &pin) {
  check(manifest["schema"]=="unllm.program-openformula-discovery/1" && manifest["phase"]=="full" &&
        manifest["counts"]["ordinary_eligible"].isIntegral() && manifest["counts"]["target_executions"].isIntegral() &&
        manifest["counts"]["ordinary_eligible"].asUInt()==0 && manifest["counts"]["target_executions"].asUInt()==0,
        "Boxed source selection requires full reference-only evidence");
  const std::set<std::string> context_dependent{"ROW","COLUMN","SHEET","SHEETS","FORMULA","ISFORMULA",
    "CELL","INFO","SHEETNAME","AREAS"};
  auto selected=object(),held=object();
  for(const auto &row:manifest["declarations"]) {
    const auto id=row["candidate_id"].asString();
    const auto op=row["standard"]["operation"].asString();
    std::string reason;
    if(row["disposition"]!="independent_reference_prepared_runtime_and_semantic_review_pending")
      reason=row["disposition"].asString();
    else if(row["callback_mode"]!="boxed_values") reason="expression_node_adapter_required";
    else if(!row["source_semantics"].isObject()) reason="signed_provider_synopsis_unproved";
    else if(context_dependent.contains(op)) reason="application_context_outside_boxed_input";
    if(!reason.empty()) {
      held[id]=object({{"operation",op},{"reason",reason}});
      continue;
    }
    check(row["definition"].isObject() && row["signed_descriptor_exported"].asBool() &&
          row["distinguishing_cases"].size()==2 && !selected.isMember(op),"Ambiguous or incomplete boxed reference: "+op);
    const auto expected=[&](const J &case_id)->J {
      for(const auto &test:row["cases"]) if(test["id"]==case_id) return test["expected"];
      return {};
    };
    check(safely_distinct(expected(row["distinguishing_cases"][0]),expected(row["distinguishing_cases"][1])),
          "Boxed proposal lacks its distinguishing observations: "+op);
    selected[op]=row;
  }
  return object({{"schema","unllm.program-openformula-worker-proposal/1"},{"reference_manifest_sha256",pin},
    {"source_archive_sha256",manifest["source_archive_sha256"]},{"runtime_outline",manifest["runtime_outline"]},
    {"oracle",manifest["oracle"]},{"standard",manifest["standard"]},{"scope","reference-backed prospective groups pending approved worker runtime and semantic reconciliation"},
    {"proposed",selected},{"withheld",held},{"counts",object({{"proposed_boxed_groups",selected.size()},
       {"withheld_rows",held.size()},{"ordinary_eligible",0},{"target_executions",0}})}});
}
}
