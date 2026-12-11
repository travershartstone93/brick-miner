#include "source_evidence.hpp"

#include <algorithm>
#include <iostream>

namespace numeric_parts::evidence {
namespace {
std::string source_key(const Ref &id) { return id.module+"."+id.name; }

void count(J &counts,const std::string &key) {
  counts[key]=counts.get(key,0).asUInt()+1;
}

J source_pin(const J &capsule,const J &src) {
  const auto members=pinned_json(capsule["manifest"]);
  const auto files=archive_members(pinned(src["binary"]),[](std::string_view name){
    return name.find("/site-packages/")!=name.npos && name.ends_with(".py");
  });
  const auto zipped=archive_members(pinned(capsule["modules"]),[](std::string_view name){
    return name.ends_with(".py");
  });
  J map=object();
  for (const auto &[file,bytes]:files) {
    const auto name=file.substr(file.find("/site-packages/")+15);
    const auto &expected=members[name];
    if (expected["package"]!=src["package"] || !zipped.contains(name)) continue;
    const auto digest=sha(bytes);
    check(digest==expected["sha256"].asString() && bytes==zipped.at(name),
        "Capsule/provider byte mismatch at "+name);
    check(!map.isMember(name) || map[name]==digest,"Conflicting runtime module "+name);
    map[name]=digest;
  }
  check(!map.empty(),"Signed capsule does not contain source modules for the selected provider");
  return map;
}

struct Catalogs {
  J identities=array();
  std::set<std::string> explicit_ids, explicit_symbols, formula_digests, equivalent_probes;

  void scan(const J &node) {
    if (node.isObject()) for (auto it=node.begin();it!=node.end();++it) {
      const auto field=it.name();
      if (it->isString()) {
        const auto s=it->asString();
        if (field=="behavior_id" || field=="operation_id" || field=="capability" || field=="capability_id" ||
            field=="binding_id" || field=="canonical_id") explicit_ids.insert(s);
        if (field=="qualified_symbol" || field=="symbol" || field=="source_symbol" || field=="api" || field=="call")
          explicit_symbols.insert(s);
        if (field=="closure_sha256" || field=="formula_sha256" || field=="normalized_formula_sha256")
          formula_digests.insert(s);
        if (field=="probe_signature_sha256") equivalent_probes.insert(s);
      }
      scan(*it);
    }
    if (node.isArray()) for (const auto &child:node) scan(child);
  }

  explicit Catalogs(const J &pins) {
    check(pins.isArray() && pins.size()>=2,"Require pinned active and staged comparisons");
    for (const auto &read:pins) {
      const auto path=pinned(read);
      const auto catalog=load(path);
      auto inspected=array();
      auto files=std::set<std::string>{};
      for (const auto &name:{"records","ports","evidence"}) {
        for (const auto &interface:catalog["interfaces"]) {
          const auto relative=interface.get(name,"").asString();
          if (!relative.empty() && relative.ends_with(".json")) files.insert(relative);
        }
      }
      for (const auto &file:files) {
        const Path relative=file;
        check(relative.is_relative() && relative.lexically_normal()==relative &&
            !file.starts_with("../") && catalog["files"].isMember(file),"Unpinned catalog projection");
        const auto pinned_file=object({{"path",(path.parent_path()/relative).string()},{"sha256",catalog["files"][file]}});
        scan(pinned_json(pinned_file));
        inspected.append(pinned_file);
      }
      scan(catalog);
      identities.append(object({{"manifest",read},{"inspected",inspected}}));
    }
  }

