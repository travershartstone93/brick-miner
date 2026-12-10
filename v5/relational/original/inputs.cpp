#include "inputs.hpp"
#include "../evidence.hpp"

#include <algorithm>
#include <regex>

namespace original_sql {
namespace {
using relational::pinned;
J asset(const J &ref,std::uint64_t max=48*1024*1024) { return load(pinned(ref,max)); }

std::string factory_key(const J &ref) {
  return ref["class"].asString()+"::"+ref["method"].asString();
}
std::string factory_key(const J &ref,const char *prefix) {
  return ref[std::string(prefix)+"_class"].asString()+"::"+ref[std::string(prefix)+"_method"].asString();
}

Path pristine_runtime(const J &source,const J &runtime,const Path &out) {
  const auto binary=pinned(source["binary"]["artifact"],64*1024*1024);
  const auto sig=pinned(source["signature"],64*1024),ring=pinned(source["keyring"],8*1024*1024);
  RunOptions options;
  options.wall_ms=12000;
  options.max_output_bytes=32768;
  const auto signer=source["signer"].asString();
  check(std::regex_match(signer,std::regex("[0-9A-F]{40}")),"Invalid distribution signing key identity");
  const auto verified=run({"/usr/bin/gpgv","--homedir",ring.parent_path(),"--keyring",ring,
      "--status-fd","1",sig,binary},options);
  check(verified.find("[GNUPG:] VALIDSIG "+signer+" ")!=verified.npos,"Signed DuckDB package signer differs");
  const auto info=run({"/usr/bin/bsdtar","-xOf",binary,".PKGINFO"},options);
  check(info.find("\npkgname = "+source["release"]["package"].asString()+"\n")!=info.npos &&
      info.find("\npkgver = "+source["release"]["version"].asString()+"\n")!=info.npos,"Signed package name or version differs");
  options.max_output_bytes=0;
  const auto path=out/"original-libduckdb.so";
  options.output=path;
  run({"/usr/bin/bsdtar","-xOf",binary,"usr/lib/libduckdb.so"},options);
  check(relational::pin(path)["sha256"]==runtime["sha256"],"Original library and pinned runtime are different");
  return path;
}

J parse_roles(const J &entry) {
  const auto &parameters=entry["parameters"];
  auto roles=array();
  if (parameters.isString()) {
    for (const auto &one:relational::split(parameters.asString(),',')) roles.append(relational::trim(one));
  }
  if (parameters.isArray())
    for (const auto &one:parameters) roles.append(one.isObject()?one["name"]:one);
  return roles;
}

J role_claim(const Part &part,const J &catalog,unsigned arity) {
  std::map<std::string,J> choices;
  const auto add=[&](const J &entry){
    auto roles=parse_roles(entry);
    if (roles.size()==arity) choices.emplace(dump(roles,false),std::move(roles));
  };
  add(part.material["metadata"]);
  for (const auto &variant:part.material["metadata"]["variants"]) add(variant);
  if (choices.size()==1) return choices.begin()->second;
  const auto &reported=catalog["parameters"];
  if (reported.isObject() && reported["list"].size()==arity) return reported["list"];
  return array();
}

J descriptions(const Part &part,const J &catalog,unsigned arity) {
  auto out=array();
  const auto add=[&](const J &entry){
    if (entry["description"].isString()) out.append(entry["description"]);
  };
  add(part.material["metadata"]);
  for (const auto &variant:part.material["metadata"]["variants"])
    if (parse_roles(variant).size()==arity) add(variant);
  add(catalog);
  return out;
}

bool contains_type(const Type &t,std::string_view kind) {
  return t.base==kind || std::ranges::any_of(t.child,[&](const auto &child){return contains_type(child,kind);});
}

bool source_type_match(const Type &declared,const Type &concrete) {
  if (declared.base=="TEMPLATE") return true;
  if (declared.base!=concrete.base || declared.child.size()!=concrete.child.size()) return false;
  if (declared.base=="ARRAY" && declared.size && declared.size!=concrete.size) return false;
  if (declared.base=="DECIMAL" && declared!=concrete) return false;
  return declared.child.empty() || source_type_match(declared.child[0],concrete.child[0]);
}

std::string origin_shape(const Part &part,const J &meta,const std::vector<Type> &types) {
  if (part.material["kind"]=="native_aggregate_part") return "aggregate_over_aligned_series";
  for (const auto &signature:part.source["signatures"]) {
    const auto &inputs=signature["arguments"];
    if (inputs.size()!=types.size() || signature["requires_bind_callback"].asBool()) continue;
    bool match=true;
    for (unsigned i=0;i<types.size();++i) {
      const auto known=read_type(inputs[i].asString());
      if (!known || !source_type_match(*known,types[i])) match=false;
    }
    if (match && std::ranges::none_of(meta["parameter_types"]["list"],[](auto &one){
      return one.asString().find("ANY")!=std::string::npos;
    })) return "literal_constructor_signature";
  }
  return "original_catalog_signature_needs_factory_bind_review";
}

std::set<std::string> catalog_tokens(const J &manifest_pin) {
  const auto path=pinned(manifest_pin);
  const auto manifest=load(path);
  std::set<std::string> names;
  const auto scan=[&](auto &&self,const J &node)->void {
    if (node.isArray()) {
      for (const auto &child:node) self(self,child);
    } else if (node.isObject()) {
      for (auto it=node.begin();it!=node.end();++it) {
        const auto label=it.name();
        if (it->isString() && (label=="api" || label=="qualified_symbol" || label=="source_symbol" ||
            label=="canonical_id" || label=="operation_id" || label=="binding_id")) names.insert(it->asString());
        else self(self,*it);
      }
    }
  };
  scan(scan,manifest);
  for (const auto &name:{"qualified-bindings.json","semantic-ports.json"})
    if (manifest["files"][name].isString())
      scan(scan,asset(object({{"path",(path.parent_path()/name).string()},{"sha256",manifest["files"][name]}})));
  return names;
}
}

void increment(J &counts,const std::string &key) { counts[key]=counts.get(key,0).asUInt()+1; }

Study load_study(const J &plan,const Path &out) {
  Study study;
  study.plan=plan;
  const bool direct=plan.isMember("materialization");
  J parts_record, parts_pin, source_pin;
  if (direct) {
    check(!plan.isMember("native_parts") && !plan.isMember("prior_evidence"),"Conflicting original study inputs");
    parts_pin=plan["materialization"];
    source_pin=plan["source_reference"];
  } else {
    parts_record=asset(plan["native_parts"]);
    parts_pin=parts_record["parts"];
    source_pin=asset(plan["prior_evidence"])["manifest"];
  }
  const auto material=asset(parts_pin);
  study.prior=asset(source_pin);
  const auto &independent=study.prior["independent"];
  const auto inventory=asset(independent["factory_inventory"]);
  const auto suite=asset(independent["suite_members"]);
  const auto exclusions=asset(plan["exclusions"]);

  check(exclusions["schema"]=="unllm.held-regression-member-commitments/1" &&
        exclusions["identity"]=="sha256(archive-relative UTF-8 path)" &&
        (direct || parts_record["excluded_members"]==plan["exclusions"]["path"]),"Evaluator exclusion input differs");
  const auto excluded_values=strings(exclusions["excluded"]);
  const std::set<std::string> commitments(excluded_values.begin(),excluded_values.end());
  check((direct || !commitments.empty()) && commitments.size()==excluded_values.size(),"Malformed or duplicate regression exclusions");
  unsigned excluded_members=0,excluded_rows=0,allowed_rows=0;
  for (const auto &test:suite) excluded_members+=commitments.contains(sha(test["member"].asString()));
  check(material["schema"]=="unllm.native-sql-materialization/1" && material["qualification_credit"]==0 &&
        (direct || material["census"]==parts_record["census"]) && material["projects"].size()==1 &&
        material["projects"][0]["package"]=="duckdb","Unexpected signed native parts snapshot");
  const auto &release=material["projects"][0],&source=release["source"];
  check(source["archive"]["artifact"]==study.prior["source"]["archive"] &&
        source["binary"]["artifact"]==study.prior["source"]["binary"] &&
        source["signer"]==study.prior["source"]["signer"],"Parts and static source reference resolve to different releases");
  if (direct) {
    const auto source_plan=asset(independent["plan"]);
    check(release["original_reference_worker"]==plan["worker"] &&
          source_plan["census"]==material["census"] &&
          source_plan["package"]==release["package"] &&
          (source_plan.isMember("reserved_members") ? source_plan["reserved_members"]==plan["exclusions"] : commitments.empty()),
          "Original worker, source census or reserved suite differs from materialization");
  }
  study.worker=pinned(plan["worker"],16*1024*1024);
  study.runtime=pristine_runtime(source,release["runtime"],out);
  study.registry=object({{"parts",parts_pin},{"census",material["census"]},{"active_catalog",plan["active_catalog"]},
      {"source_scope_holds",release["scope_holds"]}});
  if (plan.isMember("separate_postgresql_return")) {
    const auto pg=asset(plan["separate_postgresql_return"]);
    study.registry["separate_postgresql_return"]=plan["separate_postgresql_return"];
    study.registry["postgresql_qualification_credit"]=pg["qualification_credit"];
  }
  study.archive=study.prior["source"];
  const auto known=catalog_tokens(plan["active_catalog"]);
  std::map<std::string,J> indexed;
  for (const auto &raw:inventory) {
    if (!raw["declaration"].isObject() || raw["declaration"]["class"].asString().empty()) continue;
    auto factory=raw;
    factory.removeMember("unresolved_query_evidence");
    factory.removeMember("source_refusal_evidence");
    const auto key=factory_key(factory["declaration"]);
    check(indexed.emplace(key,std::move(factory)).second,"Repeated signed factory identity "+key);
  }
  for (const auto &part:release["parts"]) {
    const auto key=factory_key(part["declaration"]);
    check(indexed.contains(key) && part["name"]==indexed.at(key)["name"] &&
        part["implementation"]==indexed.at(key)["implementation"] && part["metadata"]==indexed.at(key)["metadata"] &&
        part["declaration"]==indexed.at(key)["declaration"],"Native part fails signed identity join for "+key);
    const auto &row=indexed.at(key);
    for (const auto &snippet:row["typed_examples"])
      study.seeds[key].push_back({snippet["arguments"],J(),object({{"kind","signed_official_input_only"},
          {"at",snippet["at"]},{"metadata_index",snippet["metadata_index"]}}),{},false});
    if (known.contains(part["elf_symbol"].asString()) || known.contains(key) || known.contains(part["id"].asString()) ||
        known.contains(part["name"].asString())) study.overlap[key]="catalog_identity_or_token_requires_overlap_review";
    study.parts.push_back({key,part,row});
  }
  for (const auto &profile:study.prior["declarations"]) {
    if (profile["cases"].empty()) continue;
    const auto name=factory_key(profile["identity"],"factory");
    for (const auto &row:asset(profile["cases"][0]["join"],4*1024*1024)) {
      const auto &evidence=row["origin"]["source"],&at=evidence["at"];
      check(at["member"].isString() && at["sha256"].isString(),"Missing signed result source");
      if (commitments.contains(sha(at["member"].asString()))) {
        study.reserved[name].insert(argument_key(row["arguments"]));
        ++excluded_rows;
        continue;
      }
      study.seeds[name].push_back({row["arguments"],row["expected"],object({{"kind","public_signed_sqllogictest"},
          {"at",at},{"row",evidence["sql_result_row"]},{"column",evidence["sql_result_column"]},
          {"expected",row["expected"]},{"result_type",profile["claim"]["result_type"]}}),
          profile["claim"]["result_type"].asString(),true});
      ++allowed_rows;
    }
  }
  study.exclusions=object({{"commitments",plan["exclusions"]},{"committed_paths",static_cast<unsigned>(commitments.size())},
      {"prior_suite_members_with_excluded_path",excluded_members},{"excluded_prior_case_rows_used_only_for_overlap_hashes",excluded_rows},
      {"remaining_prior_signed_case_rows",allowed_rows},{"unknown_reserved_literals","Only prior public case identities are available for input duplication checks."}});
  return study;
}

J fixed_names(const Study &study) {
  std::set<std::string> selected;
  for (const auto &part:study.parts) {
    const auto name=part.material["name"].asString();
    if (callable_name(name)) selected.insert(name);
    for (const auto &alias:part.material["metadata"]["aliases"])
      if (alias.isString() && callable_name(alias.asString())) selected.insert(alias.asString());
  }
  auto names=array();
  for (const auto &name:selected) names.append(name);
  return names;
}

std::vector<J> metadata_for(const Part &part,const std::map<std::string,std::vector<J>> &catalog) {
  const auto name=part.material["name"].asString();
  if (catalog.contains(name)) return catalog.at(name);
  std::vector<J> result;
  for (const auto &alias:part.material["metadata"]["aliases"]) {
    if (!alias.isString() || !catalog.contains(alias.asString())) continue;
    for (const auto &row:catalog.at(alias.asString())) {
      // The original system catalog must confirm the signed alias direction.
      if (row["alias_of"]==name) result.push_back(row);
    }
  }
  return result;
}

std::vector<Profile> select_profiles(const Study &,const Part &part,const std::vector<J> &metadata) {
  std::map<std::string,Profile> deduplicated;
  const auto name=part.material["name"].asString();
  const auto kind=part.material["kind"]=="native_aggregate_part"?"aggregate":"scalar";
  for (const auto &meta:metadata) {
    if ((meta["name"]!=name && meta["alias_of"]!=name) || meta["kind"]!=kind || !meta["parameter_types"].isObject()) continue;
    const auto &input=meta["parameter_types"]["list"];
    if (!input.isArray() || input.size()>8) continue;
    std::vector<Type> raw;
    for (const auto &item:input) {
      const auto t=item.isString()?read_type(item.asString()):std::nullopt;
      if (!t) break;
      raw.push_back(*t);
    }
    if (raw.size()!=input.size()) continue;
    if (meta["varargs"].isString() && raw.size()<7) {
      const auto vararg=read_type(meta["varargs"].asString());
      if (raw.empty() && vararg) {
        raw.push_back(*vararg);
        raw.push_back(*vararg);
      }
    }
    if (raw.empty()) continue;
    const auto has_template=std::ranges::any_of(raw,[](const auto &type){return contains_type(type,"TEMPLATE");});
    const auto has_array=std::ranges::any_of(raw,[](const auto &type){return contains_type(type,"ARRAY");});
    const Strings generics=has_template?Strings{"INTEGER","VARCHAR","DOUBLE"}:Strings{"INTEGER"};
    const std::vector<unsigned> dimensions=has_array?std::vector<unsigned>{3,4}:std::vector<unsigned>{3};
    for (const auto &generic:generics) for (const auto size:dimensions) {
      auto types=raw;
      auto type_names=array();
      for (auto &t:types) {
        t=instantiate(std::move(t),Type{generic,0,0,{}},size);
        type_names.append(t.sql());
      }
      const auto id=sha(dump(array({part.material["id"],kind,type_names}),false));
      const auto roles=role_claim(part,meta,types.size());
      auto entry=Profile{id,meta["name"].asString(),kind,part.key,origin_shape(part,meta,types),part.material,meta,part.source,
          roles,descriptions(part,meta,types.size()),std::move(types)};
      const auto existing=deduplicated.find(id);
      if (existing==deduplicated.end() || hold_reasons(existing->second).size()>hold_reasons(entry).size())
        deduplicated.insert_or_assign(id,std::move(entry));
    }
  }
  std::vector<Profile> out;
  for (auto &[key,item]:deduplicated) out.push_back(std::move(item));
  const auto rank=[](const Profile &p) {
    unsigned mismatches=0;
    for (const auto &type:p.types) {
      const auto surface=type.child.empty()?type.base:type.child[0].base;
      if (surface=="INTEGER" || surface=="VARCHAR" || surface=="BOOLEAN" || surface=="DOUBLE" ||
          surface=="BLOB" || surface=="DATE" || surface=="TIME" || surface=="TIMESTAMP" || surface=="INTERVAL") continue;
      ++mismatches;
    }
    return std::tuple{hold_reasons(p).size(),mismatches,p.types.size(),
        p.selection=="original_catalog_signature_needs_factory_bind_review",p.id};
  };
  std::ranges::sort(out,[&](const auto &a,const auto &b){return rank(a)<rank(b);});
  return out;
}
}
