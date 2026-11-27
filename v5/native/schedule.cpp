#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <algorithm>
#include <set>

namespace v5 {
namespace {
const std::string operation = "parallel_layers";
const std::string source_id = "retained-dependency-waves";

J failure(const std::string &message) {
  return object({{"error", "invalid_argument"}, {"message", message}});
}

J ready_wave_reference(const J &graph) {
  const auto names = graph.getMemberNames();
  for (const auto &name : names)
    for (const auto &prerequisite : graph[name])
      if (!graph.isMember(prerequisite.asString()))
        return failure("Unknown prerequisite");

  std::set<std::string> completed;
  auto waves = array();
  while (completed.size() < names.size()) {
    Strings ready;
    for (const auto &name : names) {
      const auto &dependencies = graph[name];
      if (!completed.contains(name) &&
          std::all_of(dependencies.begin(), dependencies.end(), [&](const J &dep) {
            return completed.contains(dep.asString());
          }))
        ready.push_back(name);
    }
    if (ready.empty())
      return failure("Dependency cycle");
    std::sort(ready.begin(), ready.end());
    waves.append(string_array(ready));
    completed.insert(ready.begin(), ready.end());
  }
  return object({{"expected", waves}});
}

J pinned_json(const J &ref) {
  const auto raw = bytes(project_file(runs, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "Changed schedule input " + ref["path"].asString());
  return parse(raw);
}

J requirement(const std::string &effect) {
  return object({{"outcome", effect}, {"parameters", object()}, {"uncovered", array()}});
}

J schedule_cases(const J &fixture, const J &ref, const J &report) {
  const auto schedule = report["existing_json_schedule"];
  const auto root = ref["input_root"].asString();
  auto cases = array();
  for (const std::string label : {"acyclic", "cyclic"}) {
    const auto sample = schedule[label];
    const auto raw = bytes(project_file(runs, root + "/" + label + "/input"));
    check(sha(raw) == sample["input_sha256"].asString() && sample["passed"] == true,
          "Changed archived schedule graph " + label);
    auto test = object({{"name", "archived-" + label}, {"input", raw}});
    if (label == "acyclic") {
      check(sample["expected"] == sample["actual"], "Changed archived ready waves");
      test["expected"] = parse(sample["expected"][0u].asString());
    } else {
      check(sample["exit"] == 1 && sample["actual"] == array({J()}),
            "Changed archived cycle rejection");
      test["error"] = "invalid_argument";
      test["message"] = "Dependency cycle";
    }
    cases.append(test);
  }
  for (const auto &test : fixture["cases"])
    cases.append(test);
  return cases;
}

J direct_schedule(const Path &stage, const Path &work, const Path &exe, const J &cases) {
  Strings command{"g++-15", "-std=c++17", "-O1", "-I", stage / "original/headers",
                 stage / "client.cpp", "-o", exe};
  append(command, flags({"jsoncpp"}));
  run(command);
  auto direct = array();
  for (const auto &test : cases) {
    const auto name = test["name"].asString();
    const auto graph = parse(test["input"].asString());
    const auto expected = test.isMember("expected")
        ? object({{"expected", test["expected"]}}) : failure(test["message"].asString());
    check(ready_wave_reference(graph) == expected,
          "Independent readiness scan disagrees with " + name);
    const auto first = observe_json_file(exe, work / "direct" / name, test, JsonFileProbe::direct_reader);
    check(first == observe_json_file(exe, work / "direct-repeat" / name, test, JsonFileProbe::direct_reader),
          "Schedule did not reproduce " + name);
    direct.append(first);
  }
  return object({{"processes_per_case", 2}, {"cases", direct}});
}

J ordinary_schedule(const Path &work, const Path &bundle, const J &raw,
                     const J &cases, const J &sibling) {
  const auto goal = spec_for("application/json", "application/json", requirement(operation));
  const auto chain = array({"read_named_sets", "schedule", "write_nested_lists"});
  const auto baseline = emit_json_file_suite(work, verified_base(), "baseline", goal, chain, cases);
  const auto staged = emit_json_file_suite(work, bundle, "staged", goal, chain, cases);
  check(baseline == staged, "Retained schedule differs between catalog arms");
  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), raw));
  const auto removed = plan(cut, goal, work / "removed");
  check(removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
            removed["providers"].isArray() && removed["providers"].empty() &&
            removed["gaps"]["r"].asString().find(operation) != std::string::npos,
        "Exact schedule removal left an unexpected plan");
  const auto sibling_goal = spec_for("application/json", "application/json", requirement("named_sets"));
  const auto remaining = emit_json_file_suite(
      work, cut, "remaining-graph-io", sibling_goal,
      array({"named_sets", "write_named_sets"}), array({sibling}));
  return object({{"spec", goal}, {"baseline", baseline}, {"staged", staged},
                 {"removed", object({{"gaps", removed["gaps"]},
                                      {"bundle_sha256", digest(cut / "SHA256SUMS")}})},
                 {"remaining_graph_io", remaining}});
}

