#include "migration_reports.hpp"
#include "pilot.hpp"
#include <algorithm>

namespace v5 {
namespace {
J pinned_document(const Path &file, const std::string &pin) {
  check(fs::is_regular_file(file) && fs::file_size(file) <= 4 * 1024 * 1024,
        "File value admission expected a bounded document");
  const auto contents = bytes(file);
  check(sha(contents) == pin, "File value admission document pin mismatch");
  return parse(contents);
}

bool has_edge(const J &rows, const J &edge) {
  check(rows.isArray(), "File value duplicate screen expected a provider table");
  return std::any_of(rows.begin(), rows.end(), [&](const J &row) {
    return row["from"] == edge["from"] && row["to"] == edge["to"];
  });
}

J fresh_screening(const Path &package, const std::string &pin, const Path &inventory,
    const std::string &inventory_pin, const Path &registry, const std::string &registry_pin,
    const Path &input, const J &manifest) {
  check(manifest["status"] == "blocked_no_scope_approved_candidate" &&
            manifest["ready_candidates"] == array() &&
            manifest["screened_candidates"].isArray() && !manifest["screened_candidates"].empty(),
        "Fresh screening cannot introduce execution-ready candidates");
  const auto &inputs = manifest["inputs"];
  const auto &source_registry = inputs["source_registry"];
  check(source_registry["root"] == "brick-miner-git" && source_registry["path"] == "v5/sources.json" &&
            source_registry["sha256"] == registry_pin &&
            inputs["frozen_inventory"]["sha256"] == inventory_pin &&
            inputs["reviewed_successor_manifest"]["sha256"] == pin,
        "Fresh screening differs from its pinned registry, inventory or catalog");
  check(digest(inventory) == inventory_pin, "Fresh screening inventory pin differs");
  const auto registrations = pinned_document(registry, registry_pin);
  check(registrations["schema"] == "unllm.source-registry/1", "Unsupported fresh source registry");
  verify(package, pin);

  std::map<std::string, Path> paths;
  auto pins = object();
  for (const auto &key : inputs.getMemberNames()) {
    const auto &ref = inputs[key];
    if (key != "source_registry") {
      check(ref["root"] == "corpus", "Fresh source reference has an unsupported root");
      const auto file = project_file(volume / "unllm", ref["path"].asString());
      check(fs::is_regular_file(file) && digest(file) == ref["sha256"].asString(),
            "Fresh source input pin differs: " + key);
      paths.emplace(key, file);
    }
    pins[key] = ref["sha256"];
  }
  for (const auto *key : {"coverage", "registry"}) {
    const auto &audit = manifest["audit"][key];
    const auto file = project_file(input.parent_path(), audit["path"].asString());
    check(fs::is_regular_file(file) && digest(file) == audit["sha256"].asString(),
          "Fresh source screening audit pin differs");
    pins[std::string(key) + "_audit"] = audit["sha256"];
  }
  auto task = pinned_document(paths.at("admitted_goal"), pins["admitted_goal"].asString());
  const auto gap = pinned_document(paths.at("gap_receipt"), pins["gap_receipt"].asString());
  J admission;
  check(task.removeMember("admission", &admission), "Fresh screening goal lacks admission");
  const auto &goal_ref = inputs["admitted_goal"], &gap_ref = inputs["gap_receipt"];
  check(gap["schema"] == "unllm.capability-gap/1" && task["version"] == "unllm.semantic-task/1" &&
            goal_ref["canonical_task_sha256"] == compact_hash(task) && gap["mining_authorized"] == false &&
            gap_ref["mining_authorized"] == false && gap["diagnosis"]["route"] == "catalog_review" &&
            gap["diagnosis"]["complete_within_scope"] == true && gap["catalog_sha256"] == gap_ref["catalog_sha256"] &&
            gap["gap_id"] == gap_ref["gap_id"] && gap["diagnosis"]["kind"] == gap_ref["diagnosis"] &&
            gap["diagnosis"]["scope"] == gap_ref["scope"] && gap["typed_task"] == task &&
            admission["goal_id"] == gap["goal_id"] && admission["goal_id"] == goal_ref["goal_id"] &&
            admission["kind"] == goal_ref["admission_kind"] &&
            admission["obligation_ids"] == gap["obligation_ids"] && admission["obligation_ids"] == goal_ref["obligations"] &&
            gap["gap_id"] == compact_hash(object({{"goal_id", gap["goal_id"]},
                {"obligation_ids", gap["obligation_ids"]}, {"typed_task", task}})),
        "Fresh screening differs from the admitted goal or attempts to extend its authority");
  const auto reviewed_path = package / "bundle/providers/contracts.json";
  check(digest(reviewed_path) == pins["reviewed_successor_providers"].asString(),
        "Fresh duplicate screen pin differs from the supplied catalog");
  const auto active = pinned_document(paths.at("active_provider_table"), pins["active_provider_table"].asString());
  const auto reviewed = pinned_document(reviewed_path, pins["reviewed_successor_providers"].asString());
  const auto &missing = manifest["audit"]["exact_missing_edges"];
  const std::set<std::pair<std::string, std::string>> expected_edges{
      {"in:" + task["input_type"].asString(), task["input"]["port"].asString()},
      {task["input"]["port"].asString(), task["output"]["port"].asString()}};
  check(missing.isArray() && missing.size() == expected_edges.size(),
        "Fresh screening must account for each scoped edge of the admitted task");
  auto unresolved = expected_edges;
  for (const auto &edge : missing)
    check(unresolved.erase({edge["from"].asString(), edge["to"].asString()}) == 1 &&
              !has_edge(active["providers"], edge) && !has_edge(reviewed["providers"], edge),
          "A screened edge differs from the admitted task or already exists in a pinned catalog");

  auto results = array();
  std::set<std::string> seen;
  for (const auto &candidate : manifest["screened_candidates"]) {
    const auto id = candidate["id"].asString();
    const auto &edge = candidate["proposed_edge"];
    const auto matched = std::find_if(missing.begin(), missing.end(), [&](const J &item) {
      return item["from"] == edge["from"] && item["to"] == edge["to"];
    });
    check(!id.empty() && seen.insert(id).second && matched != missing.end() &&
              candidate["disposition"] == "requires_separate_source_and_binding_job_approval",
          "Fresh candidate lacks an exact uncovered edge or exceeds screening scope");
    results.append(object({{"candidate_id", id}, {"proposed_edge", edge},
        {"route", file_value_reader_route(edge, false)}, {"execution_permitted", false},
        {"has_direct_value_fixture", false}, {"disposition", candidate["disposition"]},
        {"outstanding_requirements", array({"exact_source_and_callable_approval", "approved_qualification_route",
                                            "independent_qualification_evidence"})}}));
  }
  return object({{"results", results}, {"input_pins", pins}, {"gap_id", gap["gap_id"]}, {"missing_edges", missing}});
}
} // namespace

Path review_file_value_admission(const Path &package, const std::string &pin,
    const Path &regular, const Path &inventory, const std::string &inventory_pin,
    const Path &registry, const std::string &registry_pin, const Path &input,
    const std::string &input_pin, const std::string &git_leads_pin) {
  const auto manifest = pinned_document(input, input_pin);
  const auto &schema = manifest["schema"];
  auto receipt = object({{"schema", "unllm.file-value-admission/1"}, {"input_schema", schema},
      {"input_sha256", input_pin}, {"catalog_sha256", pin}, {"inventory_sha256", inventory_pin},
      {"source_registry_sha256", registry_pin}});
  if (schema == "unllm.h1b-pending-source-review/1") {
    check(input.filename() == "manifest.json" && !git_leads_pin.empty(),
          "Pending source review requires its sealed manifest and an external Git leads pin");
    receipt["results"] = pending_file_value_admission(package, pin, regular, inventory, inventory_pin,
        registry, registry_pin, input.parent_path(), manifest, git_leads_pin);
    receipt["git_leads_sha256"] = git_leads_pin;
    receipt["effort"] = object({{"inherited_binding_specific_assets", "retained source, Git leads and gallery"},
        {"fresh_binding_edits", 0}, {"historical_authoring_time", "unmeasured"}});
  } else {
    check(schema == "unllm.h1b-fresh-source-screening/1" && git_leads_pin.empty(),
          "Unsupported file value admission input");
    const auto screening = fresh_screening(package, pin, inventory, inventory_pin, registry, registry_pin, input, manifest);
    for (const auto &key : screening.getMemberNames())
      receipt[key] = screening[key];
    receipt["effort"] = object({{"inherited_binding_specific_assets", "manually prepared source screening"},
        {"fresh_binding_edits", 0}, {"historical_authoring_time", "unmeasured"}});
  }
  auto by_route = object(), value_fixtures = object();
  const auto &results = receipt["results"];
  for (const auto &entry : results) {
    const auto route = entry["route"].asString();
    by_route[route] = by_route[route].asUInt() + 1;
    if (entry["has_direct_value_fixture"].asBool())
      value_fixtures[route] = value_fixtures[route].asUInt() + 1;
    check(entry["execution_permitted"] == false, "Review input crossed the qualification gate");
  }
  receipt["counts"] = object({{"examined", results.size()}, {"automatically_deferred", results.size()},
      {"by_route", by_route}, {"direct_value_fixtures_by_route", value_fixtures}, {"authorized", 0},
      {"reader_compilations", 0}, {"direct_executions", 0}, {"ordinary_executions", 0},
      {"staged_bindings", 0}, {"distinct_capabilities_acquired", 0}});
  const auto work = fresh_run("v5-file-value-admission"), out = work / "receipt.json";
  write(work / ".receipt.json", receipt);
  run({"sync", "-f", work / ".receipt.json"});
  fs::rename(work / ".receipt.json", out);
  return out;
}
} // namespace v5