  std::string overlap(const std::string &id,const std::string &symbol,const std::string &bare,
      const std::string &formula,const std::string &probes) const {
    if (explicit_ids.contains(id) || explicit_ids.contains(symbol) || explicit_symbols.contains(symbol) ||
        formula_digests.contains(formula) || equivalent_probes.contains(probes)) return "exact_existing_identity_or_probe";
    if (explicit_symbols.contains(bare)) return "bare_symbol_overlap_review_required";
    return "no_exact_match_in_pinned_catalogs_semantic_equivalence_unmeasured";
  }
};

struct Phase {
  std::string name,module,salt;
  unsigned modulus,bucket;
  bool held(const Ref &id) const {
    return (!module.empty() && id.module.starts_with(module)) ||
        std::stoul(sha(salt+"\n"+source_key(id)).substr(0,8),nullptr,16)%modulus==bucket;
  }
  bool include(const Ref &id) const {
    return name=="full" || ((name=="held_out")==held(id));
  }
};

J condition_type(const J &value,unsigned depth=0) {
  const auto tag=value_type(value);
  auto description=object({{"type",tag}});
  if (tag=="integer") {
    description["minimum"]=-128;
    description["maximum"]=128;
  }
  if ((tag=="list" || tag=="tuple") && depth<8) {
    auto kinds=object();
    for (const auto &v:value[tag]) {
      const auto subtype=condition_type(v,depth+1);
      kinds[dump(subtype,false)]=subtype;
    }
    auto choices=array();
    for (const auto &part:kinds) choices.append(part);
    description["maximum_length"]=8;
    description["element_types"]=choices;
  }
  return description;
}

J output_type(const J &value,unsigned depth=0) {
  const auto tag=value_type(value);
  auto type=object({{"type",tag}});
  if ((tag=="list" || tag=="tuple") && depth<8) {
    std::map<std::string,J> distinct;
    for (const auto &item:value[tag]) {
      const auto form=output_type(item,depth+1);
      distinct[dump(form,false)]=form;
    }
    auto items=array();
    for (const auto &[key,form]:distinct) items.append(form);
    type["element_types"]=items;
  }
  return type;
}

J payload(const char *schema,const J &rows) { return object({{"schema",schema},{"rows",rows}}); }

J retained(const Sample &sample) {
  return object({{"at",sample.location.json()},{"kind",sample.origin},{"signed_import_join",sample.import_chain},
      {"arguments",sample.arguments},{"expected",sample.expected}});
}

struct Observation {
  J ledger=array();
  J inputs=array(), outputs=array();
  J input_types=object(),results=object(), changed=array();
  unsigned signed_count=0, generated_count=0;
  std::set<std::string> arguments,distinct_results;
  std::set<std::string> source_sites;
  bool conflicting=false;
  std::map<std::string,std::set<unsigned>> crossed_positions;

