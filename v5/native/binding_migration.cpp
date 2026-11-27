#include "database.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <algorithm>

namespace v5 {
namespace {
const std::string pending = "structural inventory pending qualification";
const std::string isolated = "qualified in isolated stage";
const std::string current_scope = "detached-current-parent";
const std::string earlier_scope = "detached-earlier-parent";
const std::string missing_scope = "pending-qualification";

J contract_evidence(const J &contract, const J &hash, const std::string &parent) {
  auto claims = object();
  for (const auto &name : contract["claims"].getMemberNames())
    claims[name] = contract["claims"][name]["status"];
  return object({{"catalog_sha256", parent}, {"contract_sha256", hash},
                 {"contract_version", contract["schema"]},
                 {"qualification", contract["qualification"]},
                 {"primary_family", contract["primary_family"]},
                 {"claim_status", claims}});
}

J scope_evidence(const J &scope, const J &review, const std::string &parent) {
  const auto path = project_file(runs, scope["manifest"].asString());
  const auto raw_manifest = bytes(path);
  const auto manifest = parse(raw_manifest);
  const auto contract_bytes = bytes(project_file(path.parent_path(), "contract.json"));
  const auto contract = parse(contract_bytes);
  check(sha(raw_manifest) == scope["sha256"].asString() &&
            manifest["catalog_sha256"] == parent &&
            sha(contract_bytes) == manifest["files"]["contract.json"].asString() &&
            contract["qualification"]["level"] == "ordinary-emission-tested" &&
            contract["qualification"]["scope"].isString(),
        "Detached contract or qualification scope changed");
  auto evidence = contract_evidence(contract, manifest["files"]["contract.json"], parent);
  evidence["manifest"] = scope["manifest"];
  evidence["manifest_sha256"] = scope["sha256"];
  for (const auto *field : {"domain_sha256", "selector", "record_scope", "alias_of"})
    if (review.isMember(field))
      evidence[field] = review[field];
  return evidence;
}

bool same_binding(const J &identity, const J &entry) {
  const auto &key = identity["key"];
  return entry["binding_id"] == key["binding_id"] &&
         entry["component_id"] == key["component_id"] &&
         entry["from"] == key["from"] && entry["to"] == key["to"] &&
         entry["binding_sha256"] == identity["binding_sha256"];
}
} // namespace

J reconcile_active_bindings(const Path &package, const std::string &pin,
                            const Path &registry, const std::string &registry_pin) {
  const auto registry_bytes = bytes(registry);
  check(sha(registry_bytes) == registry_pin, "Active reconciliation registry pin mismatch");
  const auto inputs = parse(registry_bytes);
  const auto &config = inputs["active_binding_review"];
  check(inputs["schema"] == "unllm.source-registry/1" &&
            config.isObject() && config["ranked_target"].isString() &&
            config["last_ranked_scope"].isObject() && config["known_detached"].isArray(),
        "Missing active binding reconciliation inputs");
  auto job = retained_binding_job(registry, config["ranked_target"].asString(), registry_pin);
  const auto priority = rank_job_usage(job);
  job["previous_scopes"].append(config["last_ranked_scope"]);
  verify(package, pin);
  const auto reviewed = select_ranked_scope(package, pin, priority, job);
  check(reviewed["selected"].isNull() &&
            reviewed["reviewed_predecessors"].size() == job["previous_scopes"].size(),
        "Supplied-request ranking still has pending binding evidence");

  std::map<std::string, J> supplied, scoped;
  auto outside_active = array();
  Json::ArrayIndex index = 0;
  for (const auto &entry : priority["bindings"]) {
    if (entry["ledger_revision"].isNull()) {
      outside_active.append(entry);
      continue;
    }
    const auto sha = entry["binding_sha256"].asString();
    check(supplied.emplace(sha, entry).second, "Duplicate supplied binding revision");
    if (entry["disposition"] != pending)
      continue;
    const auto &review = reviewed["reviewed_predecessors"][index];
    const auto &scope = job["previous_scopes"][index++];
    check(review["binding_id"] == entry["binding_id"] &&
              review["manifest_sha256"] == scope["sha256"],
          "Ranked review differs from supplied binding evidence");
    scoped.emplace(sha, scope_evidence(scope, review, pin));
  }
  check(index == reviewed["reviewed_predecessors"].size(),
        "Unaccounted reviewed binding evidence");

  const auto replay_ref = config["archived_replay_usage"];
  const auto replay_file = project_file(runs, replay_ref["path"].asString());
  const auto replay_bytes = bytes(replay_file);
  check(sha(replay_bytes) == replay_ref["sha256"].asString(),
        "Saved interpretation usage pin mismatch");
  const auto replay = parse(replay_bytes);
  check(replay["schema"] == "unllm.h1b-replay-usage/1" &&
            replay["active_manifest_sha256"] == base_hash.c_str() &&
            replay["ledger_sha256"] == job["ledger_sha256"] && replay["requests"] == 100 &&
            replay["bindings"].isArray(),
        "Saved interpretation usage has the wrong inventory context");
  std::map<std::string, J> replay_rows;
  for (const auto &entry : replay["bindings"])
    check(entry["requests"].isArray() &&
              entry["request_count"].asUInt() == entry["requests"].size() &&
              replay_rows.emplace(entry["binding_sha256"].asString(), entry).second,
          "Invalid or repeated saved interpretation binding");

  std::map<std::string, J> extras, earlier;
  for (const auto &scope : config["known_detached"]) {
    const auto binding = scope["binding_id"].asString();
    check(!binding.empty() && extras.emplace(binding, scope).second,
          "Repeated independently qualified scope");
    if (scope.isMember("earlier_parent")) {
      const auto &previous = scope["earlier_parent"];
      const auto manifest = project_file(runs, previous["manifest"].asString());
      check(manifest.filename() == "manifest.json" && previous["sha256"] != pin,
            "Invalid earlier parent reference");
      verify(manifest.parent_path(), previous["sha256"].asString());
      earlier[binding] = previous;
    }
  }

  const auto active = verified_base();
  const auto contracts_file = active / "providers/contracts.json";
  const auto active_rows = load(contracts_file)["providers"];
  const auto active_doc = digest(contracts_file);
  const auto bundle = package / "bundle";
  const auto staged_rows = load(bundle / "providers/contracts.json")["providers"];
  std::map<std::string, J> staged;
  for (const auto &contract : load(package / "contracts.json"))
    check(staged.emplace(sha(dump(contract)), contract).second, "Repeated regular stage contract");

  const auto ledger = project_file(runs, job["migration_snapshot"].asString() + "/ledger.sqlite");
  check(digest(ledger) == job["ledger_sha256"].asString(), "Active ledger changed after ranking");
  Database db(ledger, true);
  db.script("PRAGMA trusted_schema=OFF; BEGIN");
  check(db.query("SELECT path,legacy_manifest_sha256 FROM generation WHERE role='active legacy'") ==
            std::vector<Strings>{{active, base_hash}} &&
            db.query("SELECT path,legacy_manifest_sha256 FROM generation WHERE role='reviewed stage input'") ==
            std::vector<Strings>{{bundle, digest(bundle / "SHA256SUMS")}},
        "Active or reviewed stage generation differs from frozen inventory");
  const auto frozen = db.query(
      "SELECT i.revision,r.row_sha256,i.header_sha256,r.legacy_row,i.disposition,i.reason,"
      "i.contract_hash,i.activated,i.legacy_document_sha256,i.legacy_version "
      "FROM inventory i JOIN revision r ON r.key=i.revision "
      "WHERE i.role='active legacy' AND i.kind='binding' ORDER BY i.ordinal");
  check(frozen.size() == active_rows.size() && replay_rows.size() == frozen.size(),
        "Incomplete active binding inventory");

  J counts = object({{"isolated-stage", 0}, {current_scope, 0},
                     {earlier_scope, 0}, {missing_scope, 0}});
  auto bindings = array();
  std::vector<J> remaining;
  for (Json::ArrayIndex i = 0; i < active_rows.size(); ++i) {
    const auto &raw = active_rows[i];
    auto identity = file_binding_identity(raw, active);
    const auto id = raw["id"].asString();
    const auto sha = identity["binding_sha256"].asString();
    const auto &prior = frozen[i];
    const auto header = identity["header_sha256"].asString();
    const auto raw_sha = miner::sha(dump(raw));
    check(prior[0] == miner::sha(dump(array({"binding", raw_sha, header}))) &&
              prior[1] == raw_sha && prior[2] == header && prior[3] == dump(raw) &&
              prior[7] == "0" && prior[8] == active_doc,
          "Active binding differs from frozen revision: " + id);
    auto evidence = J();
    std::string disposition = missing_scope;
    if (prior[4] == isolated) {
      check(staged.contains(prior[6]) && std::count(staged_rows.begin(), staged_rows.end(), raw) == 1 &&
                file_binding_identity(raw, bundle) == identity,
            "Frozen regular-stage qualification differs from exact binding: " + id);
      const auto &contract = staged.at(prior[6]);
      check(contract["provider_id"] == raw["brick"] &&
                contract["capability_id"] == (raw["effect"].isNull() ? raw["id"] : raw["effect"]) &&
                contract["interface"]["structural_input"] == raw["from"] &&
                contract["interface"]["structural_output"] == raw["to"] &&
                contract["interface"]["callable"] == raw["call"],
            "Regular contract describes a different binding: " + id);
      evidence = contract_evidence(contract, prior[6], pin);
      disposition = "isolated-stage";
    } else {
      check(prior[4] == pending, "Unexpected active ledger disposition: " + id);
    }
    if (scoped.contains(sha)) {
      check(evidence.isNull(), "Overlapping current binding evidence: " + id);
      evidence = scoped.at(sha);
      scoped.erase(sha);
      disposition = current_scope;
    }
    if (extras.contains(id)) {
      check(evidence.isNull(), "Earlier scope would replace current binding evidence: " + id);
      auto scope = extras.at(id);
      const auto old = earlier.contains(id) ? earlier.at(id) : J{};
      const auto catalog = old.isNull() ? package
          : project_file(runs, old["manifest"].asString()).parent_path();
      const auto scope_pin = old.isNull() ? pin : old["sha256"].asString();
      auto exact = identity["key"];
      exact["binding_sha256"] = identity["binding_sha256"];
      exact["header_sha256"] = identity["header_sha256"];
      evidence = scope_evidence(scope, review_binding_stage(catalog, scope_pin, scope, exact), scope_pin);
      extras.erase(id);
      disposition = old.isNull() ? current_scope : earlier_scope;
    }

    const auto ranked = supplied.contains(sha) ? supplied.at(sha) : J{};
    if (!ranked.isNull()) {
      check(same_binding(identity, ranked) && ranked["ledger_revision"] == prior[0],
            "Supplied construction uses a different binding revision: " + id);
      supplied.erase(sha);
    }
    check(replay_rows.contains(sha) && same_binding(identity, replay_rows.at(sha)),
          "Saved interpretation usage differs from exact binding: " + id);
    auto inferred = replay_rows.at(sha)["requests"];
    replay_rows.erase(sha);
    identity.removeMember("contract_sha256");
    identity.removeMember("qualification");
    auto item = object({{"binding", identity},
                        {"ledger_revision", prior[0]},
                        {"legacy_version", prior[9]},
                        {"ledger_disposition", prior[4]},
                        {"ledger_reason", prior[5]},
                        {"disposition", disposition}, {"evidence", evidence},
                        {"supplied_requests", ranked.get("requests", array())},
                        {"saved_interpretation_requests", inferred},
                        {"activated", false}});
    bindings.append(item);
    counts[disposition] = counts[disposition].asUInt() + 1;
    if ((disposition == missing_scope || disposition == earlier_scope) && !inferred.empty())
      remaining.push_back(item);
  }
  check(scoped.empty() && extras.empty() && supplied.empty() && replay_rows.empty(),
        "Unaccounted binding evidence or usage");
  std::sort(remaining.begin(), remaining.end(), [](const auto &a, const auto &b) {
    const auto n = a["saved_interpretation_requests"].size();
    const auto m = b["saved_interpretation_requests"].size();
    return n != m ? n > m : a["binding"]["key"] < b["binding"]["key"];
  });
  auto queue = array();
  for (const auto &item : remaining)
    queue.append(object({{"binding", item["binding"]["key"]},
                         {"ledger_revision", item["ledger_revision"]},
                         {"disposition", item["disposition"]},
                         {"requests", item["saved_interpretation_requests"]}}));
  return object({{"schema", "unllm.h1b-active-binding-reconciliation/1"},
                 {"catalog_sha256", pin}, {"active_manifest_sha256", base_hash},
                 {"ledger_sha256", job["ledger_sha256"]}, {"registry_sha256", registry_pin},
                 {"supplied_priority_sha256", miner::sha(dump(priority))},
                 {"saved_interpretation_usage", replay_ref},
                 {"counts", counts}, {"active_bindings", bindings},
                 {"supplied_outside_active", outside_active},
                 {"needs_evidence_with_saved_interpretation_use", queue},
                 {"scope", "Accounting for exact active legacy binding rows using the pinned "
                           "regular stage and explicitly reviewed detached evidence. Evidence is "
                           "limited to its recorded scope and parent. No activation."}});
}

Path review_staged_bindings(const Path &package, const std::string &pin,
                            const Path &registry, const std::string &registry_pin) {
  verify(package, pin);
  const auto work = fresh_run("v5-staged-binding-preflight");
  auto projections = review_projected_contracts(package, work);
  const auto active = reconcile_active_bindings(package, pin, registry, registry_pin);

  std::map<std::string, Json::ArrayIndex> positions;
  auto &entries = projections["entries"];
  for (Json::ArrayIndex i = 0; i < entries.size(); ++i) {
    auto &entry = entries[i];
    if (entry["kind"] == "library-class") {
      entry["scope"] = "regular-stage-class";
      continue;
    }
    entry["scope"] = "regular-stage-only";
    check(positions.emplace(entry["binding"]["logical_id"].asString(), i).second,
          "Duplicate staged binding identity");
  }

  auto dispositions = array();
  auto counts = object({{"regular-stage-active", 0}, {"detached-evidence-only", 0},
                        {"earlier-parent-evidence", 0}, {"pending-qualification", 0}});
  for (const auto &row : active["active_bindings"]) {
    const auto &binding = row["binding"];
    const auto found = positions.find(binding["logical_id"].asString());
    const auto &status = row["disposition"];
    auto item = object({{"binding", binding}, {"ledger_revision", row["ledger_revision"]},
                        {"source_disposition", status}, {"evidence", row["evidence"]}});
    std::string verdict, reason;
    if (status == "isolated-stage") {
      check(found != positions.end(), "Qualified active binding is absent from candidate projections");
      auto &entry = entries[found->second];
      check(entry["binding"] == binding &&
                entry["contract_sha256"] == row["evidence"]["contract_sha256"],
            "Candidate projection points to a different binding revision or contract");
      verdict = "regular-stage-active";
      entry["scope"] = verdict;
    } else {
      check(found == positions.end(), "Excluded active binding appears in staged candidate projections");
      if (status == current_scope) {
        verdict = "detached-evidence-only";
        reason = "Reviewed evidence exists as a detached overlay outside this package's synchronized views.";
      } else if (status == earlier_scope) {
        verdict = "earlier-parent-evidence";
        reason = "Reviewed detached evidence is pinned to an earlier package.";
      } else {
        check(status == missing_scope, "Unknown active review disposition");
        verdict = "pending-qualification";
        reason = row["ledger_reason"].asString();
      }
    }
    item["verdict"] = verdict;
    if (!reason.empty())
      item["exclusion_reason"] = reason;
    counts[verdict] = counts[verdict].asUInt() + 1;
    dispositions.append(item);
  }

  const auto fields = object({{"schema", "unllm.h1b-staged-review/1"},
                              {"package_sha256", pin}, {"active_manifest_sha256", base_hash},
                              {"registry_sha256", registry_pin},
                              {"reconciliation_sha256", sha(dump(active))},
                              {"active_counts", counts}, {"active_dispositions", dispositions},
                              {"projections", projections}, {"activation_performed", false},
                              {"scope", "Exact regular package and reconciled active row bindings. "
                                        "Review preflight with detached evidence excluded."}});
  write(work / ".receipt.json", fields);
  const auto out = work / "receipt.json";
  fs::rename(work / ".receipt.json", out);
  return out;
}
} // namespace v5
