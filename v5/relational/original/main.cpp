#include "inputs.hpp"
#include "portable.hpp"
#include "../evidence.hpp"

#include <QElapsedTimer>
#include <algorithm>
#include <iostream>
#include <limits>
#include <memory>

namespace original_sql {
namespace {
using relational::pin;
using relational::pinned;
using relational::publish;

class Original {
  const Study &study_;
  unsigned process_limit_;
  unsigned starts_=0;
  unsigned failed_=0;
  std::int64_t wall_ms_=0;
public:
  explicit Original(const Study &study):study_(study),process_limit_(study.plan["max_worker_processes"].asUInt()) {
    check(process_limit_>=2 && process_limit_<=160,"Original worker process budget");
  }
  J run(const J &request) {
    check(starts_<process_limit_,"Original worker process budget exhausted");
    const Strings args{"/usr/bin/bwrap","--die-with-parent","--unshare-all","--new-session","--clearenv",
        "--setenv","LC_ALL","C","--setenv","TZ","UTC","--setenv","LD_LIBRARY_PATH","/runtime",
        "--ro-bind","/usr","/usr","--symlink","usr/lib","/lib","--symlink","usr/lib","/lib64",
        "--dir","/runtime","--ro-bind",study_.runtime,"/runtime/libduckdb.so",
        "--ro-bind",study_.worker,"/probe","/usr/bin/prlimit","--as=1031798784","--cpu=15",
        "--fsize=0","--core=0","--","/probe"};
    auto envelope=request;
    envelope["schema"]="unllm.duckdb-original-worker/1";
    RunOptions opts;
    opts.input=dump(envelope,false);
    opts.wall_ms=20000;
    opts.max_output_bytes=12*1024*1024;
    opts.own_process_group=true;
    ++starts_;
    QElapsedTimer clock;
    clock.start();
    const auto result=execute(args,opts);
    wall_ms_+=clock.elapsed();
    if (result.status || result.timed_out || result.output_exhausted || result.out.empty()) {
      ++failed_;
      throw std::runtime_error("isolated original process "+std::to_string(result.status)+": "+result.err.substr(0,600));
    }
    return parse(result.out);
  }
  J measure() const {
    return object({{"process_starts",starts_},{"process_failures",failed_},{"total_worker_wall_ms",J(Json::Int64(wall_ms_))},
      {"process_budget",process_limit_},{"wall_ms_per_process",20000},{"cpu_seconds_per_process",15},
      {"address_space_bytes_per_process",J(Json::UInt64(1031798784))},
      {"isolation","Bwrap unshare-all and read-only mounts; in-memory DuckDB; no network, external access, extensions or spills."}});
  }
};

struct Job {
  Profile spec;
  J rows;
  std::set<std::string> excluded_skips;
  J typed,natural;
  std::string failure;
};

J type_list(const Profile &profile) {
  auto out=array();
  for (const auto &type:profile.types) out.append(type.sql());
  return out;
}

J request(const Job &job,bool typed) {
  auto rows=array();
  for (const auto &row:job.rows)
    rows.append(object({{"id",row["id"]},{"arguments",row["arguments"]}}));
  return object({{"id",job.spec.id+(typed?"-typed":"-natural")},{"name",job.spec.name},{"kind",job.spec.kind},
      {"types",type_list(job.spec)},{"typed",typed},{"rows",rows}});
}

void observe(Original &oracle,std::vector<Job> &jobs,unsigned start,unsigned stop) {
  auto requests=array();
  for (unsigned i=start;i<stop;++i) {
    requests.append(request(jobs[i],true));
    requests.append(request(jobs[i],false));
  }
  try {
    const auto out=oracle.run(object({{"requests",requests}}));
    check(out.isArray() && out.size()==requests.size(),"Original response lost requested profiles");
    for (unsigned i=start;i<stop;++i) {
      const auto slot=2*(i-start);
      const auto &typed=out[slot],&natural=out[slot+1];
      auto &job=jobs[i];
      check(typed["id"]==requests[slot]["id"] && natural["id"]==requests[slot+1]["id"] &&
          typed["rows"].size()==job.rows.size() && natural["rows"].size()==job.rows.size(),
          "Original response crossed profile identities or rows");
      job.typed=typed["rows"];
      job.natural=natural["rows"];
    }
  } catch (const std::exception &error) {
    if (stop-start>1) {
      const auto next=start+(stop-start)/2;
      observe(oracle,jobs,start,next);
      observe(oracle,jobs,next,stop);
    } else {
      jobs[start].failure=error.what();
    }
  }
}

std::optional<std::string> exact_integer(const J &value) {
  if (value.type()==Json::intValue || value.type()==Json::uintValue) return value.asString();
  if (value.isObject() && value.size()==1 && value.isMember("integer") && value["integer"].isString())
    return value["integer"].asString();
  return {};
}
bool same_value(const J &a,const J &b) {
  if (const auto lhs=exact_integer(a);lhs) {
    if (const auto rhs=exact_integer(b);rhs) return *lhs==*rhs;
  }
  if (a.isNumeric() && b.isNumeric()) return a.asDouble()==b.asDouble();
  if (a.type()!=b.type() || a.size()!=b.size()) return false;
  if (a.isObject()) {
    for (const auto &key:a.getMemberNames())
      if (!b.isMember(key) || !same_value(a[key],b[key])) return false;
    return true;
  }
  if (a.isArray()) {
    for (unsigned i=0;i<a.size();++i) if (!same_value(a[i],b[i])) return false;
    return true;
  }
  return a==b;
}

bool same_result(const J &a,const J &b) {
  return a["status"]=="value" && b["status"]=="value" &&
      uppercase(a["result_type"].asString())==uppercase(b["result_type"].asString()) &&
      same_value(a["value"],b["value"]);
}

bool native_wire(const J &v,unsigned depth=0) {
  if (depth>4) return false;
  if (v.isObject() && v.isMember("series"))
    return depth==0 && std::ranges::all_of(v["series"],[](const auto &item){return native_wire(item,1);});
  return natural_type(v,depth).has_value();
}

J args_envelope(const J &rows) { return object({{"schema","unllm.standard-arguments/1"},{"rows",rows}}); }
J results_envelope(const J &rows) { return object({{"schema","unllm.standard-results/1"},{"rows",rows}}); }

J held_row(const Part &part,const std::string &reason,const J &detail=J()) {
  return object({{"id",part.material["id"]},{"factory",part.key},{"name",part.material["name"]},
      {"kind",part.material["kind"]},{"disposition",reason},{"detail",detail}});
}

J identity(const Profile &p) {
  const auto &d=p.part["declaration"];
  return object({{"canonical_id","duckdb.original."+p.id},{"profile_id",p.id},{"native_part_id",p.part["id"]},
      {"symbol",p.part["elf_symbol"]},{"factory",p.factory},{"factory_class",d["class"]},{"factory_method",d["method"]},
      {"member",d["member"]},{"member_sha256",d["sha256"]},{"line",d["line"]},{"closure_sha256",p.part["implementation"]["sha256"]},
      {"implementation",p.part["implementation"]},{"metadata",p.source["source"]}});
}

J evaluate_job(const Study &study,const Job &job,const Path &output,const PortableSql &portable) {
  const auto &p=job.spec;
  auto verdict=object({{"identity",identity(p)},{"kind",p.kind},{"factory_shape",p.selection},
      {"native_materialization_links",object({{"service",p.part["service"]},{"runtime",p.part["runtime"]},
          {"driver",p.part["driver"]},{"scope","Passive linkage pins. The reference never mounts or calls these services."}})},
      {"materialization",J()},{"claim",object({{"registered_name",p.part["name"]},{"original_call_name",p.name},{"alias_of",p.catalog["alias_of"]},
          {"declared_type_signature",type_list(p)},{"published_result_type",p.catalog["return_type"]},
          {"argument_roles",p.roles},{"source_meaning",p.descriptions},{"signed_factory_effects",p.source["effects"]},
          {"type_selection","Native-wire expectations use only values matching an explicit typed original observation."},
          {"domain",object({{"arity",static_cast<unsigned>(p.types.size())},{"kind",p.kind},{"maximum_scalar_absolute_numeric",128},
              {"maximum_series_length",16},{"maximum_nested_collection_length",8},{"maximum_text_bytes",128},
              {"expanding_domain","Source-indicated sequence and expansion controls use smaller numeric and temporal bounds."},
              {"units","Use the stated units from signed descriptions and argument values. Unitless or unstated results remain unassessed."}})},
          {"cross_engine_scope","Source- and type-specific DuckDB contract. PostgreSQL equivalence needs separately pinned typed evidence."}})},
      {"cases",array()},{"excluded_case_collisions_withheld",static_cast<unsigned>(job.excluded_skips.size())},
      {"excluded_collision_input_fingerprints",string_array(Strings(job.excluded_skips.begin(),job.excluded_skips.end()))}});
  if (!job.failure.empty()) {
    verdict["status"]="isolated_original_process_failed";
    verdict["failure"]=job.failure;
    return verdict;
  }
  auto ledger=array(),in=array(),expected=array(), refusals=array(),typed_only_in=array(),typed_only_expected=array();
  auto counts=object(), result_types=array(),laws=array();
  std::set<std::string> nonnull, nonnull_types, numeric_laws, positive_input;
  unsigned fresh_nonnull=0, signed_agreed=0, exact_laws=0, portable_agreed=0, disagreements=0;
  for (unsigned i=0;i<job.rows.size();++i) {
    const auto &candidate=job.rows[i],&args=candidate["arguments"],&origin=candidate["origin"];
    const auto &typed=job.typed[i],&natural=job.natural[i];
    const auto id=candidate["id"];
    check(typed["id"]==id && natural["id"]==id,"Original oracle changed row identity");
    auto evidence=object({{"id",id},{"arguments",args},{"origin",origin},{"typed_original",typed},{"natural_original",natural}});
    const bool healthy=natural["status"]=="value" && typed["status"]=="value";
    if (origin["kind"]=="public_signed_sqllogictest") {
      const auto expected_type=read_type(origin["result_type"].asString());
      const auto observed_type=read_type(typed["result_type"].asString());
      if (expected_type && observed_type && *expected_type==*observed_type && typed["status"]=="value") {
        const bool equal=same_value(typed["value"],origin["expected"]);
        evidence["signed_assertion"]=equal?"agrees":"disagrees";
        if (equal) ++signed_agreed;
        else ++disagreements;
      } else evidence["signed_assertion"]="outcome_or_result_type_does_not_match_signed_profile";
    }
    std::string law;
    if (healthy) {
      if (const auto alternative=independent_value(p,args,law)) {
        const bool agrees=same_value(*alternative,typed["value"]);
        evidence["independent_reference"]=object({{"rule",law},{"value",*alternative},{"agrees",agrees}});
        numeric_laws.insert(law);
        if (agrees) ++exact_laws;
        else ++disagreements;
        if (const auto sql=portable.evaluate(law,args)) {
          const auto sql_agrees=same_value(*sql,typed["value"]) && same_value(*sql,*alternative);
          evidence["separate_portable_sql_reference"]=object({{"value",*sql},{"agrees",sql_agrees}});
          if (sql_agrees) ++portable_agreed;
          else ++disagreements;
        }
      }
    }
    if (same_result(typed,natural) && std::ranges::all_of(args,[](const auto &item){return native_wire(item);})) {
      in.append(object({{"id",id},{"arguments",args}}));
      expected.append(object({{"id",id},{"values",array({natural["value"]})}}));
      positive_input.insert(id.asString());
      if (!natural["value"].isNull()) {
        nonnull.insert(dump(natural["value"],false));
        nonnull_types.insert(natural["result_type"].asString());
        if (origin["kind"]!="public_signed_sqllogictest" && origin["kind"]!="signed_official_input_only") ++fresh_nonnull;
      }
      evidence["status"]="typed_and_natural_original_agree";
    } else if (typed["status"]=="value") {
      evidence["status"]="typed_original_only";
      typed_only_in.append(object({{"id",id},{"arguments",args}}));
      typed_only_expected.append(object({{"id",id},{"values",array({typed["value"]})}}));
    } else {
      const auto refused=[](const J &item){return item["status"]=="engine_refusal" || item["status"]=="bind_refusal";};
      if (refused(typed) && refused(natural) && std::ranges::all_of(args,[](const auto &item){return native_wire(item);})) {
        refusals.append(object({{"id",id},{"arguments",args},{"reason","both_original_sql_routes_refused_value"},
            {"scope","candidate refusal and destination preservation remain to be verified"}}));
        evidence["status"]="original_refusal_witness";
      } else evidence["status"]="unmatched_original_refusal_or_transport_hold";
    }
    increment(counts,evidence["status"].asString());
    ledger.append(evidence);
  }
  for (const auto &type:nonnull_types) result_types.append(type);
  for (const auto &law:numeric_laws) laws.append(law);
  verdict["measurements"]=object({{"profiles_positive_rows",in.size()},{"distinct_nonnull_values",static_cast<unsigned>(nonnull.size())},
      {"fresh_nonnull_rows",fresh_nonnull},{"signed_assertions_agreed",signed_agreed},
      {"independent_rules_agreed",exact_laws},{"separate_portable_sql_agreed",portable_agreed},
      {"evidence_conflicts",disagreements},{"row_dispositions",counts},
      {"original_refusal_rows",refusals.size()}});
  verdict["claim"]["observed_result_types"]=result_types;
  verdict["claim"]["independent_semantic_rules"]=laws;
  if (numeric_laws.contains("absolute_value_by_sign_within_small_typed_domain"))
    verdict["claim"]["portable_sql_expression"]="CASE WHEN x < 0 THEN -x ELSE x END, under the declared bounded numeric type";
  if (numeric_laws.contains("ordered_numeric_minimum") || numeric_laws.contains("ordered_numeric_maximum"))
    verdict["claim"]["portable_sql_expression"]="SQL MIN(x) or MAX(x) over a nonempty same-type numeric series, as identified by the signed rule";
  const auto folder=output/p.id;
  fs::create_directory(folder);
  publish(folder/"observations.json",ledger);
  verdict["observations"]=pin(folder/"observations.json");
  if (!typed_only_in.empty()) {
    publish(folder/"typed-only-input.json",args_envelope(typed_only_in));
    publish(folder/"typed-only-expected.json",results_envelope(typed_only_expected));
    verdict["typed_only"]=object({{"input",pin(folder/"typed-only-input.json")},{"expected",pin(folder/"typed-only-expected.json")},
        {"scope","Fixed SQL casts. This evidence is held outside native-wire cases."}});
  }
  if (disagreements) { verdict["status"]="signed_or_independent_reference_conflict"; return verdict; }
  if (study.overlap.isMember(p.factory)) {
    verdict["status"]="existing_catalog_identity_needs_overlap_review";
    verdict["overlap"]=study.overlap[p.factory];
    return verdict;
  }
  if (in.size()<6 || nonnull.size()<2 || fresh_nonnull<3 || nonnull_types.size()!=1) {
    verdict["status"]="shallow_or_inconsistent_native_wire_evidence";
    return verdict;
  }
  verdict["status"]="prepared_original_sql_reference_needs_native_qualification";
  publish(folder/"input.json",args_envelope(in));
  publish(folder/"expected.json",results_envelope(expected));
  verdict["cases"].append(object({{"kind","positive"},{"input",pin(folder/"input.json")},{"expected",pin(folder/"expected.json")},
      {"join",verdict["observations"]}}));
  auto extra=in[0]["arguments"];
  // The private file ABI can reject one malformed row without relying on SQL overload resolution.
  const auto broken=array({object({{"id","malformed_arguments"},{"arguments",extra}})});
  auto malformed=args_envelope(broken);
  malformed["rows"][0]["arguments"]=object();
  publish(folder/"invalid-envelope.json",malformed);
  verdict["cases"].append(object({{"kind","refusal"},{"input",pin(folder/"invalid-envelope.json")},
      {"reason","arguments has the wrong JSON shape"},{"destination","absent_or_unchanged"},
      {"scope","transport obligation, no extracted service called"} }));
  for (unsigned i=0;i<std::min<unsigned>(4,refusals.size());++i) {
    const auto &row=refusals[i];
    if (positive_input.contains(row["id"].asString())) continue;
    const auto file=folder/("original-refusal-"+std::to_string(i)+".json");
    publish(file,args_envelope(array({object({{"id",row["id"]},{"arguments",row["arguments"]}})})));
    verdict["cases"].append(object({{"kind","refusal"},{"input",pin(file)},{"reason",row["reason"]},
        {"destination","absent_or_unchanged"},{"scope",row["scope"]}}));
  }
  return verdict;
}

std::map<std::string,std::vector<J>> catalog_by_name(const J &catalog) {
  check(catalog.isArray() && !catalog.empty(),"Fixed original catalog returned no rows");
  std::map<std::string,std::vector<J>> table;
  for (const auto &row:catalog) table[row["name"].asString()].push_back(row);
  return table;
}

J produce(Study &study,const J &plan_pin,const Path &output,const std::string &seed) {
  const auto cap=study.plan["max_profiles_per_part"].asUInt(),rows=study.plan["max_grid_rows"].asUInt();
  check(cap>=1 && cap<=4 && rows>=16 && rows<=max_rows,"Grid bounds exceed original-reference policy");
  Original oracle(study);
  PortableSql portable;
  const auto names=fixed_names(study);
  const auto catalog=oracle.run(object({{"names",names}}));
  const auto metadata=catalog_by_name(catalog);
  publish(output/"catalog.json",catalog);
  auto jobs=std::vector<Job>{};
  auto part_holds=array(),shape_holds=object(),part_counts=object();
  for (const auto &part:study.parts) {
    const auto catalog_rows=metadata_for(part,metadata);
    if (catalog_rows.empty()) {
      part_holds.append(held_row(part,"no_internal_original_catalog_row"));
      continue;
    }
    auto profiles=select_profiles(study,part,catalog_rows);
    if (profiles.empty()) {
      part_holds.append(held_row(part,"catalog_type_shape_outside_supported_domain"));
      continue;
    }
    unsigned attempted=0;
    auto excluded=array();
    for (auto &profile:profiles) {
      const auto reasons=hold_reasons(profile);
      if (!reasons.empty()) {
        for (const auto &reason:reasons) increment(shape_holds,reason);
        excluded.append(object({{"shape",type_list(profile)},{"reasons",string_array(reasons)}}));
        continue;
      }
      if (attempted>=cap) { increment(shape_holds,"later_typed_shape_under_profile_budget"); continue; }
      std::set<std::string> skipped;
      auto candidates=grid(profile,seed,rows,study.seeds[part.key],study.reserved[part.key],skipped);
      if (candidates.size()<6) {
        increment(shape_holds,"insufficient_bounded_input_variation");
        excluded.append(object({{"shape",type_list(profile)},{"reasons",array({"insufficient_bounded_input_variation"})}}));
        continue;
      }
      jobs.push_back({std::move(profile),std::move(candidates),std::move(skipped),{},{},{}});
      ++attempted;
    }
    if (!attempted) part_holds.append(held_row(part,"no_eligible_bounded_profile",excluded));
    else increment(part_counts,part.material["kind"].asString());
  }
  for (unsigned i=0;i<jobs.size();i+=10) observe(oracle,jobs,i,std::min<unsigned>(jobs.size(),i+10));
  auto declarations=array(),statuses=object(),profile_kind_counts=object();
  std::set<std::string> prepared_parts;
  unsigned positives=0,signed_assertions=0,independent_cases=0,portable_cases=0,collision_holds=0;
  for (const auto &job:jobs) {
    auto row=evaluate_job(study,job,output,portable);
    const auto status=row["status"].asString();
    increment(statuses,status);
    increment(profile_kind_counts[job.spec.selection],status);
    collision_holds+=job.excluded_skips.size();
    if (status=="prepared_original_sql_reference_needs_native_qualification") {
      prepared_parts.insert(job.spec.part["id"].asString());
      positives+=row["measurements"]["profiles_positive_rows"].asUInt();
      signed_assertions+=row["measurements"]["signed_assertions_agreed"].asUInt();
      independent_cases+=row["measurements"]["independent_rules_agreed"].asUInt();
      portable_cases+=row["measurements"]["separate_portable_sql_agreed"].asUInt();
    }
    declarations.append(row);
  }
  check(!declarations.empty(),"Original reference produced no typed profile observations");
  return object({{"schema","unllm.native-file-program-source/1"},{"source",study.archive},{"registry",study.registry},
      {"independent",object({{"primary","original_full_signed_duckdb_application_same_program_differential_reference"},
          {"engine",pin(study.runtime)},{"worker",pin(study.worker)},{"producer",pin(fs::canonical("/proc/self/exe"))},
          {"source_case_class","signed upstream assertions are published tests, independent of the grid generator"},
          {"alternative_class","small standalone typed C++ rules where the signed description supports an exact invariant"},
          {"portable_sql_reference",portable.version()},{"catalog",pin(output/"catalog.json")},{"plan",plan_pin},{"seed",seed}})},
      {"candidate_scope",object({{"linked_native_parts",static_cast<unsigned>(study.parts.size())},{"parts_with_profiles",part_counts},
          {"typed_shape_holds",shape_holds},{"parts_without_profiles",part_holds},{"profile_status",statuses},
          {"type_selection_outcomes",profile_kind_counts},{"prepared_unique_factory_parts",static_cast<unsigned>(prepared_parts.size())},
          {"ready_positive_rows",positives},{"ready_signed_assertion_agreements",signed_assertions},
          {"ready_independent_rule_agreements",independent_cases},{"ready_separate_portable_sql_agreements",portable_cases}})},
      {"overlap",object({{"active_catalog_match_holds",study.overlap},{"reserved_case_collisions_withheld",collision_holds},
          {"upstream_aliases","Profiles group by signed part ID. Alias names and different type instances do not claim additional distinct operations."},
          {"semantic_novelty","unmeasured, pending catalog and PostgreSQL contract review"}})},
      {"exclusions",study.exclusions},{"process_measures",oracle.measure()},
      {"candidate_executions",0},{"qualification_credit",0},{"declarations",declarations}});
}

J audit(const J &pack) {
  check(pack["schema"]=="unllm.native-file-program-source/1" &&
      pack["independent"]["primary"]=="original_full_signed_duckdb_application_same_program_differential_reference" &&
      pack["candidate_executions"]==0 && pack["qualification_credit"]==0,"Unexpected reference identity or qualification claim");
  const auto &independent=pack["independent"];
  for (const auto *part:{"engine","worker","producer","catalog","plan"}) (void)pinned(independent[part]);
  (void)pinned(independent["portable_sql_reference"]["runtime"]);
  (void)pinned(pack["exclusions"]["commitments"]);
  std::set<std::string> profiles,parts;
  unsigned rows=0,refusals=0,checked_profiles=0;
  for (const auto &p:pack["declarations"]) {
    const auto id=p["identity"]["profile_id"].asString();
    check(profiles.insert(id).second && p["materialization"].isNull(),"Repeated profile or unexpected executable materialization "+id);
    auto excluded=std::set<std::string>{};
    for (const auto &key:p["excluded_collision_input_fingerprints"]) excluded.insert(key.asString());
    if (p.isMember("typed_only")) {
      (void)pinned(p["typed_only"]["input"]);
      (void)pinned(p["typed_only"]["expected"]);
    }
    if (p["status"]!="prepared_original_sql_reference_needs_native_qualification") continue;
    const auto &cases=p["cases"],&positive=cases[0];
    const auto input=load(pinned(positive["input"])),output=load(pinned(positive["expected"]));
    const auto ledger=load(pinned(positive["join"]));
    check(input["schema"]=="unllm.standard-arguments/1" && output["schema"]=="unllm.standard-results/1" &&
        input["rows"].isArray() && output["rows"].isArray() && input["rows"].size()==output["rows"].size() &&
        input["rows"].size()==p["measurements"]["profiles_positive_rows"].asUInt() &&
        positive["kind"]=="positive","Refused positive envelope for "+id);
    std::map<std::string,J> observed;
    for (const auto &item:ledger)
      check(observed.emplace(item["id"].asString(),item).second,"Duplicate reference row for "+id);
    std::set<std::string> used;
    for (unsigned i=0;i<input["rows"].size();++i) {
      const auto &in=input["rows"][i],&out=output["rows"][i];
      const auto key=in["id"].asString();
      check(used.insert(key).second && observed.contains(key) && out["id"]==key &&
          !excluded.contains(argument_key(in["arguments"])),"Reused, unknown or excluded input for "+id+" row "+key);
      const auto &record=observed.at(key);
      check(record["status"]=="typed_and_natural_original_agree" &&
          dump(record["arguments"],false)==dump(in["arguments"],false) &&
          dump(out["values"],false)==dump(array({record["natural_original"]["value"]}),false) &&
          same_result(record["natural_original"],record["typed_original"]),
          "Reference value does not match the frozen original observations for "+id+" row "+key);
      ++rows;
    }
    for (unsigned i=1;i<cases.size();++i) {
      const auto &control=cases[i];
      const auto refused=load(pinned(control["input"]));
      check(control["kind"]=="refusal" && control["destination"]=="absent_or_unchanged" &&
          refused["schema"]=="unllm.standard-arguments/1" && refused["rows"].size()==1,
          "Malformed refusal obligation for "+id);
      ++refusals;
    }
    ++checked_profiles;
    parts.insert(p["identity"]["native_part_id"].asString());
  }
  check(checked_profiles>0 && rows==pack["candidate_scope"]["ready_positive_rows"].asUInt() &&
        parts.size()==pack["candidate_scope"]["prepared_unique_factory_parts"].asUInt(),
        "Original reference totals differ from sealed profiles");
  return object({{"profile_preflight","passed"},{"profiles",checked_profiles},{"native_factory_parts",static_cast<unsigned>(parts.size())},
      {"positive_rows",rows},{"refusal_obligations",refusals},{"original_calls_in_preflight",0},{"candidate_calls",0}});
}

J read_fresh_input(const Path &path) {
  Json::CharReaderBuilder settings;
  Json::CharReaderBuilder::strictMode(&settings.settings_);
  settings["stackLimit"]=24;
  const auto text=bytes(path);
  J result;
  std::string error;
  std::unique_ptr<Json::CharReader> parser(settings.newCharReader());
  check(parser->parse(text.data(),text.data()+text.size(),&result,&error),"Invalid neutral input envelope");
  return result;
}

bool fresh(const J &manifest,const J &manifest_pin,const std::string &id,const J &input_pin,const Path &output) {
  J choice;
  for (const auto &row:manifest["declarations"])
    if (row["identity"]["profile_id"]==id && row["status"]=="prepared_original_sql_reference_needs_native_qualification")
      choice=row;
  check(choice.isObject() && choice["materialization"].isNull(),"Profile has no prepared fixed original case contract");
  const auto &plan_pin=manifest["independent"]["plan"];
  const auto plan=load(pinned(plan_pin));
  check(plan["schema"]=="unllm.duckdb-original-reference-plan/1","Unknown frozen original reference plan");
  auto study=load_study(plan,output);
  const auto factory=choice["identity"]["native_part_id"].asString();
  const auto part=std::ranges::find_if(study.parts,[&](const auto &entry){return entry.material["id"]==factory;});
  check(part!=study.parts.end(),"Prepared profile is no longer in the pinned part list");
  Original original(study);
  auto names=array();
  const auto name=part->material["name"].asString();
  if (callable_name(name)) names.append(name);
  for (const auto &alias:part->material["metadata"]["aliases"])
    if (alias.isString() && callable_name(alias.asString())) names.append(alias);
  const auto catalog=catalog_by_name(original.run(object({{"names",names}})));
  auto profiles=select_profiles(study,*part,metadata_for(*part,catalog));
  const auto selected=std::ranges::find_if(profiles,[&](const auto &entry){return entry.id==id;});
  check(selected!=profiles.end() && hold_reasons(*selected).empty(),"Prepared original signature no longer passes source scope");
  const auto input=read_fresh_input(pinned(input_pin,256*1024));
  const auto &rows=input["rows"];
  check(input.isObject() && input.size()==2 && input["schema"]=="unllm.standard-arguments/1" &&
      rows.isArray() && !rows.empty() && rows.size()<=max_rows,"Invalid fresh argument envelope");
  std::set<std::string> used;
  for (const auto &row:rows) {
    check(row.isObject() && row.size()==2 && row["id"].isString() && row["id"].asString().size()<=96 &&
        used.insert(row["id"].asString()).second && cheap_domain(*selected,row["arguments"]) &&
        std::ranges::all_of(row["arguments"],[](const auto &arg){return native_wire(arg);}) &&
        !study.reserved[part->key].contains(argument_key(row["arguments"])),
        "Fresh input exceeds the fixed profile, repeats an ID, or overlaps a reserved witness");
  }
  std::vector<Job> job;
  job.push_back({*selected,rows,{},{},{},{}});
  observe(original,job,0,1);
  auto cases=array(), observations=array();
  auto ok=job[0].failure.empty();
  if (ok) for (unsigned i=0;i<rows.size();++i) {
    const auto &a=job[0].typed[i],&b=job[0].natural[i];
    const auto &types=choice["claim"]["observed_result_types"];
    const auto matched=same_result(a,b) && std::ranges::any_of(types,[&](const auto &type){return type==b["result_type"];});
    ok=ok && matched;
    cases.append(object({{"id",rows[i]["id"]},{"values",array({b["value"]})}}));
    observations.append(object({{"id",rows[i]["id"]},{"typed_original",a},{"natural_original",b},{"same_frozen_result_shape",matched}}));
  }
  publish(output/"fresh-observations.json",observations);
  auto receipt=object({{"schema","unllm.duckdb-original-fresh/1"},{"status",ok?"accepted":"refused"},
      {"manifest",manifest_pin},{"profile",choice["identity"]},{"input",input_pin},
      {"observations",pin(output/"fresh-observations.json")},{"measurements",original.measure()},{"candidate_executions",0}});
  if (!job[0].failure.empty()) receipt["failure"]=job[0].failure;
  if (ok) {
    publish(output/"fresh-expected.json",results_envelope(cases));
    receipt["expected"]=pin(output/"fresh-expected.json");
  }
  publish(output/"fresh-receipt.json",receipt);
  std::cout<<dump(receipt);
  return ok;
}

bool valid_seed(const std::string &seed) {
  return !seed.empty() && seed.size()<=128 && std::ranges::none_of(seed,[](char c){return c<' ' || c>'~';});
}
}
}

