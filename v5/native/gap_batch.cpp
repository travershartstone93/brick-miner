#include "gap_batch.hpp"
#include "declaration_rank.hpp"
#include "digest_nomination.hpp"
#include "gap_admission.hpp"
#include "pilot.hpp"

namespace v5 {
namespace {
Path experiment_root() { return volume / "unllm/experiments"; }
constexpr auto batch_schema = "unllm.verified-gap-batch/1";
constexpr auto module_schema = "unllm.declaration-module-registration/1";

Path reference_path(const Path &base, const J &reference, std::uintmax_t limit = 1024 * 1024) {
  check(reference.isObject() && reference.size() == 2 &&
            reference["path"].isString() && reference["sha256"].isString(),
        "Invalid pinned gap-batch reference");
  const auto path = project_file(base, reference["path"].asString());
  check(fs::is_regular_file(path) && fs::file_size(path) <= limit,
        "Invalid gap-batch evidence file");
  return path;
}

J pinned_json(const Path &base, const J &reference) {
  const auto raw = bytes(reference_path(base, reference));
  check(reference["sha256"] == sha(raw),
        "Gap-batch evidence pin mismatch: " + reference["path"].asString());
  return parse(raw);
}

Path pinned_verifier_file(const J &reference) {
  const auto path = reference_path(experiment_root(), reference, 64 * 1024 * 1024);
  check(reference["sha256"] == digest(path), "Desktop verifier runtime pin mismatch: " + path.string());
  return path;
}

J verify_desktop_action(const J &registry, const J &entry, const J &gap, const J &checked,
                        const J &decision) {
  const auto &action = checked["action"];
  check(gap["environment"] == object({{"artifact","desktop-qt"},{"language","C++20"},{"os","linux"}}) &&
            checked["environment"] == gap["environment"] && checked["catalog_sha256"] == gap["catalog_sha256"] &&
            checked["gap_sha256"] == entry["gap"]["sha256"] &&
            checked["decision_sha256"] == entry["decision"]["sha256"] &&
            checked["lookup_task_sha256"] == decision["task_sha256"] && checked["mining_authorized"] == false &&
            action.isString() && gap["obligation_ids"] == array({action}),
        "Crossed desktop job or action evidence");
  const auto experiments = experiment_root();
  const auto gap_path = reference_path(experiments, entry["gap"]);
  const auto action_name = action.asString();
  const auto gap_dir = gap_path.parent_path();
  const bool per_action = gap_dir.filename() == "reviewed" &&
                          gap_path.filename() == action_name + ".gap.json";
  const auto job = per_action ? gap_dir.parent_path() : gap_dir;
  const auto task_path = Path("reviewed") / (action_name + ".task.json");
  check((per_action || gap_path == job / "gap.json") && reference_path(experiments, entry["decision"]) ==
            job / "reviewed" / (action_name + ".decision.json"),
        "Crossed desktop job or action evidence");

  const auto &verifiers = registry["gap_verifiers"];
  const auto &singleton = verifiers["desktop-qt"];
  check(singleton["schema"] == "unllm.desktop-gap-verifier/1" && singleton["runtime"].isArray() &&
            !singleton["runtime"].empty(), "Missing registered desktop gap verifier runtime");
  auto policy = singleton;
  if (per_action) {
    policy = verifiers["desktop-qt-actions"];
    check(policy.isObject() && policy.size() == 2 && policy["schema"] == "unllm.desktop-action-gap-verifier/1",
          "Missing registered multi-action desktop gap verifier");
    policy["runtime"] = singleton["runtime"];
  }
  auto command = sandbox(pinned_verifier_file(policy["checker"]));
  command.pop_back(); // Add the read-only proof mounts before launching the pinned checker.
  append(command, {"--ro-bind", job, "/job", "--setenv", "LD_LIBRARY_PATH", "/proof-lib"});
  for (const auto &library : policy["runtime"]) {
    const auto path = pinned_verifier_file(library);
    append(command, {"--ro-bind", path, Path("/proof-lib") / path.filename()});
  }
  append(command, {"/probe", "/job/specification.json", action_name, gap["catalog_sha256"].asString(), "/job"});
  const auto result = execute(command, {.probe_limits=true, .wall_ms=5000,
      .max_output_bytes=1024 * 1024, .own_process_group=true});
  check(result.status == 0 && !result.timed_out && !result.output_exhausted,
        "Desktop gap verifier refused: " + result.err);
  check(entry["checked"]["sha256"] == sha(result.out), "Desktop verifier output differs from the checked export");
  return object({{"schema",policy["schema"]}, {"policy_sha256",compact_hash(policy)},
                 {"checker_sha256",policy["checker"]["sha256"]}, {"action",action},
                 {"raw_decision_status",decision["status"]}, {"lookup_task_sha256",checked["lookup_task_sha256"]},
                 {"specification_file_sha256",digest(job / "specification.json")},
                 {"lookup_task_file_sha256",digest(job / task_path)}, {"job_report_sha256",digest(job / "report.json")}});
}

struct Export {
  J entry, gap, checked, verification;
  std::string evidence_key;
};

Export verified_export(const J &registry, const J &entry) {
  check(entry.isObject() && entry.size() == 4 &&
            entry["origin"].isObject() && entry["origin"].size() == 2,
        "Invalid verified gap export references");
  const auto &origin = entry["origin"];
  const auto experiments = experiment_root();
  const auto manifest = pinned_json(experiments, origin["manifest"]);
  const auto vocabulary = pinned_json(experiments, origin["vocabulary"]);
  const auto gap = pinned_json(experiments, entry["gap"]);
  const auto decision = pinned_json(experiments, entry["decision"]);
  const auto checked = pinned_json(experiments, entry["checked"]);
  const auto task = admitted_gap_task(gap);
  const auto &catalog = origin["manifest"]["sha256"];
  check(manifest["schema"] == "unllm.staged-acquisition/1" &&
            gap["catalog_sha256"] == catalog && decision["package"] == catalog &&
            manifest["files"]["semantic-vocabulary.json"] == origin["vocabulary"]["sha256"] &&
            vocabulary["roles"].isObject(),
        "Crossed gap catalog evidence");
  const auto &diagnosis = gap["diagnosis"];
  check(decision["search_complete"] == diagnosis["complete_within_scope"] &&
            decision["considered"] == diagnosis["candidates"] &&
            decision["unrecognized"] == diagnosis["unrecognized"] && decision["eligible"].isArray() &&
            checked["gap_id"] == gap["gap_id"] && checked["goal_id"] == gap["goal_id"] &&
            checked["obligation_ids"] == gap["obligation_ids"] && checked["diagnosis"] == diagnosis &&
            checked["application_delivered"] == false && checked["first_failed_stage"].isString() &&
            checked["observed_status"].isString(),
        "Gap export differs from its checked decision");
  const bool desktop = gap["environment"]["artifact"] == "desktop-qt";
  J verification;
  if (desktop)
    verification = verify_desktop_action(registry, entry, gap, checked, decision);
  else
    check(!checked.isMember("action") && decision["task_sha256"] == compact_hash(task),
          "File gap differs from its admitted lookup task");
  if (diagnosis["route"] == "catalog_review") {
    check(diagnosis["complete_within_scope"] == true && diagnosis["unrecognized"].empty() &&
              decision["eligible"].empty() && decision["status"] == diagnosis["kind"] &&
              checked["first_failed_stage"] == "qualified_provider_lookup" &&
              checked["observed_status"] == "construction_failure",
          "Catalog-review export lacks a checked complete miss");
    for (const auto *side : {"input", "output"})
      if (task[side].isMember("role"))
        check(vocabulary["roles"].isMember(task[side]["role"].asString()),
              "Catalog-review role is absent from the originating vocabulary");
  } else if (diagnosis["route"] == "intake" && !desktop)
    check(checked["first_failed_stage"] == "intake" && decision["status"] == diagnosis["kind"] &&
              decision["eligible"].empty(), "Intake export differs from its checked refusal");

  auto keys = array({entry["gap"]["sha256"], entry["checked"]["sha256"], entry["decision"]["sha256"],
                     catalog, origin["vocabulary"]["sha256"]});
  if (desktop)
    keys.append(verification);
  return {entry, gap, checked, verification, compact_hash(keys)};
}

struct Batch {
  J module, source, summary;
  Path policy;
  std::vector<Export> exports;
};

Batch checked_batch(const J &registry, const J &reference) {
  const auto input = pinned_json(experiment_root(), reference);
  check(input.isObject() && input.size() == 3 && input["schema"] == batch_schema &&
            input["module"].isString() && input["exports"].isArray() && !input["exports"].empty() &&
            input["exports"].size() <= 32, "Invalid verified gap batch");
  const auto module = registry["discovery_modules"][input["module"].asString()];
  check(module["schema"] == module_schema, "Unknown discovery-only module");
  const auto source = discovery_source(registry, module["source"]);
  const auto policy_path = reference_path(runs, module["policy"]);
  check(pinned_json(runs, module["policy"])["source_id"] == source["id"],
        "Gap-batch policy differs from its registered source");

  std::map<std::pair<std::string, std::string>, Export> unique;
  unsigned duplicates = 0;
  for (const auto &entry : input["exports"]) {
    auto row = verified_export(registry, entry);
    const auto key = std::make_pair(row.gap["gap_id"].asString(), row.gap["catalog_sha256"].asString());
    const auto found = unique.find(key);
    if (found == unique.end()) {
      unique.emplace(key, std::move(row));
    } else {
      check(found->second.evidence_key == row.evidence_key, "Conflicting exports for the same gap and catalog");
      ++duplicates;
    }
  }
  Batch result{module, source, object({{"schema",batch_schema},{"input",reference},
      {"module",input["module"]},{"module_sha256",compact_hash(module)},
      {"submitted",input["exports"].size()},{"duplicates",duplicates},{"exports",array()}}), policy_path, {}};
  unsigned eligible = 0;
  for (auto &[key, row] : unique) {
    const auto &route = row.gap["diagnosis"]["route"];
    const bool allow = route == "catalog_review";
    eligible += allow;
    auto disposition = object({{"gap_id",key.first},{"catalog_sha256",key.second},
        {"route",route},{"disposition",allow ? "pending_shortlist" : "returned_to_" + route.asString()},
        {"evidence",row.entry},{"evidence_sha256",row.evidence_key},{"checked",row.checked}});
    if (!row.verification.isNull())
      disposition["desktop_verification"] = row.verification;
    result.summary["exports"].append(disposition);
    if (allow)
      result.exports.push_back(std::move(row));
  }
  result.summary["eligible"] = eligible;
  return result;
}

J search_record(const Batch &batch, const Export &row, const J &packet) {
  const auto &policy = batch.module["policy"];
  const auto &ranking = packet["ranking"];
  check(packet["schema"] == "unllm.upstream-declaration-ranking/2" &&
            packet["source"]["source_id"] == batch.source["id"] &&
            packet["source"]["approval"] == batch.source["approval"] &&
            packet["policy_sha256"] == policy["sha256"] &&
            packet["demand_sha256"] == row.entry["gap"]["sha256"] &&
            packet["gap_id"] == row.gap["gap_id"] && packet["catalog_sha256"] == row.gap["catalog_sha256"] &&
            packet["qualification_authorized"] == false && packet["staging_authorized"] == false &&
            ranking["direct_matches"].isUInt() && ranking["ranked"].isArray() &&
            (ranking["direct_matches"].asUInt() == 0) == ranking["ranked"].empty(),
        "Ranked shortlist differs from its verified gap export");
  const auto id = compact_hash(array({row.gap["gap_id"],row.gap["catalog_sha256"],
                                      batch.source["id"],policy["sha256"]}));
  return object({{"id",id},{"family",batch.summary["module"]},
      {"state",ranking["ranked"].empty() ? "no_source_lead" : "pending_approval"},
      {"stream","demand-driven"},{"scope","verified_catalog_gap"},
      {"registration_sha256",batch.summary["module_sha256"]},{"packet_sha256",sha(dump(packet))},
      {"export_evidence_sha256",row.evidence_key},{"packet",packet}});
}

void record_empty_search(Batch &batch, const Export &row) {
  for (auto &disposition : batch.summary["exports"])
    if (disposition["evidence_sha256"] == row.evidence_key)
      disposition["disposition"] = "no_source_lead";
}
} // namespace

J plan_gap_nominations(const J &registry, const Path &batch, const std::string &pin) {
  const auto experiments = experiment_root();
  const auto relative = fs::canonical(batch).lexically_relative(fs::canonical(experiments));
  auto verified = checked_batch(registry, object({{"path",relative.generic_string()},{"sha256",pin}}));
  auto pending = array(), empty = array();
  for (const auto &row : verified.exports) {
    const auto &gap = row.entry["gap"];
    const auto packet = rank_upstream_declarations(verified.policy, verified.module["policy"]["sha256"].asString(),
        reference_path(experiments, gap), gap["sha256"].asString());
    auto record = search_record(verified, row, packet);
    if (record["state"] == "no_source_lead") {
      record_empty_search(verified, row);
      empty.append(std::move(record));
    } else
      pending.append(std::move(record));
  }
  auto nomination = object({{"gap_batch",verified.summary},{"pending_families",pending}});
  if (!empty.empty())
    nomination["empty_searches"] = std::move(empty);
  return nomination;
}

void verify_gap_nominations(const J &registry, const J &nomination) {
  auto verified = checked_batch(registry, nomination["gap_batch"]["input"]);
  const auto &pending = nomination["pending_families"];
  const auto &empty = nomination["empty_searches"];
  check(pending.isArray() && (empty.isNull() || (empty.isArray() && !empty.empty())) &&
            pending.size() + empty.size() == verified.exports.size(), "Frozen gap batch differs from verified exports");
  Json::ArrayIndex next_pending = 0, next_empty = 0;
  for (const auto &row : verified.exports) {
    const auto &gap = row.entry["gap"];
    const bool missed = next_empty < empty.size() && empty[next_empty]["export_evidence_sha256"] == row.evidence_key;
    const auto &record = missed ? empty[next_empty++] : pending[next_pending++];
    const auto &packet = record["packet"];
    check(record == search_record(verified, row, packet) &&
              (record["state"] == "no_source_lead") == missed, "Frozen gap nomination evidence changed");
    if (missed)
      record_empty_search(verified, row);
    verify_declaration_ranking(verified.policy, verified.module["policy"]["sha256"].asString(),
        reference_path(experiment_root(), gap), gap["sha256"].asString(), packet);
  }
  check(next_empty == empty.size() && next_pending == pending.size() &&
            dump(nomination["gap_batch"]) == dump(verified.summary), "Frozen gap batch differs from verified exports");
}
} // namespace v5
