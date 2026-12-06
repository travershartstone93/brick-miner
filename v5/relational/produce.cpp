#include "evidence.hpp"

#include <algorithm>
#include <iostream>
#include <ranges>

namespace relational {
namespace {
constexpr auto prepared="prepared_upstream_scalar_source_fragment";
constexpr auto bind_pending="typed_cases_pending_native_bind_resolution";

struct Phase {
  J plan;
  J rules;

  bool held(const std::string &name) const {
    for (const auto &prefix:rules["transfer_prefixes"])
      if (name.starts_with(prefix.asString())) return true;
    const auto key=rules["salt"].asString()+"\n"+name;
    return std::stoul(sha(key).substr(0,8),nullptr,16)%rules["modulo"].asUInt()==rules["bucket"].asUInt();
  }

  bool include(const std::string &name) const {
    const auto phase=plan["phase"].asString();
    return phase=="full" || ((phase=="held_out")==held(name));
  }
};

struct Match {
  const Signature *signature;
  J inputs;
  J input_types;
};
std::optional<Match> match(const Factory &factory,const Invocation &call) {
  std::vector<const Signature *> possible;
  for (const auto &signature:factory.signatures) {
    if (signature.arguments.size()!=call.arguments.size()) continue;
    bool all=true;
    for (unsigned i=0;i<call.arguments.size();++i)
      if (!accepts(call.arguments[i].type,signature.arguments[i])) all=false;
    if (all) possible.push_back(&signature);
  }
  if (possible.size()!=1 || !transport_supported(possible.front()->result)) return {};
  const auto &signature=*possible.front();
  auto inputs=array(), types=array();
  for (unsigned i=0;i<call.arguments.size();++i) {
    const auto &arg=call.arguments[i];
    const auto &concrete=arg.type.base=="null"?signature.arguments[i]:arg.type;
    if (!transport_supported(concrete) || concrete.base=="null" ||
        (concrete.base=="list" && concrete.arguments[0].base=="null")) return {};
    inputs.append(arg.value);
    types.append(concrete.name());
  }
  return Match{&signature,inputs,types};
}

J literals(const Invocation &call) {
  auto args=array();
  for (const auto &arg:call.arguments)
    args.append(object({{"type",arg.type.name()},{"value",arg.value}}));
  return args;
}

J provenance(const SQLRecord &row,const Invocation &call,const std::string &partition,unsigned input_row,unsigned column) {
  return object({{"at",row.origin.json()},{"header",row.header},{"sql",row.statement},{"called_name",call.name},
      {"partition",partition},{"sql_result_row",input_row},{"sql_result_column",column}});
}

bool ambient(const Factory &factory) {
  const auto &effects=factory.effects["registration_markers"];
  return std::ranges::any_of(effects,[](auto &flag){
    return flag=="volatile" || flag=="query_scoped" || flag=="session_context" || flag=="external_access";
  });
}

std::vector<std::string> aliases(const Factory &factory) {
  std::vector<std::string> names{lower(factory.census["name"].asString())};
  for (const auto &alias:factory.census["metadata"]["aliases"])
    if (alias.isString()) names.push_back(lower(alias.asString()));
  return names;
}

J role_names(const Factory &factory,unsigned arity) {
  const auto parse_roles=[&](const J &parameter) {
    auto accepted=array();
    if (parameter.isString()) {
      for (const auto &item:split(parameter.asString(),','))
        if (!trim(item).empty()) accepted.append(trim(item));
    }
    if (parameter.isArray()) {
      for (const auto &item:parameter) {
        if (item.isObject() && item["name"].isString()) accepted.append(item["name"]);
        else if (item.isString()) accepted.append(item);
      }
    }
    return accepted;
  };
  std::map<std::string,J> choices;
  const auto add=[&](const J &row) {
    auto roles=parse_roles(row["parameters"]);
    if (roles.size()==arity) choices.emplace(dump(roles,false),roles);
  };
  add(factory.census["metadata"]);
  for (const auto &variant:factory.census["metadata"]["variants"]) add(variant);
  return choices.size()==1?choices.begin()->second:array();
}

J meanings(const Factory &factory,unsigned arity) {
  auto listed=array();
  const auto add=[&](const J &entry) {
    if (entry["description"].isString()) listed.append(entry["description"]);
  };
  add(factory.census["metadata"]);
  for (const auto &item:factory.census["metadata"]["variants"]) {
    if (!item["parameters"].isArray() || item["parameters"].size()==arity) add(item);
  }
  return listed;
}

struct Witness {
  J input, expected, origin;
};
struct Group {
  unsigned factory_id;
  J signature, input_types;
  std::string result_type;
  bool bind;
  std::map<std::string,Witness> cases;
  bool conflict=false;
};

using Index=std::map<std::string,std::set<unsigned>>;
struct Collected {
  std::map<std::string,Group> groups;
  std::map<unsigned,J> unresolved, refusals;
  J losses=object(), members=array();
};

std::string group_key(const Factory &factory,const Match &matched) {
  return sha(dump(array({factory.census["declaration"]["class"],factory.census["declaration"]["method"],
      factory.census["implementation"],matched.signature->json(),matched.input_types}),false));
}

void gather_record(Collected &out,const std::vector<Factory> &factories,const Index &names,
                   const SQLRecord &record,const std::string &partition) {
  const auto calls=select(record.statement);
  if (!calls) { count(out.losses,"outside_closed_sql_projection"); return; }
  if (!record.error && (calls->size()!=record.rows.size() ||
      std::ranges::any_of(*calls,[&](const auto &row){return row.calls.size()!=record.format.size();}))) {
    count(out.losses,"literal_inputs_do_not_align_with_signed_outputs");
    return;
  }
  bool recognized=false;
  for (unsigned i=0;i<calls->size();++i) {
    for (unsigned c=0;c<(*calls)[i].calls.size();++c) {
      const auto &call=(*calls)[i].calls[c];
      if (!call || !names.contains(call->name)) continue;
      recognized=true;
      const auto evidence=provenance(record,*call,partition,i,c);
      if (names.at(call->name).size()!=1) { count(out.losses,"ambiguous_registration_name"); continue; }
      const auto index=*names.at(call->name).begin();
      const auto &factory=factories[index];
      if (factory.census["status"]!="native_scalar_part") {
        count(out.losses,"not_scalar_factory");
        continue;
      }
      if (record.error) {
        auto &refusals=out.refusals[index];
        if (refusals.size()<32)
          refusals.append(object({{"upstream_diagnostic",record.failure},{"arguments",literals(*call)},{"evidence",evidence},
              {"status","upstream_error_witness_runtime_refusal_unverified"}}));
        count(out.losses,"joined_upstream_refusal_diagnostic");
        continue;
      }
      const auto matched=match(factory,*call);
      const auto &raw=record.rows[i][c];
      if (ambient(factory)) {
        count(out.losses,"source_registration_signals_ambient_effects");
        continue;
      }
      const auto expected=matched?output_value(matched->signature->result,raw,record.format[c]):std::nullopt;
      if (!expected) {
        const auto why=matched?"signed_result_has_no_exact_typed_projection":"factory_overload_or_return_type_unresolved";
        count(out.losses,why);
        auto &rows=out.unresolved[index];
        if (rows.size()<48) rows.append(object({{"status",why},{"signed_value",raw},
            {"slt_type",std::string(1,record.format[c])},{"arguments",literals(*call)},{"at",evidence}}));
        continue;
      }
      const auto group=group_key(factory,*matched);
      auto [entry,is_new]=out.groups.try_emplace(group,Group{index,matched->signature->json(),matched->input_types,
          matched->signature->result.name(),matched->signature->has_bind,{},false});
      auto &witnesses=entry->second;
      const auto key=dump(matched->inputs,false);
      const auto existing=witnesses.cases.find(key);
      if (existing!=witnesses.cases.end()) {
        if (dump(existing->second.expected,false)!=dump(*expected,false)) {
          witnesses.conflict=true;
          count(out.losses,"conflicting_signed_outputs");
        }
        continue;
      }
      if (witnesses.cases.size()>=256) { count(out.losses,"per_profile_case_bound"); continue; }
      witnesses.cases.emplace(key,Witness{matched->inputs,*expected,object({{"source",evidence},
          {"slt_type",std::string(1,record.format[c])},{"signed_output_spelling",raw}})});
      count(out.losses,"distinct_joined_exact_case_rows");
    }
  }
  if (!recognized) count(out.losses,"no_direct_signed_factory_invocation");
}

Collected collect(const Readout &input,const Phase &phase,const std::vector<Factory> &factories,const Index &names) {
  Collected out;
  for (const auto &[member,text]:input.members) {
    if ((!member.ends_with(".test") && !member.ends_with(".test_slow")) || !phase.include(member)) continue;
    const auto partition=phase.held(member)?"held_out":"development";
    count(out.losses,"suite_members");
    for (const auto &row:sql_records(member,text,out.losses)) gather_record(out,factories,names,row,partition);
    out.members.append(object({{"member",member},{"sha256",sha(text)},{"partition",partition}}));
  }
  return out;
}

J ordered_rows(std::string schema,const J &rows) { return object({{"schema",std::move(schema)},{"rows",rows}}); }

J emit_group(const std::string &key,const Group &group,const Factory &factory,const Path &output) {
  std::set<std::string> outcomes;
  std::set<std::string> source_sites;
  for (const auto &[arguments,entry]:group.cases) {
    outcomes.insert(dump(entry.expected,false));
    source_sites.insert(entry.origin["source"]["at"]["member"].asString()+":"+
        entry.origin["source"]["at"]["line"].asString());
  }
  const auto &decl=factory.census["declaration"];
  const auto id="duckdb."+decl["class"].asString()+"."+decl["method"].asString()+"."+key.substr(0,24);
  const auto arity=group.input_types.size();
  auto result=object({{"identity",object({{"canonical_id",id},{"symbol",decl["class"].asString()+"::"+decl["method"].asString()},
      {"factory_class",decl["class"]},{"factory_method",decl["method"]},{"member",decl["member"]},{"line",decl["line"]},
      {"member_sha256",decl["sha256"]},{"closure_sha256",key},{"metadata",factory.census["source"]},
      {"implementation",factory.census["implementation"]},{"signature",group.signature}})},
      {"case_count",static_cast<unsigned>(group.cases.size())},{"distinct_expected_outputs",static_cast<unsigned>(outcomes.size())},
      {"source_record_count",static_cast<unsigned>(source_sites.size())},{"materialization",J()},{"cases",array()}});
  if (group.conflict || outcomes.size()<2 || source_sites.empty()) {
    result["disposition"]=group.conflict?"conflicting_upstream_result_literals":"no_discriminating_signed_result_pair";
    return result;
  }
  result["disposition"]=group.bind?bind_pending:prepared;
  result["claim"]=object({{"registered_name",factory.census["name"]},{"metadata_descriptions",meanings(factory,arity)},
      {"argument_roles",role_names(factory,arity)},{"input_types",group.input_types},{"result_type",group.result_type},
      {"domain",object({{"profile","literal fixed scalar SQL argument types; exact supported value encoding"},
          {"arity",arity},{"limits",object({{"max_list_elements",64},{"max_string_bytes",4096},{"max_collection_depth",8}})},
          {"effect_and_domain_scope","The witnesses execute a deterministic SQL literal projection in the stated source suite. Wider type coercions, SQL context and unproved invalid-domain behavior remain outside these claims."}})},
      {"effects",factory.effects},{"additional_obligations","Pin the selected native callable and validate overload, binding, null handling, units and differences from SQL query evaluation."}});
  auto const_input=array(), unit_output=array(), ledger=array();
  for (const auto &[serial,entry]:group.cases) {
    const auto row=sha(serial).substr(0,24);
    const_input.append(object({{"id",row},{"arguments",entry.input}}));
    unit_output.append(object({{"id",row},{"values",array({entry.expected})}}));
    ledger.append(object({{"id",row},{"arguments",entry.input},{"expected",entry.expected},{"origin",entry.origin}}));
  }
  auto bad=const_input[0]["arguments"];
  bad.append(J());
  const auto wrong=array({object({{"id","wrong-arity"},{"arguments",bad}})});
  const auto positive=output/(key+".input.json"), expected=output/(key+".expected.json"),
      refusal=output/(key+".refusal.json"), signed_rows=output/(key+".ledger.json");
  publish(positive,ordered_rows("unllm.standard-arguments/1",const_input));
  publish(expected,ordered_rows("unllm.standard-results/1",unit_output));
  publish(refusal,ordered_rows("unllm.standard-arguments/1",wrong));
  publish(signed_rows,ledger);
  result["cases"]=array({object({{"kind","positive"},{"input",pin(positive)},{"expected",pin(expected)},{"join",pin(signed_rows)}}),
      object({{"kind","refusal"},{"input",pin(refusal)},{"reason","arity outside the fixed native service descriptor"},
          {"destination","absent_or_unchanged"},{"origin","transport_control_not_upstream_error"}})});
  return result;
}

J generate(const J &plan,const J &plan_pin,const Path &output) {
  const auto rules=load(pinned(plan["partition"]));
  check(rules["schema"]=="unllm.relational-source-partition/1" && rules["modulo"].asUInt()>0 &&
      rules["bucket"].asUInt()<rules["modulo"].asUInt() &&
      (plan["phase"]=="development" || plan["phase"]=="held_out" || plan["phase"]=="full"),
      "Unsupported source partition");
  const Phase phase{plan,rules};
  const auto input=authenticate(plan);
  std::vector<Factory> factories;
  Index names;
  for (const auto &row:input.declarations) {
    const auto index=static_cast<unsigned>(factories.size());
    auto factory=verify_factory(input.members,row);
    for (const auto &name:aliases(factory)) names[name].insert(index);
    factories.push_back(std::move(factory));
  }
  const auto collected=collect(input,phase,factories,names);
  auto counts=object(), inventory=array(), declarations=array(), factory_stats=object();
  std::map<unsigned,J> grouped;
  for (const auto &[key,group]:collected.groups) {
    auto row=emit_group(key,group,factories[group.factory_id],output);
    count(counts,row["disposition"].asString());
    grouped[group.factory_id].append(row["identity"]["canonical_id"]);
    declarations.append(row);
  }
  for (unsigned i=0;i<factories.size();++i) {
    const auto &factory=factories[i];
    auto row=factory.census;
    count(factory_stats,row["status"].asString());
    row["signatures"]=array();
    for (const auto &overload:factory.signatures) row["signatures"].append(overload.json());
    row["typed_examples"]=factory.typed_examples;
    row["effects"]=factory.effects;
    row["typed_profiles"]=grouped.contains(i)?grouped.at(i):array();
    row["unresolved_query_evidence"]=collected.unresolved.contains(i)?collected.unresolved.at(i):array();
    row["source_refusal_evidence"]=collected.refusals.contains(i)?collected.refusals.at(i):array();
    inventory.append(row);
  }
  const auto ledger=output/"factory-inventory.json", suite=output/"suite-members.json";
  publish(ledger,inventory);
  publish(suite,collected.members);
  return object({{"schema","unllm.native-file-program-source/1"},{"source",input.source},
      {"independent",object({{"kind","authenticated_upstream_sqllogictest_literal_results"},{"tool",pin(fs::canonical("/proc/self/exe"))},
          {"plan",plan_pin},{"suite_members",pin(suite)},{"factory_inventory",pin(ledger)},{"candidate_executions",0}})},
      {"phase",plan["phase"]},{"counts",counts},{"factory_inventory_counts",factory_stats},{"record_dispositions",collected.losses},
      {"declarations",declarations}});
}
}
}

int main(int argc,char **argv) {
  using namespace relational;
  try {
    check(argc==4,"usage: v5-relational-source-evidence PLAN PLAN_SHA256 NEW_OUTPUT_DIRECTORY");
    const auto input=object({{"path",fs::absolute(argv[1]).string()},{"sha256",argv[2]}});
    const auto plan=load(pinned(input));
    check(plan["schema"]=="unllm.relational-source-plan/1","Unsupported relational evidence plan");
    const auto path=fs::absolute(argv[3]);
    check(fs::create_directory(path),"Output directory must be new");
    const auto report=generate(plan,input,path);
    publish(path/"source.json",report);
    std::cout<<dump(report["counts"])<<dump(report["factory_inventory_counts"])<<dump(report["record_dispositions"]);
    return 0;
  } catch (const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
  }
}