J saved_schedule_use(const Path &work, const Path &bundle, const J &job,
                      const J &report, const J &raw) {
  const auto archived = pinned_json(job["saved_interpretation"]);
  const auto request = report["requests"]["H085"];
  const auto role = archived["roles"][0u];
  const auto req = role["requirement"];
  check(archived["input_type"] == "text/tab-separated-values" && archived["roles"].size() == 1 &&
            role["output_type"] == "application/json" && !req["uncovered"].empty() &&
            req["operations"] == array({object({{"outcome", operation}, {"parameters", object()}})}) &&
            request["arms"]["archived"]["spec_sha256"] == job["saved_interpretation"]["sha256"],
        "Changed archived H085 scheduling interpretation");
  const auto prior = request["arms"]["archived"]["roles"]["0"];
  const auto archived_step = object({{"provider", raw["id"]}, {"from", raw["from"]}, {"to", raw["to"]}});
  check(prior["status"] == "partial" && prior["steps"][1u] == archived_step,
        "Archived H085 did not bind the exact scheduler");
  const auto goal = spec_for("text/tab-separated-values", "application/json", req);
  const auto fresh = plan(bundle, goal, work / "saved-h085");
  check(fresh["providers"].size() == 1 && fresh["interpretation_errors"].empty() &&
            fresh["clarifications"].empty(),
        "H085 schedule replay no longer has a single partial route");
  const auto &p = fresh["providers"][0u];
  const auto &gaps = p["typed_gaps"];
  check(p["status"] == prior["status"] && p["plan"]["steps"] == prior["steps"] &&
            p["uncovered"] == prior["uncovered"] && gaps == prior["typed_gaps"] &&
            gaps.size() == 1 && gaps[0u]["from"] == "in:text/tab-separated-values" &&
            gaps[0u]["to"] == raw["from"], "H085 scheduling replay changed its input gap");
  return object({{"request", "H085"}, {"saved_interpretation", job["saved_interpretation"]},
                 {"steps", p["plan"]["steps"]}, {"typed_gaps", gaps}, {"uncovered", p["uncovered"]},
                 {"archived_scores", request["archived_scores"]},
                 {"supplied_reachability_scores", request["arms"]["fixed"]["scores"]}});
}
} // namespace

Path qualify_schedule(const Path &package, const std::string &pin, const Path &registry,
                      const std::string &registry_pin) {
  verify(package, pin);
  const auto src = sources()[source_id];
  const auto job = retained_binding_job(registry, "schedule", registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", "schedule") &&
            job["source"] == source_id && job["route"] == "direct" &&
            job["stream"] == "foundational" && job["tests"] == "v5/fixtures/schedule.json",
        "Unapproved or changed scheduler source or job");
  const auto bundle = package / "bundle";
  const auto defs = load(bundle / "providers/contracts.json");
  const auto raw = select_binding(defs["providers"], operation, "d82", "prerequisites", "layers");
  const auto identity = file_binding_identity(raw, bundle);
  const auto priority = pinned_json(job["priority"]);
  const auto &selected = priority["needs_evidence_with_saved_interpretation_use"][0u];
  const auto &rows = priority["active_bindings"];
  const auto found = std::find_if(rows.begin(), rows.end(), [&](const J &entry) {
    return entry["ledger_revision"] == selected["ledger_revision"];
  });
  check(priority["catalog_sha256"] == pin && selected["binding"] == identity["key"] &&
            selected["requests"] == array({"H085"}) && found != rows.end() &&
            (*found)["disposition"] == "pending-qualification" &&
            (*found)["binding"]["key"] == identity["key"] &&
            (*found)["binding"]["binding_sha256"] == identity["binding_sha256"] &&
            (*found)["binding"]["header_sha256"] == identity["header_sha256"] &&
            raw["id"] == "schedule" && raw["call"] == job["callable"] &&
            raw["call"] == src["symbols"][0u] && !raw.isMember("args") &&
            defs["outcomes"][operation]["parameters"] == object(),
        "Schedule differs from the reviewed priority, binding or ABI");

  const auto work = fresh_run("v5-schedule"), stage = work / ".stage";
  const auto scratch = work / ".test-programs";
  fs::create_directory(scratch);
  auto source = retained_source(stage, source_id, "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  check(identity["header_sha256"] == digest(stage / "original/headers/dependency_waves.hpp"),
        "Schedule differs from the retained header");
  const auto metadata = archive_member(src, src["documentation"].asString());
  check(sha(metadata) == src["documentation_sha256"].asString(),
        "Changed archived schedule declaration");
  const auto original = parse(metadata);
  check(std::count(original["providers"].begin(), original["providers"].end(), raw) == 1 &&
            original["outcomes"][operation] == defs["outcomes"][operation],
        "Current schedule registration differs from upstream");
  const auto examples = archive_member(src, src["examples"].asString());
  check(sha(examples) == src["examples_sha256"].asString() &&
            examples.find("auto waves = unllm::dependency_waves(") != std::string::npos,
        "Changed upstream schedule example");
  source["binding"] = raw;
  source["declaration"] = original["outcomes"][operation];
  source["job"] = job;
  write(stage / "source.json", source);
  for (const auto &[from, to] : std::map<std::string, std::string>{
           {"schedule.json", "spec.json"}, {"schedule-client.cpp", "client.cpp"},
           {"schedule-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto fixture = load(stage / "spec.json");
  const auto report = pinned_json(job["replay"]);
  check(fixture["binding"] == identity["key"] && report["parent_manifest_sha256"] == pin &&
            report["existing_json_schedule"]["chain"] ==
                array({"read_named_sets", "schedule", "write_nested_lists"}),
        "Schedule fixture or replay differs from the parent");
  const auto cases = schedule_cases(fixture, job["replay"], report);
  const auto tools = file_qualification_tools();
  const auto exe = scratch / "direct";
  write(stage / "standalone.json", direct_schedule(stage, work, exe, cases));
  write(stage / "integration.json", ordinary_schedule(work, bundle, raw, cases, fixture["graph_io"]));
  write(stage / "saved-use.json", saved_schedule_use(work, bundle, job, report, raw));
  check(tools == file_qualification_tools(), "Schedule qualification toolchain changed");
  write(stage / "environment.json", path_client_environment(exe, tools));
  const auto contract = file_contract(stage, package, identity, src, stage / "sources.json");
  return seal_file_qualification(work, package, pin, array({identity}), 0, contract);
}
} // namespace v5
