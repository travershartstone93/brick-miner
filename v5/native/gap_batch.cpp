#include "gap_batch.hpp"
#include "adapter_assessment.hpp"
#include "declaration_rank.hpp"
#include "digest_nomination.hpp"
#include "gap_admission.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "retained_import.hpp"
#include <algorithm>
#include <set>

namespace v5 {
namespace {
Path experiment_root() { return volume / "unllm/experiments"; }
constexpr auto batch_schema = "unllm.verified-gap-batch/1";
constexpr auto pickup_schema = "brick-miner.verified-gap-pickup/1";
constexpr auto module_schema = "unllm.declaration-module-registration/1";
constexpr auto source_selection_schema = "brick-miner.registered-gap-discovery/1";
constexpr auto links_v1 = "unllm.desktop-requirement-links/1";
constexpr auto links_v2 = "unllm.desktop-requirement-links/2";
constexpr auto verifier_v1 = "unllm.desktop-requirement-gap-verifier/1";
constexpr auto verifier_v2 = "unllm.desktop-requirement-gap-verifier/2";
constexpr unsigned max_exports = 32;
constexpr unsigned max_pickup_entries = 4096;
constexpr int max_pickup_depth = 4;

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
                        const J &decision, bool recorded_v1_provenance) {
  const auto &action = checked["action"];
  const bool linked = checked.isMember("requirement_source");
  const auto &source = checked["requirement_source"];
  const bool revised = source.isMember("links_schema");
  check(!revised || source["links_schema"] == links_v2, "Unsupported desktop requirement link schema");
  const auto &obligation = linked ? source["requirement"]["id"] : action;
  check(gap["environment"] == object({{"artifact","desktop-qt"},{"language","C++20"},{"os","linux"}}) &&
            checked["environment"] == gap["environment"] && checked["catalog_sha256"] == gap["catalog_sha256"] &&
            checked["gap_sha256"] == entry["gap"]["sha256"] &&
            checked["decision_sha256"] == entry["decision"]["sha256"] &&
            checked["lookup_task_sha256"] == decision["task_sha256"] && checked["mining_authorized"] == false &&
            action.isString() && obligation.isString() && gap["obligation_ids"] == array({obligation}),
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
  J active_checker;
  if (linked) {
    policy = verifiers["desktop-qt-requirements-v2"];
    check(policy.isObject() && policy.size() == 2 && policy["schema"] == verifier_v2,
          "Missing registered desktop requirement gap verifier");
    active_checker = policy["checker"];
    // Recorded provenance for readback never chooses the checker used for admission.
    if (!revised && recorded_v1_provenance) {
      policy = verifiers["desktop-qt-requirements"];
      check(policy.isObject() && policy.size() == 2 && policy["schema"] == verifier_v1,
            "Missing recorded v1 desktop verifier provenance");
    } else if (!revised)
      policy["schema"] = verifier_v1;
    policy["runtime"] = singleton["runtime"];
  } else if (per_action) {
    policy = verifiers["desktop-qt-actions"];
    check(policy.isObject() && policy.size() == 2 && policy["schema"] == "unllm.desktop-action-gap-verifier/1",
          "Missing registered multi-action desktop gap verifier");
    policy["runtime"] = singleton["runtime"];
  }
  auto command = sandbox(pinned_verifier_file(linked ? active_checker : policy["checker"]));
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
  auto proof = object({{"schema",policy["schema"]}, {"policy_sha256",compact_hash(policy)},
                       {"checker_sha256",policy["checker"]["sha256"]}, {"action",action},
                       {"raw_decision_status",decision["status"]}, {"lookup_task_sha256",checked["lookup_task_sha256"]},
                       {"specification_file_sha256",digest(job / "specification.json")},
                       {"lookup_task_file_sha256",digest(job / task_path)}, {"job_report_sha256",digest(job / "report.json")}});
  if (linked) {
    const Path member = "reviewed/requirement-links.json";
    const auto path = job / member;
    check(fs::canonical(path) == path && fs::is_regular_file(path) && fs::file_size(path) <= 65536,
          "Invalid original desktop requirement link");
    const auto raw = bytes(path);
    const auto links = parse(raw);
    check(links["schema"] == (revised ? links_v2 : links_v1) &&
              compact_hash(links) == source["links_sha256"].asString(),
          "Desktop requirement link differs from the checked source");
    proof["obligation_ids"] = gap["obligation_ids"];
    proof["requirement_source"] = source;
    proof["requirement_link"] = object({{"member",member.generic_string()},{"sha256",sha(raw)}});
  }
  return proof;
}

struct Export {
  J entry, gap, checked, verification, producer_proofs, roles;
  std::string evidence_key;
};

Export verified_export(const J &registry, const J &entry, bool pickup, bool recorded_v1_provenance) {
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
    verification = verify_desktop_action(registry, entry, gap, checked, decision, recorded_v1_provenance);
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
  if (desktop) {
    auto equivalence = verification;
    // A repeat build has a distinct report. Preserve that pin per producer proof.
    if (pickup)
      equivalence.removeMember("job_report_sha256");
    keys.append(equivalence);
  }
  return {entry, gap, checked, verification, array(), vocabulary["roles"], compact_hash(keys)};
}

struct DiscoveryModule {
  std::string name;
  J registration, source;
  Path policy;
};

enum class SourceSelection { producer, registered_sources };
enum class SearchReplay { incremental, revalidate_v1, verify };

struct Batch {
  J summary;
  std::vector<DiscoveryModule> modules;
  std::vector<Export> exports;
  std::map<std::string, J> desktop_returns;
};

void check_envelope(const J &input) {
  check(input.isObject() && input.size() == 3 && input["schema"] == batch_schema &&
            input["module"].isString() && input["exports"].isArray() && !input["exports"].empty() &&
            input["exports"].size() <= max_exports, "Invalid verified gap batch");
}

bool desktop_job(const Path &path) {
  return path.filename().string().starts_with("job-") && path.filename().string().size() == 10;
}

Path checked_producer_root(const Path &relative) {
  const auto root = experiment_root() / relative;
  check(!relative.is_absolute() && relative != "." && !relative.empty() &&
            *relative.begin() != ".." && fs::canonical(root) == root && fs::is_directory(root),
        "Expected a producer directory inside the corpus experiments");
  return root;
}

J discover_producer_reports(const Path &configured) {
  const auto relative = configured.lexically_relative(experiment_root());
  const auto root = checked_producer_root(relative);
  std::vector<Path> reports;
  unsigned visited = 0;
  for (auto it = fs::recursive_directory_iterator(root); it != fs::recursive_directory_iterator(); ++it) {
    check(++visited <= max_pickup_entries, "Producer pickup exceeds directory entry limit");
    if (it.depth() == max_pickup_depth || desktop_job(it->path()))
      it.disable_recursion_pending();
    if (!desktop_job(it->path()) || !fs::is_directory(it->symlink_status()))
      continue;
    const auto report = it->path() / "report.json";
    const auto status = fs::symlink_status(report);
    if (status.type() == fs::file_type::not_found)
      continue;
    check(fs::is_regular_file(status) && fs::file_size(report) <= 1024 * 1024,
          "Invalid desktop producer report file");
    reports.push_back(report);
    check(reports.size() <= max_exports, "Producer pickup exceeds job report limit");
  }
  std::sort(reports.begin(), reports.end());
  auto input = object({{"root",relative.generic_string()},{"reports",array()}});
  for (const auto &report : reports) {
    const auto raw = bytes(report);
    if (parse(raw).isMember("verified_gap_batch"))
      input["reports"].append(object({{"path",report.lexically_relative(experiment_root()).generic_string()},
                                     {"sha256",sha(raw)}}));
  }
  return input;
}

std::vector<Export> checked_producer_exports(const J &registry, const J &input, J &module_name,
                                             bool recorded_v1_provenance) {
  check(input.isObject() && input.size() == 2 && input["root"].isString() && input["reports"].isArray() &&
            input["reports"].size() <= max_exports, "Invalid frozen producer pickup");
  const auto root = checked_producer_root(input["root"].asString());
  const auto experiments = experiment_root();
  std::vector<Export> rows;
  Path previous;
  for (const auto &reference : input["reports"]) {
    const auto path = reference_path(experiments, reference);
    const auto job = path.parent_path();
    const auto relative = job.lexically_relative(root);
    check(!relative.empty() && relative != "." && *relative.begin() != ".." && desktop_job(job) &&
              path.filename() == "report.json" && path == experiments / reference["path"].asString() &&
              (previous.empty() || previous < path), "Crossed or unordered desktop producer report");
    previous = path;
    const auto report = pinned_json(experiments, reference);
    const auto &pointer = report["verified_gap_batch"];
    const auto batch = job / "verified-gap-batch/batch.json";
    check(report["kind"] == "behaviour_program" && report["status"] == "failed" &&
              report["job"] == job.string() && pointer.isObject() && pointer.size() == 3 &&
              pointer["exports"].isUInt() && pointer["path"] == batch.lexically_relative(experiments).generic_string(),
          "Crossed desktop producer report or batch pointer");
    const auto batch_ref = object({{"path",pointer["path"]},{"sha256",pointer["sha256"]}});
    check(reference_path(experiments, batch_ref) == batch, "Redirected desktop producer batch");
    const auto envelope = pinned_json(experiments, batch_ref);
    check_envelope(envelope);
    if (module_name.isNull())
      module_name = envelope["module"];
    check(module_name == envelope["module"], "Producer pickup contains different discovery modules");
    const auto &entries = envelope["exports"];
    const auto &multi = report["capability_gaps"];
    const auto &single = report["capability_gap"];
    check(entries.size() == pointer["exports"].asUInt() && rows.size() + entries.size() <= max_exports &&
              ((multi.isObject() && single.isNull() && entries.size() == multi.size()) ||
               (multi.isNull() && single.isObject() && entries.size() == 1)),
          "Desktop producer batch has incomplete or excess action evidence");
    std::set<std::string> actions;
    for (const auto &entry : entries) {
      const auto checked = pinned_json(experiments, entry["checked"]);
      check(checked["action"].isString(), "Missing desktop producer action");
      const auto action = checked["action"].asString();
      check(!action.empty() && Path(action).filename() == action && actions.insert(action).second &&
                checked == (multi.isObject() ? multi[action] : single) &&
                reference_path(experiments, entry["checked"]) == job / "verified-gap-batch" / (action + ".checked.json") &&
                reference_path(experiments, entry["gap"]) == (multi.isObject()
                    ? job / "reviewed" / (action + ".gap.json") : job / "gap.json") &&
                reference_path(experiments, entry["decision"]) == job / "reviewed" / (action + ".decision.json"),
            "Crossed desktop producer action evidence");
      auto row = verified_export(registry, entry, true, recorded_v1_provenance);
      check(!row.verification.isNull() && row.verification["job_report_sha256"] == reference["sha256"],
            "Desktop producer report changed during verification");
      row.producer_proofs.append(object({{"report",reference},{"batch",batch_ref},
                                        {"evidence",row.entry},{"desktop_verification",row.verification}}));
      rows.push_back(std::move(row));
    }
  }
  return rows;
}

DiscoveryModule registered_module(const J &registry, const std::string &name) {
  const auto &module = registry["discovery_modules"][name];
  check(module["schema"] == module_schema, "Unknown discovery-only module: " + name);
  const auto path = reference_path(runs, module["policy"]);
  const auto policy = pinned_json(runs, module["policy"]);
  check(policy["source_id"] == module["source"] && policy["approval"] == "discovery-only",
        "Gap-batch policy differs from its registered source");
  J source;
  if (policy.isMember("public_header")) {
    const auto approved = approved_source_entry(registry, module["source"]);
    const auto &header = policy["public_header"];
    check(module["declaration_scope"] == "signed-public-header" && approved["method"] == "signed-local-package" &&
              policy["package"]["path"] == approved["archive"] && policy["package"]["sha256"] == approved["sha256"] &&
              policy["signature"]["path"] == approved["archive"].asString() + ".sig" &&
              header["member"].isString() && header["sha256"].isString() &&
              approved["files"]["/" + header["member"].asString()] == header["sha256"],
          "Public header discovery differs from the registered signed package or member pin");
    source = object({{"id",approved["id"]},{"approval","discovery-only"}});
  } else {
    source = discovery_source(registry, module["source"]);
    if (policy.isMember("public_headers")) {
      check(module["declaration_scope"] == "signed-package-headers" && source["method"] == "signed-local-package" &&
                policy["package"]["path"] == source["archive"] &&
                policy["package"]["sha256"] == source["sha256"] &&
                policy["signature"]["path"] == source["archive"].asString() + ".sig",
            "Public header package discovery differs from the registered signed package pin");
    } else
      check(!module.isMember("declaration_scope"), "Declaration policy lacks its registered public headers");
  }
  return {name, module, source, path};
}

void select_registered_modules(const J &registry, Batch &batch) {
  const auto &policy = registry["gap_discovery_policy"];
  const auto &modules = registry["discovery_modules"];
  check(policy.isObject() && policy.size() == 3 && policy["schema"] == source_selection_schema &&
            policy["max_modules"].isUInt() && policy["max_searches"].isUInt() &&
            modules.isObject() && !modules.empty() && modules.size() <= policy["max_modules"].asUInt() &&
            batch.exports.size() - batch.desktop_returns.size() <= policy["max_searches"].asUInt() / modules.size(),
        "Registered discovery exceeds its module or search budget");
  auto pins = array();
  std::set<std::pair<std::string, std::string>> scopes;
  for (const auto &name : modules.getMemberNames()) {
    auto entry = registered_module(registry, name);
    const auto &pin = entry.registration["policy"]["sha256"];
    check(scopes.emplace(entry.source["id"].asString(), pin.asString()).second,
          "Duplicate registered discovery scope");
    pins.append(object({{"module",name},{"source",entry.source["id"]},
        {"registration_sha256",compact_hash(entry.registration)},{"policy_sha256",pin}}));
    batch.modules.push_back(std::move(entry));
  }
  batch.summary["source_selection"] = object({{"policy",policy},{"policy_sha256",compact_hash(policy)},
      {"modules",pins},{"planned_searches",Json::UInt((batch.exports.size() - batch.desktop_returns.size()) *
                                                     batch.modules.size())}});
}

Batch checked_batch(const J &registry, const J &reference, bool pickup,
                    const std::string &discovery_module, SourceSelection selection, bool recorded_v1_provenance) {
  J module_name;
  std::vector<Export> rows;
  if (pickup) {
    rows = checked_producer_exports(registry, reference, module_name, recorded_v1_provenance);
  } else {
    const auto input = pinned_json(experiment_root(), reference);
    check_envelope(input);
    module_name = input["module"];
    for (const auto &entry : input["exports"])
      rows.push_back(verified_export(registry, entry, false, recorded_v1_provenance));
  }
  Batch result{object({{"schema",pickup ? pickup_schema : batch_schema},{"input",reference},
      {"module",module_name},{"submitted",Json::UInt(rows.size())},{"duplicates",0},
      {"exports",array()},{"eligible",0}}), {}, {}, {}};
  if (selection == SourceSelection::producer && (!rows.empty() || !discovery_module.empty())) {
    if (!discovery_module.empty()) {
      check(rows.empty() || registry["discovery_modules"][module_name.asString()]["schema"] == module_schema,
            "Discovery module selection requires a verified producer batch with a registered module");
      result.summary["producer_module"] = module_name;
      result.summary["module"] = discovery_module;
    }
    auto module = registered_module(registry, result.summary["module"].asString());
    check(discovery_module.empty() || module.registration["declaration_scope"] == "signed-package-headers",
          "Independent discovery selection requires a signed package header policy");
    result.summary["module_sha256"] = compact_hash(module.registration);
    result.modules.push_back(std::move(module));
  }

  std::map<std::pair<std::string, std::string>, Export> unique;
  unsigned duplicates = 0;
  for (auto &row : rows) {
    const auto key = std::make_pair(row.gap["gap_id"].asString(), row.gap["catalog_sha256"].asString());
    const auto found = unique.find(key);
    if (found == unique.end()) {
      unique.emplace(key, std::move(row));
    } else {
      check(found->second.evidence_key == row.evidence_key, "Conflicting exports for the same gap and catalog");
      if (pickup)
        found->second.producer_proofs.append(row.producer_proofs[0]);
      ++duplicates;
    }
  }
  result.summary["duplicates"] = duplicates;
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
    if (pickup)
      disposition["producer_proofs"] = row.producer_proofs;
    result.summary["exports"].append(disposition);
    if (allow)
      result.exports.push_back(std::move(row));
  }
  result.summary["eligible"] = eligible;
  return result;
}

std::string search_id(const DiscoveryModule &module, const Export &row) {
  return compact_hash(array({row.gap["gap_id"],row.gap["catalog_sha256"],
                            module.source["id"],module.registration["policy"]["sha256"]}));
}

J search_record(const DiscoveryModule &module, const Export &row, const J &packet) {
  const auto &policy = module.registration["policy"];
  const auto &ranking = packet["ranking"];
  check(packet["schema"] == "unllm.upstream-declaration-ranking/2" &&
            packet["source"]["source_id"] == module.source["id"] &&
            packet["source"]["approval"] == module.source["approval"] &&
            packet["policy_sha256"] == policy["sha256"] &&
            packet["demand_sha256"] == row.entry["gap"]["sha256"] &&
            packet["gap_id"] == row.gap["gap_id"] && packet["catalog_sha256"] == row.gap["catalog_sha256"] &&
            packet["qualification_authorized"] == false && packet["staging_authorized"] == false &&
            ranking["direct_matches"].isUInt() && ranking["ranked"].isArray() &&
            (ranking["direct_matches"].asUInt() == 0) == ranking["ranked"].empty(),
        "Ranked shortlist differs from its verified gap export");
  auto record = object({{"id",search_id(module,row)},{"family",module.name},
      {"state",ranking["ranked"].empty() ? "no_source_lead" : "pending_approval"},
      {"stream","demand-driven"},{"scope","verified_catalog_gap"},
      {"registration_sha256",compact_hash(module.registration)},{"packet_sha256",sha(dump(packet))},
      {"export_evidence_sha256",row.evidence_key},{"packet",packet}});
  if (row.verification["schema"] == verifier_v2 &&
      (packet["source"].isMember("public_headers") || packet["source"].isMember("public_header"))) {
    const auto &documentation = packet["upstream_documentation"];
    auto assessment = assess_file_digest_adapters(row.gap["typed_task"], row.roles, ranking["ranked"], documentation);
    if (!assessment.isNull()) {
      assessment["evidence"] = object({{"gap_sha256",row.entry["gap"]["sha256"]},
          {"checked_sha256",row.entry["checked"]["sha256"]},{"checker_sha256",row.verification["checker_sha256"]},
          {"origin_vocabulary",row.entry["origin"]["vocabulary"]},{"ranking_packet_sha256",record["packet_sha256"]}});
      if (!documentation.isNull())
        assessment["evidence"]["upstream_documentation_sha256"] = sha(dump(documentation));
      record["adapter_assessment"] = std::move(assessment);
    }
  }
  return record;
}

J plan_verified_nominations(Batch verified, const J &previous = {},
                            SearchReplay replay = SearchReplay::incremental) {
  const auto experiments = experiment_root();
  std::map<std::string, const J *> searches;
  for (const auto *group : {"pending_families", "empty_searches"})
    for (const auto &record : previous[group])
      check(searches.emplace(record["id"].asString(), &record).second,
            "Duplicate prior discovery evidence");
  auto pending = array(), empty = array(), receipts = array();
  auto row_it = verified.exports.begin();
  for (auto &disposition : verified.summary["exports"]) {
    if (disposition["route"] != "catalog_review")
      continue;
    const auto &row = *row_it++;
    if (const auto returned = verified.desktop_returns.find(row.evidence_key); returned != verified.desktop_returns.end()) {
      disposition["disposition"] = "verified_existing_provider";
      receipts.append(returned->second);
      continue;
    }
    const auto &gap = row.entry["gap"];
    const auto gap_path = reference_path(experiments, gap);
    const auto gap_pin = gap["sha256"].asString();
    bool found_lead = false;
    for (const auto &module : verified.modules) {
      const auto policy_pin = module.registration["policy"]["sha256"].asString();
      const auto cached = searches.find(search_id(module, row));
      J record;
      if (cached != searches.end()) {
        auto prior = *cached->second;
        const auto &packet = prior["packet"];
        if (replay == SearchReplay::verify)
          verify_declaration_ranking(module.policy, policy_pin, gap_path, gap_pin, packet);
        record = search_record(module, row, packet);
        // For the frozen v1 revalidation, only the export's proof identity changes.
        if (replay == SearchReplay::revalidate_v1)
          prior["export_evidence_sha256"] = record["export_evidence_sha256"];
        check(dump(record) == dump(prior), "Prior search differs from the updated pickup evidence");
        searches.erase(cached);
      } else {
        check(replay == SearchReplay::incremental, "Queue has no matching frozen declaration search");
        record = search_record(module, row, rank_upstream_declarations(module.policy, policy_pin, gap_path, gap_pin));
      }
      if (record["state"] == "no_source_lead")
        empty.append(std::move(record));
      else {
        found_lead = true;
        pending.append(std::move(record));
      }
    }
    if (!found_lead)
      disposition["disposition"] = "no_source_lead";
  }
  check(searches.empty(), "Frozen queue contains unexpected declaration searches");
  auto nomination = object({{"gap_batch",verified.summary},{"pending_families",pending}});
  if (!empty.empty())
    nomination["empty_searches"] = std::move(empty);
  if (!receipts.empty())
    nomination["acquisition_receipts"] = std::move(receipts);
  return nomination;
}

bool observed_port_matches(const J &meaning, const J &requested, const J &port) {
  if (requested["port"] != port || requested.isMember("domain") || requested.isMember("record_framing") ||
      requested.isMember("separator_policy"))
    return false;
  for (const auto *field : {"role", "cardinality", "unit"})
    if (requested.isMember(field) &&
        (meaning[field] != requested[field] || meaning[std::string(field) + "_status"] != "observed"))
      return false;
  return !requested.isMember("unit_status") || meaning["unit_status"] == requested["unit_status"];
}

J desktop_return(const Path &package, const J &catalog_pin, const J &registration, const Export &row) {
  const auto &action = row.verification["action"];
  const auto &task = row.gap["typed_task"];
  const auto &task_pin = row.verification["lookup_task_sha256"];
  const auto experiments = experiment_root();
  const auto report = pinned_json(experiments, registration["report"]);
  const auto &selection = report["construction"]["reviewed_bindings"][action.asString()];
  if (selection.isNull() || selection["task_sha256"] != task_pin)
    return {};

  const auto job = reference_path(experiments, registration["report"]).parent_path();
  const auto recorded = [&](const std::string &name, const J &pin) {
    return object({{"path",(job / name).lexically_relative(experiments).generic_string()},{"sha256",pin}});
  };
  check(report["job"] == job.string() && report["kind"] == "behaviour_program" &&
            report["status"] == "validated" && report["language"] == "cpp" && report["validation"]["valid"] == true &&
            selection["catalog_sha256"] == catalog_pin && row.gap["catalog_sha256"] != catalog_pin &&
            task_pin == compact_hash(task),
        "Desktop selection belongs to a different reviewed catalog or task");
  const auto lookup = "reviewed/" + action.asString();
  const auto task_ref = recorded(lookup + ".task.json", row.verification["lookup_task_file_sha256"]);
  const auto decision_ref = recorded(lookup + ".decision.json", selection["decision_sha256"]);
  check(pinned_json(experiments, task_ref) == task, "Desktop selection task differs from the original export");
  const auto decision = pinned_json(experiments, decision_ref);
  check(decision["package"] == catalog_pin && decision["task_sha256"] == task_pin &&
            decision["status"] == "selected" && decision["search_complete"] == true &&
            decision["unrecognized"].isArray() && decision["unrecognized"].empty() &&
            decision["eligible"].isArray() && decision["eligible"].size() == 1 &&
            decision["eligible"][0] == selection["binding"],
        "Desktop consumer decision differs from the selected provider or catalog");

  const auto score = pinned_json(experiments, registration["scorecard"]);
  const auto trace = recorded(lookup + ".headers.d", selection["dependency_scan_sha256"]);
  const auto source = recorded("program.cpp", report["source_sha256"]);
  const auto program = recorded("program", score["program_sha256"]);
  const auto &specification = registration["specification"];
  check(score["schema"] == "unllm.desktop-record-inspector-replay/1" &&
            score["passed"] == true && score["application_delivered"] == true &&
            score["reviewed_bindings"][action.asString()] == selection &&
            score["source_sha256"] == report["source_sha256"] &&
            score["structured_spec_sha256"] == specification["sha256"] &&
            digest(reference_path(experiments, specification)) == specification["sha256"].asString() &&
            digest(reference_path(experiments, source)) == source["sha256"].asString() &&
            digest(reference_path(experiments, program)) == program["sha256"].asString() &&
            digest(reference_path(experiments, trace)) == trace["sha256"].asString(),
        "Desktop delivery evidence differs from the selected provider");

  const auto manifest = pinned_json(package, object({{"path","manifest.json"},{"sha256",catalog_pin}}));
  const auto &files = manifest["files"];
  const auto member = [&](const std::string &name) {
    return pinned_json(package, object({{"path",name},{"sha256",files[name]}}));
  };
  const auto rows = member("bundle/providers/contracts.json")["providers"];
  const auto contracts = member("contracts.json"), ports = member("semantic-ports.json");
  const auto &chosen = selection["binding"];
  const auto candidate = binding_review_summary(package, chosen, contracts, files);
  check(manifest["schema"] == "unllm.staged-acquisition/1" &&
            std::count(rows.begin(), rows.end(), chosen) == 1 && chosen["args"].isArray() && chosen["args"].empty() &&
            task["parameters"].isObject() && task["parameters"].empty() &&
            candidate["qualification"] == "ordinary-emission-tested" &&
            candidate["contract_sha256"] == selection["contract_sha256"],
        "Desktop selection does not identify an exact qualified catalog provider");
  const auto bundle = package / "bundle";
  const auto header = binding_header(bundle, chosen["header"].asString()).lexically_relative(bundle).generic_string();
  const auto identity = file_binding_identity(chosen, bundle);
  const auto &headers = selection["header_members"], &used = selection["used_headers"];
  check(selection["header"] == "reviewed/bundle/" + header &&
            headers.isObject() && used.isObject() && used[header] == selection["header_sha256"] &&
            identity["header_sha256"] == selection["header_sha256"] &&
            candidate["source"]["implementation_sha256"] == identity["header_sha256"] &&
            files["bundle/SHA256SUMS"] == selection["bundle_sha256"] &&
            digest(project_file(bundle, "SHA256SUMS")) == selection["bundle_sha256"].asString(),
        "Desktop selection header or bundle differs from the catalog");
  for (const auto &name : headers.getMemberNames())
    check(headers[name].isString() && files["bundle/" + name] == headers[name] &&
              digest(project_file(bundle, name)) == headers[name].asString(),
          "Desktop selected header member differs from the catalog: " + name);
  for (const auto &name : used.getMemberNames())
    check(used[name].isString() && headers[name] == used[name], "Desktop used header outside the reviewed closure");
  const auto components = member("bundle/components.json");
  unsigned packages_match = 0;
  for (const auto &component : components)
    if (component["id"] == chosen["brick"] && component["operation"] == chosen["effect"] &&
        component["header"] == chosen["header"] && component["packages"] == selection["packages"])
      ++packages_match;
  check(packages_match == 1, "Desktop selected link packages differ from the catalog");
  for (const auto *direction : {"input","output"}) {
    unsigned matches = 0;
    for (const auto &port : ports)
      if (port["direction"] == direction && port["provider"] == chosen["brick"] && port["binding"] == chosen["id"] &&
          port["contract_hash"] == selection["contract_sha256"] &&
          observed_port_matches(port, task[direction], chosen[direction == std::string_view("input") ? "from" : "to"]))
        ++matches;
    check(matches == 1, "Desktop selected provider lacks the exact reviewed semantic port");
  }

  auto receipt = acquisition_receipt(row.gap);
  receipt["gap_sha256"] = row.entry["gap"]["sha256"];
  receipt["disposition"] = "qualified_provider_proposed";
  receipt["reviewed_catalog_sha256"] = catalog_pin;
  receipt["proposed_catalog_sha256"] = catalog_pin;
  receipt["proposed_providers"] = array({candidate});
  receipt["consumer_decision_sha256"] = decision_ref["sha256"];
  receipt["inventory"] = gap_inventory(package, task, rows, contracts, ports, files);
  receipt["review_scope"] = "One verified desktop action and an exact previously selected binding on the reviewed catalog.";
  receipt["reason"] = "A sealed desktop selection supports the same action and typed lookup. Main owns retry and gap closure.";
  receipt["desktop_selection"] = object({{"schema","brick-miner.desktop-provider-return/1"},
      {"action",action},{"producer_export",row.entry},{"producer_proofs",row.producer_proofs},
      {"lookup_task_sha256",task_pin},{"origin_verification",row.verification},{"reviewed_binding",selection},
      {"lookup_task",task_ref},{"decision",decision_ref},{"report",registration["report"]},
      {"scorecard",registration["scorecard"]},{"specification",specification},
      {"source",source},{"program",program},{"dependency_scan",trace},
      {"logical_binding_id",identity["logical_id"]},{"binding_sha256",identity["binding_sha256"]}});
  return receipt;
}

void attach_desktop_returns(const J &registry, const Path &package, const J &pin, Batch &batch) {
  const auto &policy = registry["desktop_provider_evidence"];
  check(policy.isObject() && policy.size() == 2 && policy["schema"] == "brick-miner.desktop-provider-evidence/1" &&
            policy["reports"].isArray() && policy["reports"].size() <= 8, "Invalid desktop provider evidence registry");
  batch.summary["desktop_provider_review"] = object({{"schema",policy["schema"]},{"registry_sha256",compact_hash(policy)}});
  for (const auto &registration : policy["reports"]) {
    check(registration.isObject() && registration.size() == 4 && registration["catalog_sha256"].isString() &&
              registration["report"].isObject() && registration["scorecard"].isObject() &&
              registration["specification"].isObject(),
          "Invalid registered desktop selection");
    if (registration["catalog_sha256"] != pin)
      continue;
    for (const auto &row : batch.exports) {
      if (row.verification.isNull())
        continue;
      auto receipt = desktop_return(package, pin, registration, row);
      if (!receipt.isNull())
        check(batch.desktop_returns.emplace(row.evidence_key, std::move(receipt)).second,
              "Ambiguous registered desktop selections for this gap");
    }
  }
}

J header_comparison_coverage(const J &nomination) {
  auto results = array();
  for (const auto *group : {"pending_families", "empty_searches"})
    for (const auto &search : nomination[group]) {
      const auto &packet = search["packet"], &policy = packet["source"];
      if (!policy.isMember("public_header") && !policy.isMember("public_headers"))
        continue;
      const Path package = nomination["comparison_package"].asString();
      const auto manifest_bytes = bytes(package / "manifest.json");
      const auto &pin = nomination["comparison_manifest_sha256"];
      check(pin.isString() && sha(manifest_bytes) == pin.asString(), "Public header comparison catalog pin mismatch");
      const auto files = parse(manifest_bytes)["files"];
      const auto load_member = [&](const std::string &name) {
        check(files[name].isString(), "Missing public header comparison member: " + name);
        return pinned_json(package, object({{"path",name},{"sha256",files[name]}}));
      };
      const auto contracts = load_member("contracts.json");
      const auto raw = load_member("bundle/providers/contracts.json")["providers"];
      const auto ports = files.isMember("semantic-ports.json") ? load_member("semantic-ports.json") : array();
      const auto &task = packet["typed_task"];
      auto bindings = array();
      unsigned exact = 0;
      for (const auto &contract : contracts) {
        const auto &source = contract["source"];
        if (source["id"] != policy["source_id"] || source["archive_sha256"] != policy["package"]["sha256"] ||
            contract["qualification"]["level"] != "ordinary-emission-tested")
          continue;
        const auto &iface = contract["interface"];
        const auto row = select_binding(raw, contract["capability_id"].asString(), contract["provider_id"].asString(),
                                        iface["structural_input"].asString(), iface["structural_output"].asString());
        const auto binding = file_binding_identity(row, package / "bundle");
        const auto contract_pin = sha(dump(contract));
        check(iface["callable"] == row["call"] && source["implementation_sha256"] == binding["header_sha256"],
              "Public header comparison contract differs from its implementation");
        auto semantics = object();
        for (const auto &port : ports)
          if (port["provider"] == row["brick"] && port["binding"] == row["id"]) {
            const auto direction = port["direction"].asString();
            check((direction == "input" || direction == "output") && !semantics.isMember(direction) &&
                      port["contract_hash"] == contract_pin, "Crossed public header comparison port evidence");
            semantics[direction] = port;
          }
        const bool matches = observed_port_matches(semantics["input"], task["input"], row["from"]) &&
                             observed_port_matches(semantics["output"], task["output"], row["to"]) &&
                             iface["parameters"] == task["parameters"];
        exact += matches;
        bindings.append(object({{"binding_id",row["id"]},{"component_id",row["brick"]},{"callable",row["call"]},
            {"logical_id",binding["logical_id"]},{"binding_sha256",binding["binding_sha256"]},
            {"contract_sha256",contract_pin},{"implementation_sha256",binding["header_sha256"]},
            {"ports",semantics},{"matches_typed_provider_ports",matches}}));
      }
      results.append(object({{"gap_id",packet["gap_id"]},{"origin_catalog_sha256",packet["catalog_sha256"]},
          {"comparison_manifest_sha256",pin},{"source_id",policy["source_id"]},
          {"scope","ordinary_compatibility_bindings_from_the_same_signed_archive"},
          {"contracts_sha256",files["contracts.json"]},{"semantic_ports_sha256",files["semantic-ports.json"]},
          {"qualified_bindings",bindings},{"matching_typed_provider_ports",exact}}));
    }
  return results;
}

std::string discovery_override(const J &summary) {
  return summary.isMember("producer_module") ? summary["module"].asString() : std::string();
}

Batch checked_frozen_batch(const J &registry, const J &nomination, const J &input, bool recorded_v1 = false) {
  const auto &summary = nomination["gap_batch"];
  const auto registered = summary.isMember("source_selection");
  auto batch = checked_batch(registry, input, summary["schema"] == pickup_schema, discovery_override(summary),
      registered ? SourceSelection::registered_sources : SourceSelection::producer, recorded_v1);
  if (summary.isMember("desktop_provider_review")) {
    check(registered && summary["schema"] == pickup_schema, "Desktop return requires registered producer pickup");
    attach_desktop_returns(registry, nomination["comparison_package"].asString(),
        nomination["comparison_manifest_sha256"], batch);
  }
  if (registered)
    select_registered_modules(registry, batch);
  return batch;
}

J replace_gap_plan(J successor, J fields) {
  successor.removeMember("empty_searches");
  successor.removeMember("acquisition_receipts");
  for (const auto &key : fields.getMemberNames())
    successor[key] = std::move(fields[key]);
  attach_gap_comparison_coverage(successor);
  return successor;
}
} // namespace

