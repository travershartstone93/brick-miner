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
  if (batch["freeze"].isMember("numeric_scope")) {
    const auto expected = batch["freeze"]["numeric_scope"]["reference_manifest"];
    const auto reference = load(pinned_projection_input(expected,16*1024*1024));
    for (const auto &id : reference["candidates"].getMemberNames()) {
      const auto status = reference["candidates"][id]["disposition"].asString();
      if (!dispositions.isMember(id))
        references[id] = status.starts_with("reference_") ? status : "reference_"+status;
    }
  }
  return object({{"grant_sha256",review["batch"]},{"terminal_sqlite_sha256",terminal["sqlite_sha256"]},
      {"attempted",dispositions.size()},{"ordinary_qualified",qualified},{"admitted",picked.size()},
      {"equivalent_variants",aliases},{"qualified_without_admission",qualified_without_admission},
      {"verdicts",dispositions},{"reference_dispositions",references},{"parent",review["parent"]}});
}
} // namespace

J review_bulk_eligibility(const Path &catalog,const std::string &pin,const Path &inventory,const std::string &inventory_pin) {
  auto reference = catalog_ref(catalog,pin), cohorts = array(), statuses = object();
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
  return object({{"schema","unllm.bulk-eligibility-readback/1"},{"catalog",catalog_ref(catalog,pin)},
      {"inventory",catalog_ref(inventory,inventory_pin)},{"cohorts",cohorts},{"discovery_counts",inventory_data["discovery_counts"]},
      {"counts",totals},{"by_source",by_source},{"discovery_conflicts",conflicts},{"disposition_by_candidate",statuses},
      {"candidate_attempts",0},{"qualified_additions",0},{"production_activation",false}});
}
} // namespace v5
