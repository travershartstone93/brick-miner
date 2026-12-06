#include "bulk_qualification.hpp"
#include "queue.hpp"
#include "sqlite_projection.hpp"

namespace v5 {
namespace {
struct DiscoveredCandidate {
  std::string source, prototype;
  std::set<std::string> dispositions;
};

std::string cohort_record(const J &manifest) {
  const auto &interface = manifest["interfaces"][bulk_successor_view];
  if (!interface.isNull())
    return interface["record"].asString();
  check(manifest["interfaces"].isMember(bulk_union_view) || manifest["interfaces"].isMember(bulk_view),
        "The catalog has no verified scored-bulk lineage");
  return bulk_record;
}

J catalog_ref(const Path &path,const std::string &pin) {
  return object({{"path",path.string()},{"sha256",pin}});
}

J sequence_passive_ids(const J &scope,const J &transfer) {
  const auto inventory=load(pinned_projection_input(scope["inventory"]));
  const auto legacy=load(pinned_projection_input(scope["legacy_reference"],16*1024*1024));
  check(inventory["schema"]=="unllm.evaluator.stdlib-stateful-inventory/1" &&
        inventory["source_manifests"]["transfer"]==scope["reference_manifest"] &&
        inventory["source_manifests"]["legacy"]==scope["legacy_reference"],
        "Sequence readback crossed its authorized source inventory");
  auto passive=object();
  for (const auto &group : inventory["groups"]) {
    const auto &origin=group["origin"];
    check(origin=="transfer" || origin=="legacy","Sequence readback crossed its reference kind");
    const auto &declarations=(origin=="transfer" ? transfer : legacy)["candidate_ids"];
    for (const auto &key : group["candidate_ids"]) {
      const auto id=key.asString();
      const auto &row=declarations[id];
      check(row["candidate_id"]==id && (!passive.isMember(id) || dump(passive[id])==dump(row)),
            "Sequence readback crossed a signed declaration");
      passive[id]=row;
    }
  }
  check(passive.size()==inventory["distinct_declaration_ids"].asUInt(),"Incomplete sequence inventory readback");
  return passive;
}

J gsl_passive_ids(const J &scope) {
  const auto partition=load(pinned_projection_input(scope["reference_partition"]));
  auto passive=object();
  for (const auto &row : partition["declarations"]) {
    const auto id=row["candidate_id"].asString();
    check(id.size()==64 && !passive.isMember(id),"Repeated or missing GSL declaration identity");
    passive[id]=row;
  }
  return passive;
}

J native_passive_readback(const Path &package,const J &manifest,const J &review,const J &batch,
                         const J &verdicts) {
  const auto &scope=batch["freeze"]["native_scope"], &walk_pin=review["native_crosswalk"];
  const auto member=walk_pin["path"].asString();
  const auto path=project_file(package,member);
  check(walk_pin["sha256"]==manifest["files"][member] && walk_pin["sha256"]==digest(path) &&
        walk_pin["sha256"]==scope["crosswalk_sha256"],"Native audit crossed the frozen crosswalk");
  const auto walk=load(path);
  const auto reference=load(pinned_projection_input(scope["reference_manifest"],16*1024*1024));
  const bool sequence=scope["native_type"]=="stdlib_sequence";
  const bool gsl=scope["native_type"]=="gsl_scalar";
  const bool stdlib=sequence || scope["native_type"]=="stdlib";
  const auto passive=gsl ? gsl_passive_ids(scope) :
                     sequence ? sequence_passive_ids(scope,reference) : reference[stdlib ? "candidate_ids" : "candidates"];
  const auto &jobs=batch["candidates"];
  const auto closure=stdlib || gsl ? sha(dump(batch["freeze"]["runtime"])) : std::string{};
  check(walk.isObject() && passive.isObject() && walk.size()==passive.size() &&
        (sequence || passive.size()==reference["counts"][gsl ? "signed_declarations" : "candidate_ids"].asUInt()),
        "Native crosswalk has an incomplete independent denominator");
  auto dispositions=object(), counts=object(), families=object(), measured=object();
  std::set<std::string> verified_jobs;
  for (const auto &passive_id : passive.getMemberNames()) {
    const auto &row=passive[passive_id], &link=walk[passive_id];
    auto state=link["status"].asString();
    const auto family=link["family"].asString();
    check(row["candidate_id"]==passive_id && link["declaration_sha256"]==passive_id && !state.empty(),
          "Unjoined native passive declaration");
    if (state=="enrolled") {
      const auto name=link["job"].asString(), id=link["measured_candidate_id"].asString();
      const auto &entry=jobs[name], &decl=entry["declaration"], &profile=entry["profile"];
      const auto &runtime=batch["freeze"]["runtime"][entry["runtime_id"].asString()];
      const auto implementation=stdlib || gsl ? J(closure) : runtime["sha256"];
      const auto identity=array({gsl ? "unllm.gsl-bulk-candidate/1" :
          stdlib ? "unllm.stdlib-bulk-candidate/1" : "unllm.native-bulk-candidate/1",
          passive_id,row[gsl ? "canonical" : stdlib ? "canonical_signature" : "signature"],implementation,entry["profile_id"]});
      auto original=decl;
      original.removeMember("passive_candidate_id");
      if (!stdlib)
        original.removeMember("archive_sha256");
      if (gsl)
        original.removeMember("member");
      original["candidate_id"]=passive_id;
      check(profile["id"]==(gsl ? gsl_bulk_profile : stdlib ? stdlib_bulk_profile : "native-abi-batch") &&
            profile["method"]==family && profile["meaning"]==link["behavior"] &&
            decl["passive_candidate_id"]==passive_id && decl["candidate_id"]==id &&
            decl["archive_sha256"]==entry["source"]["archive"]["sha256"] && dump(original)==dump(row) &&
            link["implementation_sha256"]==implementation &&
            ((!stdlib && !gsl) || (entry["implementation_sha256"]==implementation && scope["implementation_sha256"]==implementation)) &&
            sha(dump(identity,false))==id &&
            verdicts.isMember(id) && verified_jobs.insert(name).second,"Native runtime or result crossed a passive ID");
      state=verdicts[id].asString();
      measured[passive_id]=object({{"job",name},{"candidate_id",id},{"implementation_sha256",implementation},
                                   {"operation",entry["operation"]},{"verdict",state}});
    }
    dispositions[passive_id]=state;
    counts[state]=counts[state].asUInt()+1;
    if (!family.empty()) {
      auto &n=families[family][state];
      n=n.asUInt()+1;
    }
  }
  check(verified_jobs.size()==jobs.size() && verified_jobs.size()==verdicts.size(),
        "Native measurement census differs from its terminal queue");
  return object({{"reference",scope["reference_manifest"]},{"crosswalk",walk_pin},
      {"candidate_ids",passive.size()},{"counts",counts},{"families",families},
      {"measured",measured},{"disposition_by_passive_candidate",dispositions}});
}

J reviewed_cohort(const Path &package,const J &manifest) {
  const auto member = cohort_record(manifest);
  const auto file = project_file(package,member);
  check(manifest["files"][member] == digest(file),"The declared cohort record changed");
  const auto review = load(file);
  const Path queue = review["queue"].asString();
  check_corpus(queue);
  check(review["schema"] == "unllm.bulk-qualification-catalog/1" && review["production_activation"]==false &&
        review["terminal_sqlite_sha256"] == digest(queue/"queue.sqlite"),"The cohort ledger crossed the catalog");
  const auto batch = load(queue/"batch.json");
  check(batch["dispatch_schema"] == bulk_dispatch && batch["proposal_sha256"] == review["batch"],
        "The reviewed cohort differs from its dispatch grant");
  const auto terminal = verified_terminal_family_ledger(queue,batch);
  check(terminal["sqlite_sha256"] == review["terminal_sqlite_sha256"],"The authenticated cohort changed during readback");

  auto admitted = object();
  for (const auto &entry : review["members"]) {
    const auto contract = project_file(package,entry["contract"].asString());
    const auto scope = contract.parent_path()/"scope.json";
    const auto name = scope.lexically_relative(package).generic_string();
    check(manifest["files"][name] == digest(scope),"The scoped admission proof differs");
    const auto candidate = load(scope)["candidate"];
    const auto id = candidate["declaration"]["candidate_id"].asString();
    check(!id.empty() && !admitted.isMember(id) && entry["binding"]["key"]["binding_id"] == candidate["operation"],
          "Duplicate or crossed admitted candidate proof");
    admitted[id] = candidate;
  }
  auto picked = object(), dispositions = object(), references = object();
  std::set<std::string> admitted_groups;
  std::map<std::string,std::string> withheld_groups;
  unsigned qualified = 0, aliases = 0, qualified_without_admission = 0;
  for (const auto &job : batch["candidates"].getMemberNames()) {
    const auto candidate = batch["candidates"][job];
    const auto id = candidate["declaration"]["candidate_id"].asString();
    const auto result = load(queue/job/"result.json");
    check(!id.empty() && !dispositions.isMember(id) && dump(result["candidate"])==dump(candidate) &&
          terminal["checkpoints"][job]["attempts"].asUInt()==1,"The worker verdict crossed a frozen candidate");
    const auto native = result["disposition"].asString();
    const auto &profile = candidate["profile"];
    const auto group = profile["id"] == "mpfr-rounded" ? profile["expression_sha256"].asString() :
                                                       result["behavior_sha256"].asString();
    check(!result["ordinary_qualified"].asBool() || group.size() == 64,
          "A qualified candidate lacks its behavior identity");
    std::string state = native;
    if (admitted.isMember(id)) {
      check(result["ordinary_qualified"]==true && dump(candidate)==dump(admitted[id]),"The admitted candidate does not match its qualified attempt");
      picked[id] = candidate["operation"];
      admitted_groups.insert(group);
      state = "already_admitted";
    } else if (result["ordinary_qualified"].asBool()) {
      withheld_groups.emplace(id,group);
    } else {
      state = "measured_"+state;
    }
    qualified += result["ordinary_qualified"].asBool();
    dispositions[id] = state;
  }
  check(picked.size()==review["members"].size(),"An admitted binding had no matching terminal job");
  for (const auto &[id,group] : withheld_groups) {
    if (admitted_groups.contains(group)) {
      dispositions[id] = "equivalent_qualified_variant";
      ++aliases;
    } else {
      dispositions[id] = "qualified_without_admission";
      ++qualified_without_admission;
    }
  }
  const auto &program_sources=batch["freeze"]["numeric_scope"]["program_sources"];
  if (batch["freeze"].isMember("numeric_scope") && program_sources.isNull()) {
    const auto expected = batch["freeze"]["numeric_scope"]["reference_manifest"];
    const auto reference = load(pinned_projection_input(expected,16*1024*1024));
    for (const auto &id : reference["candidates"].getMemberNames()) {
      const auto status = reference["candidates"][id]["disposition"].asString();
      if (!dispositions.isMember(id))
        references[id] = status.starts_with("reference_") ? status : "reference_"+status;
    }
  }
  auto cohort=object({{"grant_sha256",review["batch"]},{"terminal_sqlite_sha256",terminal["sqlite_sha256"]},
      {"attempted",dispositions.size()},{"ordinary_qualified",qualified},{"admitted",picked.size()},
      {"equivalent_variants",aliases},{"qualified_without_admission",qualified_without_admission},
      {"verdicts",dispositions},{"reference_dispositions",references},{"parent",review["parent"]}});
  if (batch["freeze"].isMember("native_scope")) {
    cohort["native_passive"]=native_passive_readback(package,manifest,review,batch,dispositions);
    cohort.removeMember("verdicts");
  }
  if (program_sources.isObject()) {
    cohort["program_sources"]=object({{"plan",program_sources["plan"]},{"counts",program_sources["counts"]},
        {"source_receipts",program_sources["source_receipts"]},{"measured_dispositions",dispositions}});
    cohort.removeMember("verdicts");
  }
  return cohort;
}
} // namespace

J review_bulk_eligibility(const Path &catalog,const std::string &pin,const Path &inventory,const std::string &inventory_pin) {
  auto reference = catalog_ref(catalog,pin), cohorts = array(), statuses = object(), passive = array();
  std::set<std::string> visited;
  for (unsigned depth=0;depth<32;++depth) {
    const Path package = reference["path"].asString();
    const auto sha256 = reference["sha256"].asString();
    check(visited.insert(sha256).second,"Repeated catalog in bulk eligibility ancestry");
    (void)verify(package,sha256);
    const auto manifest = load(package/"manifest.json");
    const auto cohort = reviewed_cohort(package,manifest);
    for (const auto &id : cohort["verdicts"].getMemberNames())
      if (!statuses.isMember(id))
        statuses[id] = cohort["verdicts"][id];
    for (const auto &id : cohort["reference_dispositions"].getMemberNames())
      if (!statuses.isMember(id))
        statuses[id] = cohort["reference_dispositions"][id];
    auto compact = cohort;
    compact.removeMember("verdicts");
    compact.removeMember("reference_dispositions");
    if (cohort.isMember("native_passive")) {
      auto report=compact["native_passive"];
      compact.removeMember("native_passive");
      report["carrier"]=reference;
      passive.append(report);
    }
    compact["carrier"] = reference;
    cohorts.append(compact);
    if (!manifest["interfaces"].isMember(bulk_successor_view))
      break;
    reference = cohort["parent"];
    check(depth+1<32,"Bulk eligibility ancestry exceeds its traversal bound");
  }
  const auto inventory_data = reviewed_bulk_discovery(inventory,inventory_pin);
  std::map<std::string,DiscoveredCandidate> discovered;
  for (const auto &site : inventory_data["rows"]) {
    if (!site["candidate_id"].isString())
      continue;
    const auto source = site["source"].asString(), state = site["candidate_disposition"].asString();
    const auto prototype = site.get("canonical_signature",site["signature"]).asString();
    const auto [found,inserted] = discovered.emplace(site["candidate_id"].asString(),
        DiscoveredCandidate{source,prototype,{state}});
    if (!inserted) {
      check(found->second.source==source && found->second.prototype==prototype,
            "Discovery identity changed its source or ABI");
      found->second.dispositions.insert(state);
    }
  }
  for (const auto &id : statuses.getMemberNames())
    check(discovered.contains(id),"A scored or referenced candidate escaped the signed discovery denominator");
  auto totals = object(), by_source = object(), conflicts = object();
  for (const auto &[id,shape] : discovered) {
    const auto &[source,prototype,reported] = shape;
    const auto disposition = reported.size() == 1 ? *reported.begin() : "conflicting_discovery_dispositions";
    if (reported.size() > 1)
      conflicts[id] = object({{"source",source},{"prototype",prototype},
                             {"dispositions",string_array(Strings(reported.begin(),reported.end()))}});
    if (!statuses.isMember(id))
      statuses[id] = disposition=="pending_eligibility" ? "pending_independent_profile" : disposition;
    const auto state = statuses[id].asString();
    totals[state] = totals[state].asUInt()+1;
    auto &summary = by_source[source];
    summary["count"] = summary["count"].asUInt()+1;
    summary["dispositions"][state] = summary["dispositions"][state].asUInt()+1;
    if (state == "pending_independent_profile")
      summary["pending_abi_shapes"][prototype] = summary["pending_abi_shapes"][prototype].asUInt()+1;
  }
  check(statuses.size() == inventory_data["discovery_counts"]["candidate_identities"].asUInt(),
        "Bulk eligibility census does not match the verified denominator");
  auto report=object({{"schema","unllm.bulk-eligibility-readback/1"},{"catalog",catalog_ref(catalog,pin)},
      {"inventory",catalog_ref(inventory,inventory_pin)},{"cohorts",cohorts},{"discovery_counts",inventory_data["discovery_counts"]},
      {"counts",totals},{"by_source",by_source},{"discovery_conflicts",conflicts},{"disposition_by_candidate",statuses},
      {"candidate_attempts",0},{"qualified_additions",0},{"production_activation",false}});
  if (!passive.empty())
    report["native_passive_cohorts"]=passive;
  return report;
}
} // namespace v5