J plan_gap_nominations(const J &registry, const Path &batch, const std::string &pin,
                       const std::string &discovery_module) {
  const auto relative = fs::canonical(batch).lexically_relative(fs::canonical(experiment_root()));
  return plan_verified_nominations(checked_batch(registry,
      object({{"path",relative.generic_string()},{"sha256",pin}}), false, discovery_module, SourceSelection::producer, false));
}

J plan_producer_gap_nominations(const J &registry, const Path &root, const std::string &discovery_module,
                                const Path &comparison, const std::string &comparison_pin) {
  const auto automatic = discovery_module.empty();
  auto batch = checked_batch(registry, discover_producer_reports(root), true, discovery_module,
      automatic ? SourceSelection::registered_sources : SourceSelection::producer, false);
  if (automatic) {
    attach_desktop_returns(registry, comparison, comparison_pin, batch);
    select_registered_modules(registry, batch);
  }
  return plan_verified_nominations(std::move(batch));
}

J plan_producer_gap_update(const J &registry, const J &previous) {
  const auto &summary = previous["gap_batch"];
  check(summary["schema"] == pickup_schema, "Pickup requires a frozen producer-root queue");
  const auto &original = summary["input"];
  const auto current = discover_producer_reports(checked_producer_root(original["root"].asString()));
  const auto &reports = current["reports"];
  for (const auto &report : original["reports"])
    check(std::find(reports.begin(), reports.end(), report) != reports.end(),
          "Frozen producer report is missing or changed: " + report["path"].asString());
  if (current == original)
    return {};
  return replace_gap_plan(previous,
      plan_verified_nominations(checked_frozen_batch(registry, previous, current), previous));
}

