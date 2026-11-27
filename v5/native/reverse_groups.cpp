#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <algorithm>

namespace v5 {
namespace {
constexpr auto target = "reverse_groups";

void check_priority(const J &ref, const std::string &pin, J identity) {
  const auto raw = bytes(project_file(runs, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "Changed group reversal priority ledger");
  const auto report = parse(raw);
  const auto &rows = report["active_bindings"];
  identity.removeMember("contract_sha256");
  identity.removeMember("qualification");
  const auto matches = std::count_if(rows.begin(), rows.end(), [&](const J &row) {
    return row["binding"] == identity && row["ledger_revision"] == ref["ledger_revision"] &&
           row["disposition"] == "pending-qualification" &&
           row["saved_interpretation_requests"].empty() && row["supplied_requests"].empty();
  });
  check(report["catalog_sha256"] == pin && report["needs_evidence_with_saved_interpretation_use"].empty() &&
            matches == 1, "Group reversal differs from the selected pending binding");
}

J dependency(const Path &package, const std::string &pin, const J &scope, const J &raw) {
  const auto identity = file_binding_identity(raw, package / "bundle");
  auto exact = identity["key"];
  exact["binding_sha256"] = identity["binding_sha256"];
  exact["header_sha256"] = identity["header_sha256"];
  return review_binding_stage(package, pin, scope, exact);
}

J goal(const std::string &input, const std::string &operation) {
  return spec_for(input, "application/json", object({{"outcome", operation},
                  {"parameters", object()}, {"uncovered", array()}}));
}

J ordinary(const Path &work, const Path &bundle, const J &raw, const J &fixtures,
           const J &reference) {
  const auto spec = goal("application/json", "reverse_order");
  const auto chain = array({"read_nested_lists", target, "write_nested_lists"});
  const auto baseline = emit_json_file_suite(work, verified_base(), "baseline", spec,
                                             chain, fixtures["groups"]);
  const auto staged = emit_json_file_suite(work, bundle, "staged", spec, chain, fixtures["groups"]);
  check(baseline == staged && baseline == reference["baseline"],
        "Group reversal no longer reproduces the pinned alias composition");
  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), raw));
  const auto removed = plan(cut, spec, work / "removed");
  const auto &fallback = removed["providers"][0u];
  const auto &gaps = fallback["typed_gaps"];
  const auto &steps = fallback["plan"]["steps"];
  check(removed["providers"].size() == 1 && removed["gaps"].empty() &&
            removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
            fallback["status"] == "partial" && fallback["uncovered"].empty() && gaps.size() == 1 &&
            gaps[0u]["from"] == "in:application/json" && gaps[0u]["to"] == "strings" &&
            steps == array({object({{"from", "in:application/json"}, {"to", "strings"}}),
                            object({{"from", "strings"}, {"to", "strings"}, {"provider", "reverse_order"}}),
                            object({{"from", "strings"}, {"to", "out:application/json"}, {"provider", "write_texts"}})}),
        "Exact layers reversal removal did not isolate the incomplete flat fallback");
  const auto canonical = emit_json_file_suite(work, cut, "remaining-round-trip",
      goal("application/json", "nested_lists"), array({"nested_lists", "write_nested_lists"}),
      array({fixtures["round_trip"]}));
  const auto strings = emit_json_file_suite(work, cut, "remaining-flat-reversal",
      goal("text/plain", "reverse_order"), array({"read_lines", "reverse_order", "write_texts"}),
      array({fixtures["strings"]}));
  return object({{"baseline", baseline}, {"staged", staged},
                 {"removed", object({{"status", fallback["status"]}, {"steps", steps}, {"typed_gaps", gaps},
                                     {"bundle_sha256", digest(cut / "SHA256SUMS")}})},
                 {"remaining_round_trip", canonical}, {"remaining_flat_reversal", strings}});
}

J standalone(const Path &stage, const Path &exe, const J &cases) {
  Strings command{"g++-15", "-std=c++17", "-fPIC", "-O1",
                  "-I", stage / "original/headers", "-I", stage / "original/providers",
                  stage / "client.cpp", "-o", exe};
  append(command, flags({"Qt6Core", "jsoncpp"}));
  run(command);
  auto names = array();
  for (const auto &test : cases)
    names.append(test["name"]);
  const auto expected = object({{"fixed", names}, {"finite_cases", 341},
                                {"identity_rejected", 300}, {"inner_reversal_rejected", 310}});
  const auto observe = [&] {
    const auto observed = execute(sandbox(exe, {}), {.input = dump(cases), .seconds = 20,
                                                     .probe_limits = true});
    check(observed.status == 0, "Standalone group reversal oracle failed: " + observed.err);
    return parse(observed.out);
  };
  const auto first = observe();
  check(first == expected && observe() == first, "Group reversal observations or repeat differ");
  return object({{"fresh_processes", 2}, {"observations", first}});
}
} // namespace