int main(int argc,char **argv) {
  using namespace original_sql;
  try {
    const auto local_pin=[](const char *path,const char *sha){
      return object({{"path",fs::absolute(path).string()},{"sha256",sha}});
    };
    const std::string mode=argc>1?argv[1]:"";
    if (mode=="--preflight" && argc==4) {
      std::cout<<dump(audit(load(pinned(local_pin(argv[2],argv[3])))));
      return 0;
    }
    if (mode=="--fresh" && argc==8) {
      const auto signed_manifest=local_pin(argv[2],argv[3]);
      const auto manifest=load(pinned(signed_manifest));
      check(manifest["schema"]=="unllm.native-file-program-source/1" &&
          manifest["independent"]["primary"]=="original_full_signed_duckdb_application_same_program_differential_reference",
          "Unrecognized frozen original manifest");
      const auto output=fs::absolute(argv[7]);
      check_corpus(output);
      check(fs::create_directory(output),"Fresh output directory must be new");
      return fresh(manifest,signed_manifest,argv[4],local_pin(argv[5],argv[6]),output)?0:1;
    }
    check(argc==4 || argc==5,"usage: v5-relational-original PLAN PLAN_SHA256 NEW_OUTPUT_DIRECTORY SEED\n"
        "       v5-relational-original --preflight MANIFEST MANIFEST_SHA256\n"
        "       v5-relational-original --fresh MANIFEST MANIFEST_SHA256 PROFILE_ID INPUT INPUT_SHA256 NEW_OUTPUT_DIRECTORY");
    const auto plan_pin=object({{"path",fs::absolute(argv[1]).string()},{"sha256",argv[2]}});
    const auto plan=load(pinned(plan_pin));
    check(plan["schema"]=="unllm.duckdb-original-reference-plan/1","Unsupported original-reference input plan");
    const auto seed=argc==5 ? std::string(argv[4]) : plan["sampling_seed"].asString();
    check(valid_seed(seed),"Expected a nonempty bounded ASCII seed");
    const auto output=fs::absolute(argv[3]);
    check_corpus(output);
    check(fs::create_directory(output),"Reference output directory must be new");
    auto study=load_study(plan,output);
    const auto report=produce(study,plan_pin,output,seed);
    publish(output/"reference.json",report);
    auto scope=report["candidate_scope"];
    scope.removeMember("parts_without_profiles");
    std::cout<<dump(scope)<<dump(report["process_measures"])<<dump(report["exclusions"]);
    return 0;
  } catch (const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
  }
}