void attach_gap_comparison_coverage(J &nomination) {
  auto coverage = header_comparison_coverage(nomination);
  if (!coverage.empty())
    nomination["comparison_coverage"] = std::move(coverage);
}

bool has_recorded_desktop_v1_verifier(const J &registry, const J &nomination) {
  const auto &legacy = registry["gap_verifiers"]["desktop-qt-requirements"]["checker"]["sha256"];
  const auto &exports = nomination["gap_batch"]["exports"];
  return legacy.isString() && std::any_of(exports.begin(), exports.end(), [&](const auto &row) {
    const auto &proof = row["desktop_verification"];
    return proof["schema"] == verifier_v1 && proof["checker_sha256"] == legacy;
  });
}

J revalidate_desktop_v1_nominations(const J &registry, const J &previous) {
  check(has_recorded_desktop_v1_verifier(registry, previous), "Queue lacks recorded legacy verifier provenance");
  const auto &summary = previous["gap_batch"];
  return replace_gap_plan(previous, plan_verified_nominations(checked_frozen_batch(registry, previous, summary["input"]),
      previous, SearchReplay::revalidate_v1));
}

void verify_gap_nominations(const J &registry, const J &nomination) {
  const auto &summary = nomination["gap_batch"];
  const auto verified = plan_verified_nominations(checked_frozen_batch(registry, nomination, summary["input"],
      has_recorded_desktop_v1_verifier(registry, nomination)), nomination, SearchReplay::verify);
  for (const auto *field : {"gap_batch", "pending_families", "empty_searches", "acquisition_receipts"})
    check(nomination.isMember(field) == verified.isMember(field) && dump(nomination[field]) == dump(verified[field]),
          "Frozen gap batch differs from verified exports: " + std::string(field));
  const auto coverage = header_comparison_coverage(nomination);
  check(coverage.empty() ? !nomination.isMember("comparison_coverage")
                         : dump(nomination["comparison_coverage"]) == dump(coverage),
        "Frozen public header comparison coverage changed");
}
} // namespace v5