Path qualify_reverse_groups(const Path &package, const std::string &pin,
                             const Path &registry, const std::string &registry_pin) {
  verify(package, pin);
  const auto src = sources()["retained-text-measures"];
  const auto job = retained_binding_job(registry, target, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", target) &&
            job["source"] == src["id"] && job["route"] == "direct" &&
            job["stream"] == "foundational" && !job["approval_reference"].asString().empty(),
        "Unapproved or changed group reversal job");
  const auto bundle = package / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  const auto raw = select_binding(rows, "reverse_order", "x10", "layers", "layers");
  const auto identity = file_binding_identity(raw, bundle);
  check(raw["id"] == target && raw["header"] == "text_ops.hpp" &&
            job["callable"] == raw["call"] && raw["args"] == array(),
        "Unexpected exact group reversal binding");
  check_priority(job["priority"], pin, identity);

  auto reader = select_binding(rows, "nested_lists", "x03", "in:application/json", "layers");
  reader["id"] = "read_nested_lists";
  reader.removeMember("effect");
  const auto reader_proof = dependency(package, pin, job["reader"], reader);
  const auto writer = object({{"id", "write_nested_lists"}, {"brick", "j85"},
                              {"header", "structure.hpp"}, {"call", "bricks::save_groups"},
                              {"args", array()}, {"from", "layers"}, {"to", "out:application/json"}});
  const auto writer_proof = dependency(package, pin, job["writer"], writer);
  const auto reader_stage = project_file(runs, job["reader"]["manifest"].asString()).parent_path();
  const auto previous = load(reader_stage / "source.json");
  check(previous["preflight"]["transform"] == identity && previous["pipeline"] == writer_proof,
        "Pinned reader used a different transform or sink");
  const auto prior_fixtures = load(reader_stage / "alias-fixtures.json");
  const auto prior_trial = load(reader_stage / "integration.json");
  const auto tools = file_qualification_tools();
  const auto prior_environment = load(reader_stage / "environment.json");
  for (const auto &key : tools.getMemberNames())
    check(tools[key] == prior_environment[key], "Changed group reversal toolchain: " + key);
  check(digest("/usr/lib/libQt6Core.so.6") == prior_environment["qt_core_sha256"].asString() &&
            run({"pkg-config", "--modversion", "pugixml"}) ==
                prior_environment["pugixml_version"].asString(),
        "Changed group reversal pipeline runtime");

  const auto work = fresh_run("v5-reverse-groups"), stage = work / ".stage";
  fs::create_directory(work / ".test-programs");
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  for (const auto &file : source["unchanged_members"].getMemberNames())
    check(digest(bundle / file) == source["unchanged_members"][file][1u].asString(),
          "Group reversal source closure differs from its archive: " + file);
  const auto docs = archive_member(src, src["documentation"].asString());
  check(sha(docs) == src["documentation_sha256"].asString() &&
            docs.find("reverse_order|strings|strings|bricks::reversed||") != std::string::npos,
        "Archived reverse-order operation changed");
  const auto &registration = job["registration"];
  const auto registration_text = run({"git", "-C", main_repo, "show",
      registration["revision"].asString() + ":" + registration["path"].asString()});
  check(sha(registration_text) == registration["sha256"].asString() &&
            registration_text.find(
                "adapter(\"reverse_order\", \"reverse_groups\",\n"
                "            fields({{\"from\", \"layers\"}, {\"to\", \"layers\"}}), true);") != std::string::npos,
        "Changed archived layers registration");
  source["job"] = job;
  source["binding"] = raw;
  source["reader"] = reader_proof;
  source["writer"] = writer_proof;
  source["usage"] = registration;
  write(stage / "source.json", source);

  for (const auto &[from, to] : std::map<std::string, std::string>{
           {job["tests"].asString(), "spec.json"}, {"v5/fixtures/reverse-groups-client.cpp", "client.cpp"},
           {"v5/fixtures/reverse-groups-annotation.json", "annotation.json"}}) {
    const auto raw_fixture = bytes(project_file(root, from));
    check(sha(raw_fixture) == job["fixture_files"][to].asString(),
          "Changed group reversal fixture: " + from);
    save(stage / to, raw_fixture);
  }
  const auto tests = load(stage / "spec.json");
  check(tests["binding"] == identity["key"], "Group reversal fixture has the wrong binding");
  const auto fixtures = object({{"groups", prior_fixtures["reverse_groups"]},
                                {"round_trip", prior_fixtures["nested_lists"]},
                                {"strings", tests["strings_control"]}});
  write(stage / "integration-fixtures.json", fixtures);
  const auto exe = work / ".test-programs/direct";
  write(stage / "standalone.json", standalone(stage, exe, tests["fixed"]));
  write(stage / "integration.json", ordinary(work, bundle, raw, fixtures, prior_trial));
  check(tools == file_qualification_tools(), "Group reversal tools changed during qualification");
  auto env = path_client_environment(exe, tools);
  env["qt_core_sha256"] = prior_environment["qt_core_sha256"];
  env["pugixml_version"] = prior_environment["pugixml_version"];
  write(stage / "environment.json", env);
  auto contract = file_contract(stage, package, identity, src, stage / "sources.json");
  contract["qualification"]["scope"] =
      "Detached evidence for the exact layers specialization on the pinned parent. "
      "Direct byte-preservation and bounded double reversal, plus JSON pipeline fixtures.";
  contract["fingerprint"]["scope"] = "Native direct calls with the bounded four-group alphabet and fixed values.";
  validate(contract, load(package / "contract.schema.json"));
  return seal_file_qualification(work, package, pin, array({identity}), 0, contract);
}
} // namespace v5