  void record(const J &args,const J &out,const std::string &origin,const J &site) {
    const auto pattern=dump(args,false);
    if (!arguments.insert(pattern).second) return;
    const auto id=sha(pattern).substr(0,16);
    auto transport=array(),ragged=array();
    for (const auto &arg:args) {
      transport.append(*transport_value(arg));
      ragged.append(condition_type(arg));
    }
    const auto result_signature=output_type(out);
    input_types[dump(ragged,false)]=ragged;
    results[dump(result_signature,false)]=result_signature;
    inputs.append(object({{"id",id},{"arguments",transport}}));
    outputs.append(object({{"id",id},{"values",array({out})}}));
    ledger.append(object({{"id",id},{"origin",origin},{"evidence",site},{"raw_arguments",args},{"expected",out}}));
    distinct_results.insert(dump(out,false));
    if (origin=="independent_formula_variation") ++generated_count;
    else ++signed_count;
  }
};

Observation verify(const J &proof,const std::vector<Sample> &donors) {
  Observation out;
  for (const auto &sample:donors) {
    if (const auto result=expected_value(proof,sample.arguments);result) {
      if (dump(*result,false)!=dump(sample.expected,false)) {
        out.conflicting=true;
      } else {
        out.source_sites.insert(sample.location.member+":"+std::to_string(sample.location.line));
        out.record(sample.arguments,*result,sample.origin,retained(sample));
      }
    }
  }
  if (out.conflicting || !out.signed_count) return out;
  for (const auto &donor:donors) {
    const auto seed=expected_value(proof,donor.arguments);
    if (!seed || dump(*seed,false)!=dump(donor.expected,false)) continue;
    unsigned added=0;
    for (const auto &args:variation_cases(donor.arguments)) {
      const auto result=expected_value(proof,args);
      if (!result || added>=20 || out.generated_count>=36) continue;
      const auto signature=dump(args,false);
      if (!out.arguments.contains(signature)) ++added;
      if (args.size()==donor.arguments.size() && dump(*result,false)!=dump(*seed,false)) {
        std::vector<unsigned> difference;
        for (unsigned i=0;i<args.size();++i)
          if (dump(args[i],false)!=dump(donor.arguments[i],false)) difference.push_back(i);
        if (difference.size()==1) out.crossed_positions[std::to_string(args.size())].insert(difference[0]);
      }
      out.record(args,*result,"independent_formula_variation",object({{"seed",retained(donor)}}));
    }
  }
  return out;
}

J source_description(const Module &m,const Definition &def) {
  const auto terms=children(field(def.declaration,"body"));
  auto description=std::string{};
  if (!terms.empty() && kind(terms[0])=="expression_statement") {
    const auto expr=children(terms[0]);
    if (expr.size()==1 && kind(expr[0])=="string") {
      description=view(m.text,expr[0]);
      const auto end=description.find("\n\n");
      description.resize(std::min<std::size_t>(description.size(),end==description.npos?240:std::min<std::size_t>(end,240)));
      description=trim(description);
    }
  }
  return object({{"at",def.location.json()},{"doc_opening",description}});
}

J unique_values(const J &obj) {
  auto out=array();
  for (const auto &value:obj) out.append(value);
  return out;
}

J decode_atom(const J &encoded,unsigned depth=0) {
  check(depth<=8 && encoded.isObject() && encoded["type"].isString(),"Unsupported atom");
  const auto type=encoded["type"].asString();
  if (type=="integer") {
    check(encoded.size()==2 && encoded["value"].isString(),"Invalid integer atom");
    const auto digits=encoded["value"].asString();
    check(!digits.empty() && digits.size()<=4,"Integer atom out of scope");
    const auto n=std::stoll(digits);
    check(n>=-128 && n<=128 && digits==std::to_string(n),"Integer atom out of scope");
    return J(Json::Int64(n));
  }
  if (type=="bool") {
    check(encoded.size()==2 && encoded["value"].isBool(),"Invalid Boolean atom");
    return encoded["value"];
  }
  if (type=="none") {
    check(encoded.size()==1,"Invalid null atom");
    return J();
  }
  check((type=="List" || type=="Tuple") && encoded.size()==2 && encoded["items"].isArray() &&
        encoded["items"].size()<=8,"Invalid ordered collection atom");
  auto parts=array();
  for (const auto &item:encoded["items"]) parts.append(decode_atom(item,depth+1));
  return object({{type=="List"?"list":"tuple",parts}});
}

J decode_case(const J &row) {
  check(row.isObject() && row.size()==2 && row["id"].isString() && row["arguments"].isArray() &&
      row["arguments"].size()<=9,"Invalid argument row");
  auto args=array();
  for (const auto &arg:row["arguments"]) args.append(decode_atom(arg));
  return args;
}

J preflight(const J &manifest) {
  check(manifest["schema"]=="unllm.native-file-program-source/1" &&
        manifest["independent"]["target_executions"]==0,"Unexpected numerical source evidence");
  std::set<std::string> identities,formulas;
  unsigned positive=0,refusals=0;
  for (const auto &row:manifest["declarations"]) {
    if (row["disposition"]!="prepared_source_fragment_pending_materialization") continue;
    const auto &identity=row["identity"],&cases=row["cases"];
    const auto id=identity["canonical_id"].asString();
    check(identities.insert(id).second && formulas.insert(identity["normalized_formula_sha256"].asString()).second,
          "Repeated prepared identity "+id);
    check(row["materialization"].isNull() && cases.isArray() && cases.size()==2 && cases[0]["kind"]=="positive" &&
        cases[1]["kind"]=="refusal","Unexpected case layout for "+id);
    const auto proof=pinned_json(row["claim"]["closed_formula"]);
    check(identity["closure_sha256"]==sha(dump(proof,false)) &&
        identity["normalized_formula_sha256"]==formula_identity(proof),"Mismatched formula for "+id);
    const auto &test=cases[0];
    const auto sent=pinned_json(test["input"]),received=pinned_json(test["expected"]),ledger=pinned_json(test["join"]);
    const auto &in=sent["rows"],&out=received["rows"];
    check(sent["schema"]=="unllm.standard-arguments/1" && received["schema"]=="unllm.standard-results/1" &&
        in.isArray() && !in.empty() && out.isArray() && ledger.isArray() &&
        in.size()==ledger.size() && in.size()==out.size(),"Unmatched case envelope for "+id);
    std::set<std::string> row_ids;
    for (unsigned i=0;i<in.size();++i) {
      const auto args=decode_case(in[i]);
      const auto result=expected_value(proof,args);
      const auto name=in[i]["id"].asString();
      check(row_ids.insert(name).second && out[i]["id"]==name && ledger[i]["id"]==name &&
          dump(args,false)==dump(ledger[i]["raw_arguments"],false) && result &&
          dump(out[i]["values"],false)==dump(array({*result}),false) &&
          dump(*result,false)==dump(ledger[i]["expected"],false),"Source case mismatch for "+id+" row "+name);
      ++positive;
    }
    const auto refused=pinned_json(cases[1]["input"]);
    check(refused["schema"]=="unllm.standard-arguments/1" && refused["rows"].isArray() && refused["rows"].size()==1 &&
        !expected_value(proof,decode_case(refused["rows"][0])),"Reference accepted the arity refusal for "+id);
    ++refusals;
  }
  check(positive>0 && refusals==manifest["counts"]["prepared_source_fragment_pending_materialization"].asUInt(),
        "Prepared source count does not match the case manifest");
  return object({{"preflight","passed"},{"prepared_source_fragments",refusals},{"positive_rows",positive},
      {"reference_refusal_controls",refusals},{"service_executions",0}});
}

J prepare(const J &design,const J &design_pin,const Path &folder,const Path &tool) {
  const auto census=pinned_json(design["census"]);
  const auto capsule=pinned_json(design["capsule"]);
  check(census["registry_sha256"]==design["registry"]["sha256"],"Census registry pin is different");
  auto source=authenticate(pinned_json(design["registry"]),census,capsule);
  const auto grammar=pinned_json(design["grammar"]);
  authenticate_grammar(grammar);
  const Parser parser(pinned(grammar["grammar"]));
  const auto installed=source_pin(capsule,source);
  const auto archive=pinned(source["archive"]);
  auto modules=archive_members(archive,[](std::string_view name){return name.ends_with(".py");});
  const auto read_count=modules.size();
  const SourceIndex index(std::move(modules),source["archive_root"].asString(),installed,parser);
  const auto samples=extract_samples(index,parser);

  const auto partition=pinned_json(design["partition"]);
  const Phase phase{design["phase"].asString(),partition["untouched_module_prefix"].asString(),partition["blind_salt"].asString(),
      partition["blind_modulus"].asUInt(),partition["blind_bucket"].asUInt()};
  check(partition["schema"]=="unllm.numeric-source-transfer/1" && phase.modulus>0 && phase.bucket<phase.modulus &&
      (phase.name=="development" || phase.name=="held_out" || phase.name=="full"),"Unsupported frozen evaluation partition");
  const Catalogs catalogs(design["comparison_catalogs"]);
  auto declarations=array(), counts=object(), families=object();
  std::set<Ref> considered;
  std::set<std::string> closures;
  auto leads=array();
  for (const auto &project:census["projects"]) {
    if (project["project"]!=source["package"]) continue;
    for (auto lead:project["declarations"]) {
      const Ref id{lead["module"].asString(),lead["name"].asString()};
      check(considered.insert(id).second,"Duplicate provisional census identity");
      lead["intake"]="provisional_census";
      leads.append(lead);
    }
  }
  const auto census_count=considered.size();
  if (design.get("include_source_discoveries",false).asBool()) {
    for (const auto &[id,witnesses]:samples) {
      if (witnesses.empty() || id.name.starts_with("_") || !considered.insert(id).second) continue;
      const auto joined=index.resolve(id);
      if (!joined.definition || !joined.definition->runtime_match ||
          joined.definition->location.member.find("/tests/")!=std::string::npos) continue;
      leads.append(object({{"module",id.module},{"name",id.name},{"file",joined.definition->location.member},
          {"line",joined.definition->location.line},{"intake","signed_typed_source_witness"}}));
    }
  }
  for (const auto &lead:leads) {
      const Ref provisional{lead["module"].asString(),lead["name"].asString()};
      const auto joined=index.resolve(provisional);
      const auto *def=joined.definition;
      const auto id=def?def->id:provisional;
      const auto symbol=source_key(id);
      const auto canonical_id="numeric."+symbol;
      const auto split=phase.held(id)?"held_out":"development";
      const auto family=id.module.substr(0,id.module.find('.',id.module.find('.')+1));
      auto row=object({{"identity",object({{"canonical_id",canonical_id},{"symbol",id.name},{"qualified_symbol",symbol},
          {"provisional_module",provisional.module},{"member",lead["file"]},{"line",lead["line"]}})},
          {"split",split},{"family",family},{"intake",lead["intake"]},{"materialization",J()},{"cases",array()}});
      const auto finalize=[&](const std::string &status) {
        row["disposition"]=status;
        count(counts,status);
        count(families[family],status);
        declarations.append(row);
      };
      if (!phase.include(id)) {
        finalize("reserved_for_other_partition");
        continue;
      }
      if (!def) {
        finalize("signed_callable_definition_unresolved");
        continue;
      }
      const auto &m=index.module(id);
      auto &identity=row["identity"];
      identity["member"]=def->location.member;
      identity["member_sha256"]=def->location.digest;
      identity["line"]=def->location.line;
      identity["signature"]=view(m.text,field(def->declaration,"parameters"));
      identity["definition_sha256"]=sha(view(m.text,def->outer));
      identity["signed_import_chain"]=joined.chain;
      if (!def->runtime_match || !std::ranges::all_of(joined.chain,[](const J &join){return join["runtime_match"].asBool();})) {
        finalize("signed_source_runtime_member_mismatch");
        continue;
      }
      if (!samples.contains(id)) {
        finalize("no_signed_statically_bound_typed_literal_assertion");
        continue;
      }
      row["retained_typed_witnesses"]=static_cast<unsigned>(samples.at(id).size());
      auto supported=derive(index,*def);
      if (supported.proof.isNull()) {
        finalize(supported.refusal);
        continue;
      }
      const auto closure=sha(dump(supported.proof,false));
      identity["closure_sha256"]=closure;
      auto observed=verify(supported.proof,samples.at(id));
      row["checked_measures"]=object({{"signed_literal_rows",observed.signed_count},{"generated_rows",observed.generated_count},
          {"distinct_results",static_cast<unsigned>(observed.distinct_results.size())}});
      if (observed.conflicting) {
        finalize("closed_formula_conflicts_with_upstream_literal");
        continue;
      }
      if (!observed.signed_count) {
        finalize("no_retained_literal_in_proved_domain");
        continue;
      }
      if (observed.generated_count<6 || observed.distinct_results.size()<2 || observed.crossed_positions.empty()) {
        finalize("insufficient_discriminating_variations");
        continue;
      }
      const auto formula=formula_identity(supported.proof);
      identity["normalized_formula_sha256"]=formula;
      auto behavior=object();
      for (const auto &observation:observed.ledger)
        behavior[dump(observation["raw_arguments"],false)]=observation["expected"];
      const auto probe_digest=sha(dump(behavior,false));
      identity["probe_signature_sha256"]=probe_digest;
      const auto overlap=catalogs.overlap(canonical_id,symbol,id.name,formula,probe_digest);
      row["catalog_comparison"]=overlap;
      if (overlap!="no_exact_match_in_pinned_catalogs_semantic_equivalence_unmeasured") {
        finalize("pinned_catalog_overlap_held_for_review");
        continue;
      }
      if (!closures.insert(formula).second) {
        finalize("normalized_formula_alias_excluded");
        continue;
      }
      auto changed=object();
      for (const auto &[arity,positions]:observed.crossed_positions)
        for (const auto position:positions) changed[arity].append(position);
      const auto model=folder/(closure+".formula.json"), ledger=folder/(closure+".ledger.json");
      const auto input=folder/(closure+".input.json"), output=folder/(closure+".expected.json");
      const auto refusal=folder/(closure+".refusal.json");
      auto bad=observed.inputs[0];
      const auto n=supported.proof["functions"][symbol]["parameters"].size();
      while (bad["arguments"].size()<=n) bad["arguments"].append(*transport_value(J(0)));
      publish(model,supported.proof);
      publish(ledger,observed.ledger);
      publish(input,payload("unllm.standard-arguments/1",observed.inputs));
      publish(output,payload("unllm.standard-results/1",observed.outputs));
      publish(refusal,payload("unllm.standard-arguments/1",array({bad})));
      const auto &formal=supported.proof["functions"][symbol]["parameters"];
      auto roles=array();
      for (unsigned i=0;i<formal.size();++i)
        roles.append(object({{"position",i},{"signed_parameter",formal[i]}}));
      row["claim"]=object({{"meaning","Exact result of the signed, resolved bounded mathematical formula"},
          {"meaning_source",source_description(m,*def)},{"closed_formula",pin(model)},{"argument_roles",roles},
          {"closed_value_profile","bounded integer/Boolean/null/list/tuple, no source or callable strings"},
          {"argument_types_observed",unique_values(observed.input_types)},{"result_types_observed",unique_values(observed.results)},
          {"domain",object({{"maximum_arguments",n},{"maximum_absolute_integer_atom",128},{"maximum_container_length",8},
              {"maximum_iteration_steps",8000},{"additional_restrictions","A typed tuple is admitted only when the closed formula succeeds within integer, collection and step bounds"}})},
          {"effects",object({{"body","local value computation with no external I/O or mutation of arguments"},
              {"process_import_and_runtime","requires separate service and isolation verification"}})},
          {"crossed_argument_positions_by_arity",changed}});
      row["cases"]=array({object({{"kind","positive"},{"input",pin(input)},{"expected",pin(output)},{"join",pin(ledger)}}),
          object({{"kind","refusal"},{"input",pin(refusal)},{"reason","arity exceeds exact signed signature"},
              {"destination","absent_or_unchanged"}})});
      finalize("prepared_source_fragment_pending_materialization");
    }
  check(census_count>0,"No provisional numerical declarations found");
  source["capsule"]=design["capsule"];
  source["runtime_member_manifest"]=capsule["manifest"];
  source["runtime_module_archive"]=capsule["modules"];
  source["source_candidate_executions"]=0;
  const auto matched=std::ranges::count_if(index.modules(),[](const auto &item){return item.second.runtime_match;});
  return object({{"schema","unllm.native-file-program-source/1"},{"source",source},
      {"independent",object({{"tool",pin(tool)},{"inputs",design_pin},{"reference","first-party C++ exact arithmetic and ordered value formula; cross-checked with signed, statically joined upstream assertions"},
          {"target_executions",0},{"catalog_comparisons",catalogs.identities}})},
      {"phase",phase.name},{"counts",counts},{"counts_by_source_family",families},
      {"inventory",object({{"provisional_names",static_cast<unsigned>(census_count)},
          {"new_signed_witness_callable_names",static_cast<unsigned>(leads.size()-census_count)},
          {"signed_source_files_considered",static_cast<unsigned>(read_count)},{"parsed_source_modules",static_cast<unsigned>(index.modules().size())},
          {"runtime_modules_matching_signed_source",static_cast<unsigned>(matched)},{"signed_runtime_modules",installed.size()},
          {"source_joined_callable_sample_sets",static_cast<unsigned>(samples.size())}})},
      {"declarations",declarations}});
}
}
}

int main(int argc,char **argv) {
  using namespace numeric_parts::evidence;
  try {
    check(argc==4,"usage: v5-numeric-source-evidence PLAN PLAN_SHA256 NEW_OUTPUT_DIRECTORY\n"
        "       v5-numeric-source-evidence --preflight MANIFEST MANIFEST_SHA256");
    if (std::string_view(argv[1])=="--preflight") {
      const auto manifest=object({{"path",fs::absolute(argv[2]).string()},{"sha256",argv[3]}});
      std::cout<<dump(preflight(pinned_json(manifest)));
      return 0;
    }
    const auto plan=object({{"path",fs::absolute(argv[1]).string()},{"sha256",argv[2]}});
    const auto design=pinned_json(plan);
    check(design["schema"]=="unllm.numeric-source-evidence-plan/1","Unsupported numerical source evidence plan");
    const auto output=fs::absolute(argv[3]);
    check(fs::create_directory(output),"Output directory already exists");
    const auto manifest=prepare(design,plan,output,fs::canonical("/proc/self/exe"));
    publish(output/"source.json",manifest);
    std::cout<<dump(manifest["inventory"])<<dump(manifest["counts"]);
    return 0;
  } catch (const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
  }
}
