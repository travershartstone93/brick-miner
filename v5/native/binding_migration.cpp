#include "database.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "retained_import.hpp"
#include "qualified_bindings.hpp"
#include "category_discovery.hpp"
#include "run_relation_review.hpp"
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
                            const Path &registry, const std::string &registry_pin,
                            const Path &parent) {
  verify(package, pin);
  const auto manifest = load(package / "manifest.json");
  const bool successor = manifest["interfaces"].isMember("retained_binding_import");
  check(successor == !parent.empty(), "Retained successor preflight requires the pinned parent package");
  const auto imported = successor ? load(package / retained_import_record) : J{};
  std::map<std::string, J> pending_imports;
  for (const auto &item : retained_import_items(imported))
    pending_imports.emplace(item["binding"]["logical_id"].asString(), item);
  const auto work = fresh_run("v5-staged-binding-preflight");
  auto projections = review_projected_contracts(package, work);
  const bool has_qualified = manifest["interfaces"].isMember("qualified_bindings");
  const auto qualified = has_qualified ? review_qualified_projections(package, work) : J{};
  std::map<std::string, J> pending_qualified;
  if (has_qualified)
    for (const auto &entry : qualified["records"])
      check(pending_qualified.emplace(entry["binding"]["logical_id"].asString(), entry).second,
            "Duplicate qualified binding identity");
  const auto active = reconcile_active_bindings(successor ? parent : package,
      successor ? imported["parent_sha256"].asString() : pin, registry, registry_pin);

  std::map<std::string, Json::ArrayIndex> positions;
  std::set<std::string> capability_ids, qualified_capability_ids;
  auto &entries = projections["entries"];
  for (Json::ArrayIndex i = 0; i < entries.size(); ++i) {
    auto &entry = entries[i];
    if (entry["kind"] == "library-class") {
      entry["scope"] = "regular-stage-class";
      continue;
    }
    entry["scope"] = "regular-stage-only";
    const auto logical_id = entry["binding"]["logical_id"].asString();
    check(!pending_qualified.contains(logical_id) && positions.emplace(logical_id, i).second,
          "Overlapping or duplicate staged binding identity");
    capability_ids.insert(entry["capability_id"].asString());
  }

  auto dispositions = array();
  auto counts = object({{"regular-stage-active", 0}, {"detached-evidence-only", 0},
                        {"earlier-parent-evidence", 0}, {"pending-qualification", 0}});
  if (has_qualified)
    counts["qualified-opt-in"] = 0;
  for (const auto &row : active["active_bindings"]) {
    const auto &binding = row["binding"];
    const auto found = positions.find(binding["logical_id"].asString());
    const auto &status = row["disposition"];
    auto item = object({{"binding", binding}, {"ledger_revision", row["ledger_revision"]},
                        {"source_disposition", status}, {"evidence", row["evidence"]}});
    std::string verdict, reason;
    const auto pending = pending_imports.find(binding["logical_id"].asString());
    const auto exact = pending_qualified.find(binding["logical_id"].asString());
    if (pending != pending_imports.end()) {
      const auto &import = pending->second;
      check(status == current_scope && found != positions.end() &&
                entries[found->second]["binding"] == binding &&
                entries[found->second]["contract_sha256"] == import["projected_contract_sha256"] &&
                row["evidence"]["manifest_sha256"] == import["detached_manifest_sha256"] &&
                row["evidence"]["contract_sha256"] == import["original_contract_sha256"],
            "Projected retained import does not match the exact reconciled binding");
      verdict = "imported-active";
      entries[found->second]["scope"] = verdict;
      item["projected_contract_sha256"] = import["projected_contract_sha256"];
      pending_imports.erase(pending);
    } else if (exact != pending_qualified.end()) {
      const auto &entry = exact->second;
      auto identity = entry["binding"];
      const auto contract = identity["contract_sha256"];
      identity.removeMember("contract_sha256");
      identity.removeMember("qualification");
      check(status == current_scope && found == positions.end() && identity == binding &&
                contract == row["evidence"]["contract_sha256"] &&
                entry["manifest_sha256"] == row["evidence"]["manifest_sha256"],
            "Opt-in projection differs from its active binding or evidence");
      verdict = "qualified-opt-in";
      item["projected_contract_sha256"] = contract;
      qualified_capability_ids.insert(binding["effect"].asString());
      pending_qualified.erase(exact);
    } else if (status == "isolated-stage") {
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
  check(pending_imports.empty() && pending_qualified.empty(),
        "Missing imported or opt-in binding in active reconciliation");

  auto fields = object({{"schema", "unllm.h1b-staged-review/1"},
                              {"package_sha256", pin}, {"active_manifest_sha256", base_hash},
                              {"registry_sha256", registry_pin},
                              {"reconciliation_sha256", sha(dump(active))},
                              {"active_counts", counts}, {"active_dispositions", dispositions},
                              {"projections", projections}, {"activation_performed", false},
                              {"scope", "Exact regular package and reconciled active row bindings. "
                                        "Review preflight with detached evidence excluded."}});
  if (successor) {
    fields["retained_import"] = imported;
    fields["scope"] = imported.isMember("imports")
        ? "Exact successor and reconciled active row bindings. The pinned retained batch is included in all three projections."
        : "Exact successor and reconciled active row bindings. The pinned retained import is included in all three projections.";
  }
  if (has_qualified) {
    const auto compatibility_capabilities = capability_ids.size();
    capability_ids.insert(qualified_capability_ids.begin(), qualified_capability_ids.end());
    const auto rows = positions.size();
    const auto opt_in_rows = qualified["records"].size();
    fields["qualified_projections"] = qualified;
    fields["staged_coverage"] = object({
        {"compatibility_row_bindings", Json::UInt64(rows)},
        {"opt_in_row_bindings", opt_in_rows},
        {"total_row_bindings", Json::UInt64(rows + opt_in_rows)},
        {"library_classes", Json::UInt64(entries.size() - rows)},
        {"compatibility_capability_ids", Json::UInt64(compatibility_capabilities)},
        {"opt_in_capability_ids", Json::UInt64(qualified_capability_ids.size())},
        {"distinct_row_capability_ids", Json::UInt64(capability_ids.size())}});
    fields["scope"] = "Reconciled active row bindings across compatibility and opt-in views. "
                      "Each logical binding is counted once.";
  }
  write(work / ".receipt.json", fields);
  const auto out = work / "receipt.json";
  fs::rename(work / ".receipt.json", out);
  return out;
}

namespace {
struct ReviewedInput {
  Path archive;
  J evidence;
  std::string destination;
  J binding;
};

ReviewedInput reviewed_input(const J &member, const J &registrations, const J &active,
                             const Path &registry, const std::string &registry_pin, bool batch) {
  check(!member.isMember("current_contract_import"),
        "Current-contract approval requires composed-parent evidence verification");
  const auto target = member["binding_id"].asString();
  J selected;
  const auto &rows = active.isMember("active_dispositions") ? active["active_dispositions"]
                                                            : active["active_bindings"];
  for (const auto &row : rows) {
    if (row["binding"]["key"]["binding_id"].asString() != target)
      continue;
    check(selected.isNull() && row.get("source_disposition", row["disposition"]) == current_scope &&
              (!row.isMember("verdict") || row["verdict"] == "detached-evidence-only"),
          "Staged import requires unique current-parent detached evidence: " + target);
    selected = row;
  }
  const auto &evidence = selected["evidence"];
  check(evidence.isObject() && !evidence.isMember("domain_sha256") && !evidence.isMember("selector") &&
            !evidence.isMember("record_scope") && !evidence.isMember("alias_of"),
        "Unsupported selector or restricted evidence for staged import: " + target);
  const auto original = project_file(runs, evidence["manifest"].asString()).parent_path();
  const auto source = load(original / "source.json");
  if (member.isMember("qualification_batch")) {
    const auto &profile = registrations["qualification_batches"][member["qualification_batch"].asString()];
    const auto &rules = profile["rules"];
    check(rules.isArray() && std::count(rules.begin(), rules.end(), J(target)) == 1 &&
              source["source_id"] == profile["source"] && source["probe_schema"] == profile["probe_schema"],
          "Detached binding differs from approved import profile: " + target);
  } else if (member.isMember("retained_source")) {
    const auto &registered = registrations["sources"];
    const auto matches = std::count_if(registered.begin(), registered.end(), [&](const auto &row) {
      const auto &symbols = row["symbols"];
      return row["id"] == member["retained_source"] && row["id"] == source["source_id"] &&
             row["approval"] == "local-pilot" && symbols.isArray() &&
             std::count(symbols.begin(), symbols.end(), source["binding"]["call"]) == 1;
    });
    check(matches == 1, "Detached binding differs from approved retained symbol: " + target);
  } else {
    const auto job = retained_binding_job(registry, target, registry_pin);
    check(job["route"] == "direct" && job["source"] == source["source_id"],
          "Detached binding lacks an approved direct job: " + target);
    for (const auto *key : {"target", "route", "source", "callable", "tests"})
      check(source["job"][key] == job[key], "Detached source job differs in " + std::string(key) + ": " + target);
  }
  return {original, evidence, batch ? retained_import_path(selected["binding"]) : retained_import_archive,
          selected["binding"]};
}
} // namespace

Path prepare_qualified_batch(const Path &package, const std::string &pin,
                             const Path &regular, const Path &registry,
                             const std::string &registry_pin, const std::string &selection) {
  const auto registry_bytes = bytes(registry);
  check(sha(registry_bytes) == registry_pin, "Qualified batch review registry changed");
  const auto registrations = parse(registry_bytes);
  const auto &batches = registrations["qualified_review_batches"];
  const auto members = reviewed_import_members(batches, selection);
  const auto &selection_record = batches[selection];
  const auto profile = selection_record.isObject() ? selection_record["evidence_profile"] : J{};
  check(profile.isNull() || profile == "xml-xpath/1", "Unknown qualified batch evidence profile");
  const bool xpath = profile == "xml-xpath/1";
  const auto review = review_staged_bindings(package, pin, registry, registry_pin, regular);
  const auto ledger = load(review);
  check(ledger.isMember("qualified_projections"), "Qualified batch requires a reconciled opt-in stage");
  const auto schema = load(package / "contract.schema.json");
  const auto bundle = package / "bundle";
  const auto definitions = load(bundle / "providers/contracts.json");
  const auto &raw_rows = definitions["providers"];
  const auto parameters = xpath ? object({{"xpath", "text"}}) : object();
  const auto work = fresh_run("v5-qualified-batch-review"), out = work / "receipt.json";
  J runtime, writer;
  std::string runtime_info_pin;
  if (xpath) {
    const auto runtime_job = retained_binding_job(registry, selection_record["runtime_job"].asString(), registry_pin);
    const auto writer_job = retained_binding_job(registry, selection_record["writer_scope_job"].asString(), registry_pin);
    runtime = runtime_job["runtime"];
    check(runtime_job["route"] == "direct" && writer_job["route"] == "direct" &&
              runtime.isObject() && writer_job["writer"].isObject(),
          "XPath review requires an approved runtime and companion writer scope");
    const auto info = verified_runtime_package(work, runtime);
    check(info.find("\npkgver = " + runtime["pkgver"].asString() + "\n") != std::string::npos &&
              info.find("\nlicense = " + runtime["license"].asString() + "\n") != std::string::npos,
          "XPath review runtime metadata differs from the signed package");
    runtime_info_pin = sha(info);
    const auto regular_pin = load(package / retained_import_record)["parent_sha256"].asString();
    writer = review_scoped_json_writer(regular, regular_pin, writer_job["writer"]);
  }
  auto candidates = array();
  std::set<std::string> selected;
  for (const auto &member : members) {
    const auto input = reviewed_input(member, registrations, ledger, registry, registry_pin, true);
    const auto &key = input.binding["key"];
    const auto name = key["binding_id"].asString();
    check(selected.insert(name).second, "Duplicate qualified batch member: " + name);
    const auto proof = load(input.archive / "source.json");
    const auto &raw = proof["binding"];
    const auto contract = load(input.archive / "contract.json");
    validate(contract, schema);
    const auto &iface = contract["interface"], &source = contract["source"];
    const auto source_pin = digest(input.archive / "sources.json");
    const auto original = approved_source_entry(load(input.archive / "sources.json"), source["id"]);
    const auto approval = approved_source_entry(registrations, source["id"]);
    check(approval == original && source["source_registry_sha256"].asString() == source_pin &&
              source["revision"] == original["revision"] && source["archive_sha256"] == original["sha256"] &&
              proof["source_id"] == source["id"],
          "Qualified batch source approval differs from its evidence: " + name);
    check(std::count(raw_rows.begin(), raw_rows.end(), raw) == 1 &&
              raw["effect"].isString() && raw["effect"] == contract["capability_id"] &&
              !raw.isMember("when") && iface["parameters"] == parameters && iface["structural_input"] == key["from"] &&
              iface["structural_output"] == key["to"] && iface["callable"] == input.binding["call"] &&
              contract["provider_id"] == key["component_id"] &&
              source["implementation_sha256"] == input.binding["header_sha256"],
          "Qualified batch member differs from the approved exact binding: " + name);
    auto candidate = object({{"binding", input.binding}, {"evidence", input.evidence},
        {"source_registry_sha256", source_pin}, {"preconditions", contract["claims"]["preconditions"]}});
    J ordinary;
    if (xpath) {
      check(member.size() == 2 && member.isMember("result_scope") &&
                raw["args"] == array({"xpath"}) && definitions["outcomes"][name]["parameters"] == parameters &&
                key["from"] == "in:application/xml" && key["to"] == "strings" &&
                contract["claims"]["preconditions"]["status"] == "declared" &&
                source["header"] == "providers/structure.hpp",
            "XPath selector differs from its declared ABI and input scope: " + name);
      ordinary = review_xpath_matrix(bundle, input.archive, work / name, input.binding, raw, member,
                                     approval, runtime, runtime_info_pin, writer);
      candidate["selector_abi"] = object({{"raw_args", raw["args"]}, {"parameters", iface["parameters"]}});
    } else {
      check(raw["args"].isNull() || raw["args"] == array(), "Qualified batch requires empty raw arguments: " + name);
      const auto staged = load(input.archive / "integration.json")["staged"];
      check(staged["chain"].isArray() && std::count(staged["chain"].begin(), staged["chain"].end(), J(name)) == 1 &&
                staged["cases"].isArray() && !staged["cases"].empty() &&
                !staged["program_sha256"].asString().empty(),
            "Qualified batch lacks a pinned ordinary replay: " + name);
      ordinary = object({{"chain", staged["chain"]}, {"program_sha256", staged["program_sha256"]},
                         {"case_count", staged["cases"].size()}});
    }
    auto companions = array();
    for (const auto &step : ordinary["chain"]) {
      if (step == key["binding_id"])
        continue;
      const auto &dispositions = ledger["active_dispositions"];
      const auto match = std::find_if(dispositions.begin(), dispositions.end(), [&](const auto &row) {
        return row["binding"]["key"]["binding_id"] == step;
      });
      check(match != dispositions.end(), "Ordinary replay companion is absent from the active ledger");
      companions.append(object({{"binding", (*match)["binding"]["key"]}, {"verdict", (*match)["verdict"]},
                                {"evidence", (*match)["evidence"]}}));
    }
    ordinary["companions"] = companions;
    candidate["ordinary"] = ordinary;
    candidates.append(candidate);
  }
  auto receipt = object({{"schema", "unllm.qualified-batch-review/1"},
      {"selection", selection}, {"package_sha256", pin}, {"registry_sha256", registry_pin},
      {"combined_review_sha256", digest(review)}, {"candidates", candidates},
      {"scope", "Verified detached evidence ready for exact-binding staging review. "
                "Companion bindings carry their existing dispositions."}, {"activation_performed", false}});
  if (xpath) {
    receipt["evidence_profile"] = profile;
    receipt["admission"] = "review-only";
    receipt["runtime_sha256"] = runtime["sha256"];
    receipt["writer_scope"] = writer;
    receipt["scope"] = "Review-only evidence. Selector admission requires a consumer gate. "
                       "Runtime refusals and successful boundary observations do not discharge input obligations.";
  }
  write(work / ".receipt.json", receipt);
  fs::rename(work / ".receipt.json", out);
  return out;
}

namespace {
struct ReviewedImportPreparation {
  std::vector<ReviewedInput> inputs;
  J receipt;
};

J composed_import_decision(const J &batches, const std::string &selection,
                           const std::string &scope_pin) {
  auto matches = array();
  J decision;
  for (const auto &batch : batches.getMemberNames()) {
    const auto &record = batches[batch];
    const auto &members = record.isArray() ? record : record["members"];
    for (const auto &member : members) {
      if (member["binding_id"] != selection || !member.isMember("current_contract_import"))
        continue;
      const auto &grant = member["current_contract_import"];
      check(grant.isObject() && grant.size() == 2 && grant["request_sha256"].isString() &&
            (grant["decision"] == "approved" || grant["decision"] == "declined"),
            "Malformed current-contract decision in reviewed import batch: " + batch);
      if (grant["request_sha256"] != scope_pin)
        continue;
      check(decision.isNull() || decision == grant["decision"],
            "Conflicting current-contract decisions for this exact scope");
      decision = grant["decision"];
      matches.append(batch);
    }
  }
  return object({{"status",decision.isNull() ? J("missing") : decision},{"matched_batches",matches},
                 {"registry_section","reviewed_import_batches"}});
}

J prepare_composed_import(const Path &parent, const std::string &pin, const J &manifest,
                          const Path &registry, const J &registrations, const std::string &registry_pin,
                          const std::string &selection, bool batch, const CurrentContractImportReview &review) {
  check(!batch && !review.file.empty() && review.verify_numeric,
        "Composed retained import requires a single binding and a pinned current-contract review");
  const auto trusted = v5_root() / "sources.json";
  check(fs::canonical(registry) == trusted && !fs::is_symlink(trusted),
        "Composed retained import requires the trusted source admission registry");
  check(registrations["schema"] == "unllm.source-registry/1" &&
        registrations["reviewed_import_batches"].isObject(),"Invalid retained import registry");
  const auto verified = verify_current_run_relation_evidence(review.file,review.pin,parent,pin,selection,*review.verify_numeric);
  // This verification reconstructs the reviewed siblings. The legacy migration ledger is tied
  // to its original path and bundle and cannot be rebased to a composed catalog.
  const auto &files = manifest["files"];
  constexpr auto composition = "evidence/reviewed-siblings/composition.json";
  const auto coverage = load(parent / "coverage.json")["exact_binding_scope"];
  const auto &binding = verified["selection"]["identity"];
  const auto &ports = verified["proposed_ports"];
  const auto &relation = verified["observation"];
  const auto scope = object({{"schema","unllm.current-contract-import-scope/1"},
      {"permission","isolated_exact_binding_import"},{"parent_sha256",pin},{"composition_sha256",files[composition]},
      {"goal_sha256",verified["goal"]["sha256"]},{"gap_id",verified["gap_id"]},
      {"current_review_sha256",review.pin},{"binding",binding},
      {"observation_sha256",compact_hash(relation)},{"ordered_ports_sha256",compact_hash(ports)}});
  const auto scope_pin = compact_hash(scope);
  auto authority = composed_import_decision(registrations["reviewed_import_batches"],selection,scope_pin);
  authority["registry"] = object({{"path",trusted.string()},{"sha256",registry_pin}});
  const auto approval = authority["status"].asString();
  const auto disposition = approval == "missing" ? "pending_exact_import_approval" :
      approval == "declined" ? "exact_import_declined" : "exact_scope_approved";
  return object({{"schema","unllm.retained-import-preflight/1"},{"disposition",disposition},
      {"catalog",verified["catalog"]},
      {"parent_verification",object({{"kind","reviewed-sibling-catalog"},{"proof",composition},
          {"composition_sha256",files[composition]},{"coverage",coverage},
          {"qualified_bindings_sha256",files[qualified_records]},
          {"semantic_ports_sha256",files["semantic-ports.json"]},
          {"conditional_view",manifest["interfaces"]["conditional_bindings"]},
          {"conditional_document_sha256",files["conditional-bindings.json"]}})},
      {"current_review",object({{"path",review.file.string()},{"sha256",review.pin}})},
      {"goal",verified["goal"]},{"producer_handoff",verified["producer_handoff"]},
      {"observed_relation",relation},{"current_ports",verified["current_ports"]},{"proposed_ports",ports},
      {"original_postcondition_evidence",verified["contract"]["claims"]["postconditions"]["evidence"]},
      {"requested_scope",scope},{"requested_scope_sha256",scope_pin},{"authority",authority},
      {"selected_bindings",array()},{"provider_invocations",0},{"qualification_jobs",0},
      {"reserved",false},{"generations_allocated",0},{"staged",false},{"activated",false}});
}

ReviewedImportPreparation prepare_reviewed_import(const Path &parent, const std::string &pin,
    const Path &registry, const std::string &registry_pin, const std::string &selection, bool batch,
    const CurrentContractImportReview &review) {
  const auto registry_bytes = bytes(registry);
  check(sha(registry_bytes) == registry_pin, "Reviewed binding registry pin mismatch");
  const auto registrations = parse(registry_bytes);
  const auto source = bytes(parent / "manifest.json");
  check(sha(source) == pin,"Retained import parent manifest pin differs");
  const auto manifest = parse(source);
  if (manifest["files"].isMember("evidence/reviewed-siblings/composition.json"))
    return {{},prepare_composed_import(parent,pin,manifest,registry,registrations,registry_pin,selection,batch,review)};
  check(review.file.empty(),"Current-contract review is outside the composed retained import route");
  const auto members = batch ? reviewed_import_members(registrations["reviewed_import_batches"], selection)
                             : array({object({{"binding_id", selection}, {"qualification_batch", "text-trim"}})});
  check(members.isArray() && !members.empty(), "Unknown reviewed import batch: " + selection);
  const auto active = reconcile_active_bindings(parent, pin, registry, registry_pin);
  std::vector<ReviewedInput> inputs;
  auto proved = array();
  std::set<std::string> ids;
  for (const auto &member : members) {
    check(member["binding_id"].isString() && ids.insert(member["binding_id"].asString()).second,
          "Missing or duplicate reviewed import binding");
    inputs.push_back(reviewed_input(member, registrations, active, registry, registry_pin, batch));
    proved.append(object({{"binding",inputs.back().binding},{"evidence",inputs.back().evidence}}));
  }
  return {std::move(inputs),object({{"schema","unllm.retained-import-preflight/1"},
      {"disposition","verified_legacy_import_inputs"},{"parent_sha256",pin},{"registry_sha256",registry_pin},
      {"reviewed_inputs",proved},{"provider_invocations",0},{"reserved",false},{"generations_allocated",0}})};
}
} // namespace

J preflight_reviewed_bindings(const Path &parent, const std::string &pin, const Path &registry,
                             const std::string &registry_pin, const std::string &selection, bool batch,
                             const CurrentContractImportReview &review) {
  return prepare_reviewed_import(parent,pin,registry,registry_pin,selection,batch,review).receipt;
}

Path stage_reviewed_bindings(const Path &parent, const std::string &pin,
                             const Path &registry, const std::string &registry_pin,
                             const std::string &selection, bool batch,
                             const CurrentContractImportReview &review) {
  const auto prepared = prepare_reviewed_import(parent,pin,registry,registry_pin,selection,batch,review);
  if (prepared.receipt.isMember("requested_scope")) {
    const auto decision = prepared.receipt["authority"]["status"].asString();
    check(decision == "approved","Composed retained import requires an approved exact decision: " +
          prepared.receipt["requested_scope_sha256"].asString() + " (" + decision + ")");
    throw std::runtime_error("Composed retained import needs its exact projection publisher after approval");
  }

  const auto work = fresh_run("v5-queue"), stage = work / "stage", package = stage / ".package";
  fs::create_directory(stage);
  fs::copy(parent, package, fs::copy_options::recursive);
  fs::copy_file(parent / "manifest.json", package / retained_import_manifest);
  auto manifest = load(parent / "manifest.json");
  auto contracts = load(package / "contracts.json");
  auto ports = load(package / "semantic-ports.json");
  auto coverage = load(package / "coverage.json");
  auto records = array();
  for (const auto &input : prepared.inputs) {
    const auto destination = package / input.destination;
    fs::create_directories(destination.parent_path());
    fs::copy(input.archive, destination, fs::copy_options::recursive);
    auto imported = describe_retained_import(package, pin, input.evidence["manifest_sha256"].asString(),
                                             input.destination);
    check(imported.record["original_contract_sha256"] == input.evidence["contract_sha256"],
          "Imported contract differs from reviewed active evidence");
    if (batch)
      imported.record["archive"] = input.destination;
    records.append(imported.record);
    contracts.append(imported.contract);
    for (const auto &port : imported.ports)
      ports.append(port);
    auto &family = coverage["families"][imported.contract["primary_family"].asString()];
    check(family.isObject(), "Imported capability has no established counting family");
    family["staged_capabilities"].append(imported.contract["capability_id"]);
    family["tested_typed_programs"] = family["tested_typed_programs"].asUInt() + 1;
  }
  write(package / retained_import_record,
        batch ? object({{"schema", retained_import_interface(true)["version"]},
                        {"parent_sha256", pin}, {"imports", records}}) : records[0u]);
  write(package / "contracts.json", contracts);
  write(package / "semantic-ports.json", ports);
  coverage["retained_import_evidence"] = retained_import_record;
  write(package / "coverage.json", coverage);
  rebuild_review_projections(package, work / "projection-reader");

  manifest["interfaces"]["retained_binding_import"] = retained_import_interface(batch);
  fs::remove(package / "manifest.json");
  manifest["files"] = tree_hashes(package);
  write(package / "manifest.json", manifest);
  const auto verified = review_staged_bindings(package, digest(package / "manifest.json"),
                                               registry, registry_pin, parent);
  fs::copy_file(verified, work / "review.json");
  run({"sync", "-f", package});
  const auto published = stage / "package";
  fs::rename(package, published);
  return published / "manifest.json";
}

Path stage_qualified_archives(const Path &parent, const std::string &pin,
                             const Path &regular, const Path &registry,
                             const std::string &registry_pin) {
  verify(parent, pin);
  const auto parent_manifest = load(parent / "manifest.json");
  check(parent_manifest["interfaces"]["retained_binding_import"] == retained_import_interface(true) &&
            !parent_manifest["interfaces"].isMember("qualified_bindings"),
        "Qualified archives require a cumulative compatibility stage");
  const auto inherited = load(parent / retained_import_record);
  const auto regular_pin = inherited["parent_sha256"].asString();
  const auto active = reconcile_active_bindings(regular, regular_pin, registry, registry_pin);
  const auto registry_bytes = bytes(registry);
  check(sha(registry_bytes) == registry_pin, "Qualified view review registry changed");
  const auto approval = approved_source_entry(parse(registry_bytes), J("retained-zip-member-names"));
  const auto &runtime = approval["runtime"]["files"];
  check(runtime.isObject() && !runtime.empty(), "Archive approval lacks runtime pins");
  for (const auto &member : runtime.getMemberNames())
    check(digest(project_file("/", member)) == runtime[member].asString(),
          "Installed archive runtime differs from reviewed source: " + member);

  const auto work = fresh_run("v5-queue"), stage = work / "stage", package = stage / ".package";
  fs::create_directory(stage);
  fs::copy(parent, package, fs::copy_options::recursive);
  fs::copy_file(parent / "manifest.json", package / qualified_parent);
  fs::copy_file(parent / "contracts.sqlite", package / qualified_prior_db);
  save(package / qualified_registry, registry_bytes);
  auto records = array();
  for (const auto &name : qualified_archives) {
    J selected;
    for (const auto &row : active["active_bindings"]) {
      if (row["binding"]["key"]["binding_id"].asString() != name)
        continue;
      check(selected.isNull() && row["disposition"] == current_scope,
            "Archive binding requires unique current-parent detached evidence: " + name);
      selected = row;
    }
    check(!selected.isNull(), "Missing reviewed archive binding: " + name);
    const auto &binding = selected["binding"], &scope = selected["evidence"];
    const auto original = project_file(runs, scope["manifest"].asString()).parent_path();
    const auto destination = package / retained_import_path(binding);
    fs::copy(original, destination, fs::copy_options::recursive);
    const auto entry = qualified_binding_entry(package, binding, regular_pin);
    check(entry["manifest_sha256"] == scope["manifest_sha256"] &&
              entry["binding"]["contract_sha256"] == scope["contract_sha256"],
          "Archive stage differs from reviewed active evidence: " + name);
    records.append(entry);
  }
  const auto projections = build_qualified_projections(package, work,
      object({{"schema", qualified_binding_interface()["version"]}, {"records", records}}));
  auto manifest = parent_manifest;
  manifest["interfaces"]["qualified_bindings"] = qualified_binding_interface();
  manifest["interfaces"]["category_coverage"] = qualified_category_interface();
  manifest["interfaces"]["category_discovery"] = category_discovery_interface();
  fs::remove(package / "manifest.json");
  manifest["files"] = tree_hashes(package);
  write(package / "manifest.json", manifest);
  const auto candidate_pin = digest(package / "manifest.json");
  verify(package, candidate_pin);
  write(work / "qualified-review.json",
        object({{"schema", "unllm.qualified-binding-stage-review/1"},
                {"package_sha256", candidate_pin}, {"compatibility_parent_sha256", pin},
                {"regular_parent_sha256", regular_pin}, {"projections", projections},
                {"records_sha256", digest(package / qualified_records)}, {"records", records},
                {"category_discovery", review_category_discovery(package, work)},
                {"production_activation", false}}));
  run({"sync", "-f", package});
  fs::rename(package, stage / "package");
  return stage / "package/manifest.json";
}

Path stage_qualified_batch(const Path &parent, const std::string &pin,
                           const Path &regular, const Path &registry,
                           const std::string &registry_pin, const std::string &selection) {
  const auto registry_bytes = bytes(registry);
  check(sha(registry_bytes) == registry_pin, "Qualified view review registry changed");
  const auto registrations = parse(registry_bytes);
  const auto &selection_record = registrations["qualified_review_batches"][selection];
  check(!selection_record.isObject() || !selection_record.isMember("evidence_profile"),
        "Qualified batch evidence profile requires separate selector admission review");
  const auto prepared = prepare_qualified_batch(parent, pin, regular, registry, registry_pin, selection);
  const auto review = load(prepared);
  const auto regular_pin = load(parent / retained_import_record)["parent_sha256"].asString();
  auto document = load(parent / qualified_records);
  if (!document.isMember("review_batches"))
    document["review_batches"] = array();
  document["review_batches"].append(selection);

  const auto work = fresh_run("v5-queue"), stage = work / "stage", package = stage / ".package";
  fs::create_directory(stage);
  fs::copy(parent, package, fs::copy_options::recursive);
  fs::copy_file(package / qualified_prior_db, package / "contracts.sqlite", fs::copy_options::overwrite_existing);
  const auto view = qualified_binding_interface();
  for (const auto *field : {"lexical_pack", "facts", "rules"})
    fs::remove_all(project_file(package, view[field].asString()));
  const auto categories = category_discovery_interface();
  for (const auto *field : {"lexical_pack", "facts", "rules"})
    fs::remove_all(package / categories[field].asString());
  save(package / qualified_registry, registry_bytes);
  for (const auto &candidate : review["candidates"]) {
    const auto &binding = candidate["binding"], &evidence = candidate["evidence"];
    const auto original = project_file(runs, evidence["manifest"].asString()).parent_path();
    const auto destination = package / retained_import_path(binding);
    check(!fs::exists(destination), "Qualified binding evidence already exists");
    fs::copy(original, destination, fs::copy_options::recursive);
    const auto entry = qualified_binding_entry(package, binding, regular_pin);
    check(entry["manifest_sha256"] == evidence["manifest_sha256"] &&
              entry["binding"]["contract_sha256"] == evidence["contract_sha256"],
          "Qualified stage differs from the reviewed candidate");
    document["records"].append(entry);
  }
  build_qualified_projections(package, work, document);
  auto manifest = load(parent / "manifest.json");
  manifest["interfaces"]["category_coverage"] = qualified_category_interface();
  manifest["interfaces"]["category_discovery"] = categories;
  fs::remove(package / "manifest.json");
  manifest["files"] = tree_hashes(package);
  write(package / "manifest.json", manifest);
  const auto candidate_pin = digest(package / "manifest.json");
  const auto verified = review_staged_bindings(package, candidate_pin, registry, registry_pin, regular);
  fs::copy_file(verified, work / "qualified-review.json");
  write(work / "batch-stage.json",
        object({{"schema", "unllm.qualified-batch-stage/1"}, {"selection", selection},
                {"parent_sha256", pin}, {"package_sha256", candidate_pin},
                {"prepare_sha256", digest(prepared)}, {"review_sha256", digest(verified)},
                {"production_activation", false}}));
  run({"sync", "-f", package});
  fs::rename(package, stage / "package");
  return stage / "package/manifest.json";
}

namespace {
J active_cohort(const J &review) {
  auto remaining = array(), projected = array();
  for (const auto &row : review["active_dispositions"]) {
    const auto &verdict = row["verdict"];
    if (verdict == "detached-evidence-only" || verdict == "earlier-parent-evidence" ||
        verdict == "pending-qualification")
      remaining.append(row);
    else {
      check(verdict == "regular-stage-active" || verdict == "imported-active" || verdict == "qualified-opt-in",
            "Unknown active cohort disposition");
      projected.append(row["binding"]);
    }
  }
  return object({{"schema", "unllm.h1b-active-cohort/1"}, {"catalog_sha256", review["package_sha256"]},
      {"registry_sha256", review["registry_sha256"]}, {"total_active", review["active_dispositions"].size()},
      {"remaining", remaining}, {"already_projected", projected}});
}

std::string automatic_exclusion(const J &row, const J &raw) {
  const auto &verdict = row["verdict"], &evidence = row["evidence"];
  if (verdict == "pending-qualification")
    return "qualification_evidence_missing";
  if (verdict == "earlier-parent-evidence")
    return "current_parent_evidence_missing";
  for (const auto &[field, reason] : {std::pair{"alias_of", "alias_requires_scoped_intake"},
           {"record_scope", "record_scope_requires_scoped_intake"},
           {"selector", "selector_requires_scoped_intake"},
           {"domain_sha256", "domain_requires_scoped_intake"}})
    if (evidence.isMember(field))
      return reason;
  if (raw["effect"].isNull())
    return "structural_binding_requires_intake";
  if (raw.isMember("when"))
    return "conditional_binding_requires_intake";
  if (!raw["args"].isNull() && raw["args"] != array())
    return "typed_parameters_require_intake";
  return {};
}
} // namespace

J verified_active_cohort(const Path &package, const std::string &pin,
                         const Path &regular, const Path &inventory,
                         const std::string &inventory_pin, const Path &registry,
                         const std::string &registry_pin) {
  const auto frozen = bytes(inventory), registry_bytes = bytes(registry);
  check(sha(frozen) == inventory_pin && sha(registry_bytes) == registry_pin, "H1b dispatch input pin mismatch");
  const auto cohort = parse(frozen);
  const auto review_file = review_staged_bindings(package, pin, registry, registry_pin, regular);
  const auto review = load(review_file);
  check(dump(cohort) == dump(active_cohort(review)), "H1b dispatch cohort differs from the exact active review");
  check(review.isMember("qualified_projections"), "H1b dispatch requires an existing exact binding view");
  return object({{"cohort", cohort}, {"review_sha256", digest(review_file)}});
}

Path dispatch_active_inventory(const Path &package, const std::string &pin,
                               const Path &regular, const Path &inventory,
                               const std::string &inventory_pin, const Path &registry,
                               const std::string &registry_pin) {
  const auto input = verified_active_cohort(package, pin, regular, inventory, inventory_pin, registry, registry_pin);
  const auto &cohort = input["cohort"];
  const auto registry_bytes = bytes(registry);
  check(sha(registry_bytes) == registry_pin, "H1b dispatch registry changed");
  const auto regular_pin = load(package / retained_import_record)["parent_sha256"].asString();
  const auto definitions = load(package / "bundle/providers/contracts.json");
  std::map<std::string, J> raw_rows;
  for (const auto &row : definitions["providers"])
    check(raw_rows.emplace(compact_hash(row), row).second, "Duplicate raw binding digest");

  auto results = array(), members = array();
  unsigned set_aside = 0, intervention = 0;
  auto reasons = object();
  for (const auto &row : cohort["remaining"]) {
    const auto &binding = row["binding"], &evidence = row["evidence"];
    const auto &raw = raw_rows.at(binding["binding_sha256"].asString());
    const auto name = raw["id"].asString();
    auto reason = automatic_exclusion(row, raw);
    auto result = object({{"binding", binding}, {"ledger_revision", row["ledger_revision"]},
                           {"prior_disposition", row["verdict"]}, {"inherited_evidence", evidence},
                           {"fresh_per_binding_edits", 0}});
    if (!reason.empty()) {
      result["outcome"] = "set-aside";
      ++set_aside;
    } else {
      try {
        const auto archive = project_file(runs, evidence["manifest"].asString()).parent_path();
        const auto source = load(archive / "source.json");
        result["inherited_job_fixture"] = source["job"]["tests"];
        if (!source["job"].isObject()) {
          reason = "archived_direct_job_missing";
          result["diagnostic"] = "The detached source receipt needs an independently verified direct-job lineage.";
        } else {
          const auto entry = verify_qualified_binding_evidence(package, archive, registry, binding, regular_pin);
          check(entry["manifest_sha256"] == evidence["manifest_sha256"] &&
                    entry["binding"]["contract_sha256"] == evidence["contract_sha256"],
                "Qualified archive differs from the active cohort pin: " + name);
        }
      } catch (const std::exception &error) {
        reason = "qualified_evidence_rejected";
        result["diagnostic"] = error.what();
      }
      if (reason.empty()) {
        result["outcome"] = "ready";
        members.append(object({{"binding_id", name}}));
      } else {
        result["outcome"] = "intervention-required";
        ++intervention;
      }
    }
    if (!reason.empty()) {
      result["reason"] = reason;
      reasons[reason] = reasons[reason].asUInt() + 1;
    }
    results.append(result);
  }

  const auto work = fresh_run("v5-h1b-inventory-dispatch");
  const auto selection = "inventory-dispatch-" + inventory_pin;
  auto receipt = object({{"schema", "unllm.h1b-active-dispatch/1"}, {"inventory_sha256", inventory_pin},
      {"package_sha256", pin}, {"regular_parent_sha256", regular_pin}, {"registry_sha256", registry_pin},
      {"review_sha256", input["review_sha256"]}, {"results", results}, {"reasons", reasons},
      {"effort", object({{"fresh_per_binding_edits", 0},
                          {"historical_asset_authoring", "inherited, effort unmeasured"},
                          {"shared_setup", "native dispatch policy and one launch over the frozen cohort"}})},
      {"production_activation", false}});
  write(work / "dispatch-plan.json", receipt);
  J stage;
  unsigned staged = 0;
  if (!members.empty()) {
    auto generated = parse(registry_bytes);
    check(!generated["qualified_review_batches"].isMember(selection), "Generated selection already exists");
    generated["qualified_review_batches"][selection] = members;
    const auto generated_path = work / "generated-registry.json";
    write(generated_path, generated);
    const auto generated_pin = digest(generated_path);
    try {
      const auto out = stage_qualified_batch(package, pin, regular, generated_path, generated_pin, selection);
      stage = object({{"manifest", out.lexically_relative(runs).generic_string()}, {"manifest_sha256", digest(out)}});
      staged = members.size();
    } catch (const std::exception &error) {
      receipt["stage_failure"] = object({{"step", "stage_qualified_batch"}, {"diagnostic", error.what()}});
    }
    receipt["generated_selection"] = selection;
    receipt["generated_registry_sha256"] = generated_pin;
  }
  for (auto &row : receipt["results"])
    if (row["outcome"] == "ready")
      row["outcome"] = stage.isNull() ? "stage-blocked" : "staged";
  receipt["stage"] = stage;
  receipt["totals"] = object({{"remaining", results.size()}, {"staged", staged},
      {"staged_with_no_fresh_per_binding_edits", staged}, {"staged_using_inherited_evidence", staged},
      {"staged_without_inherited_evidence", 0}, {"automatic_set_asides", set_aside},
      {"intervention_required", intervention}, {"blocked_during_stage", members.size() - staged}});
  const auto temporary = work / ".receipt.json", out = work / "receipt.json";
  write(temporary, receipt);
  fs::rename(temporary, out);
  return out;
}
} // namespace v5
