#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <algorithm>
#include <map>

namespace v5 {
namespace {
J goal(const std::string &operation, const J &parameters) {
  return spec_for("text/plain", "application/json",
                  object({{"outcome", operation}, {"parameters", parameters},
                          {"uncovered", array()}}));
}

J ordinary(const Path &work, const Path &base, const Path &bundle,
           const J &binding, const J &fixture) {
  const auto operation = binding["id"].asString();
  std::map<Json::UInt64, J> cases_by_count;
  for (const auto &test : fixture["cases"])
    if (!test.get("standalone_only", false).asBool())
      cases_by_count[test["count"].asUInt64()].append(test);

  const auto chain = array({"read_lines", operation, "write_texts"});
  auto trials = array();
  const auto removal_bundle = work / "control-bundle";
  write_tree(removal_bundle, remove_binding(read_tree(bundle), binding));
  for (const auto &[count, cases] : cases_by_count) {
    const auto label = std::to_string(count);
    const auto spec = goal(operation, object({{"count", cases[0]["count"]}}));
    auto tests = sequence_requirements(cases, "expected")["cases"];
    auto trial = object({{"count", cases[0]["count"]}, {"goal", spec}, {"cases", tests}});
    for (const auto &[arm, catalog] : std::map<std::string, Path>{
             {"baseline", base}, {"staged", bundle}}) {
      const auto dest = work / arm / label;
      const auto exe = work / ".test-programs" / (arm + "-" + label);
      auto compiled = complete_file_plan(catalog, dest, spec, chain);
      build_emission(compiled, dest, exe, "g++-15");
      trial[arm] = object({{"source_sha256", digest(dest / "component.hpp")},
                           {"program_sha256", digest(exe)},
                           {"outcomes", ordinary_file_probes(exe, dest, tests)}});
    }
    check(trial["baseline"] == trial["staged"],
          "retained sequence selection differs between catalog arms");
    const auto removed = plan(removal_bundle, spec, work / "removed" / label);
    check(removed["providers"].isArray() && removed["providers"].empty() &&
              removed["interpretation_errors"].empty() &&
              removed["clarifications"].empty() &&
              removed["gaps"]["r"].asString().find(operation) != std::string::npos,
          "exact sequence selection removal left a complete plan");
    trial["removed_gaps"] = removed["gaps"];
    trials.append(trial);
  }

  auto invalid = array();
  for (const auto &test : fixture["invalid_parameters"]) {
    const auto name = test["name"].asString();
    const auto spec = goal(operation, test["parameters"]);
    const auto rejected = plan(bundle, spec, work / "invalid" / name);
    for (const auto &candidate : rejected["providers"])
      check(candidate["status"] != "complete", "unexpected plan for invalid count " + name);
    invalid.append(object({{"name", name}, {"goal", spec},
                            {"interpretation_errors", rejected["interpretation_errors"]},
                            {"clarifications", rejected["clarifications"]},
                            {"gaps", rejected["gaps"]}}));
  }
  auto receipt = object({{"chain", chain}, {"trials", trials}, {"invalid_parameters", invalid},
                         {"removed_bundle_sha256", digest(removal_bundle / "SHA256SUMS")}});
  if (operation == "last_items") {
    const auto dir = work / "prefix-sibling", exe = work / ".test-programs/prefix-sibling";
    const auto &sibling = fixture["prefix_sibling"];
    const auto spec = goal("first_items", object({{"count", sibling["count"]}}));
    const auto sequence = array({"read_lines", "first_items", "write_texts"});
    const auto emitted = complete_file_plan(removal_bundle, dir, spec, sequence);
    build_emission(emitted, dir, exe, "g++-15");
    const auto tests = sequence_requirements(array({sibling}), "expected")["cases"];
    receipt["remaining_prefix_sibling"] =
        object({{"chain", sequence}, {"program_sha256", digest(exe)},
                {"outcomes", ordinary_file_probes(exe, dir, tests)}});
  }
  return receipt;
}

J suffix_selection(const J &job, const J &binding, const std::string &pin) {
  const auto ref = job["priority"];
  const auto raw = bytes(project_file(runs, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "Suffix qualification priority pin changed");
  const auto report = parse(raw);
  const auto &selected = report["needs_evidence_with_saved_interpretation_use"][0u];
  const auto &rows = report["active_bindings"];
  const auto match = std::find_if(rows.begin(), rows.end(), [&](const J &row) {
    return row["ledger_revision"] == selected["ledger_revision"];
  });
  check(report["catalog_sha256"] == pin && selected["binding"] == binding["key"] &&
            match != rows.end() && (*match)["binding"]["key"] == binding["key"] &&
            (*match)["binding"]["binding_sha256"] == binding["binding_sha256"] &&
            (*match)["binding"]["header_sha256"] == binding["header_sha256"] &&
            (*match)["disposition"] == "pending-qualification",
        "Suffix binding differs from the reviewed migration priority");
  return object({{"selected", selected}, {"priority", ref}});
}

Path qualify_items(const Path &package, const std::string &pin,
                   const Path &registry, const std::string &registry_pin,
                   bool suffix) {
  verify(package, pin);
  const std::string operation = suffix ? "last_items" : "first_items";
  const std::string fixture_name = suffix ? "last-items" : "first-items";
  const auto src = sources()["retained-first-items"];
  const auto job = retained_binding_job(v5_root() / "sources.json", operation);
  check(src["approval"] == "local-pilot" &&
            src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job["source"] == src["id"] && job["stream"] == "foundational" &&
            job["route"] == "direct" && job["tests"] == "v5/fixtures/" + fixture_name + ".json",
        "unapproved sequence selection archive or job");
  const auto work = fresh_run("v5-" + fixture_name), stage = work / ".stage",
             scratch = work / ".test-programs",
             bundle = package / "bundle", base = verified_base();
  fs::create_directory(scratch);
  save_file_registry(stage, src, registry, registry_pin);
  check(retained_binding_job(stage / "sources.json", operation) == job,
        "changed sequence selection qualification job");
  const auto defs = load(bundle / "providers/contracts.json");
  const auto row = select_binding(defs["providers"], operation,
                                  suffix ? "x18" : "x17", "strings", "strings");
  const auto record = file_binding_identity(row, bundle);
  const auto &outcome = defs["outcomes"][operation];
  check(row["id"] == operation && row["call"] == job["callable"] && row["args"] == array({"count"}) &&
            outcome["parameters"] == object({{"count", "column"}}),
        "sequence selection binding or parameter type differs");
  if (suffix) {
    write(stage / "selection.json", suffix_selection(job, record, pin));
  } else {
    const auto priority = rank_job_usage(job);
    const auto selection = select_ranked_scope(package, pin, priority, job);
    const auto &selected = selection["selected"];
    check(selected["binding_id"] == operation && selected["component_id"] == row["brick"] &&
              selected["binding_sha256"] == record["binding_sha256"] &&
              selected["header_sha256"] == record["header_sha256"],
          "first-items qualification differs from ranked binding");
    write(stage / "priority.json", priority);
    write(stage / "selection.json", selection);
  }
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  for (const auto &member : src["members"].getMemberNames())
    check(digest(bundle / member) == src["members"][member][1].asString(),
          "staged sequence selection header closure differs: " + member);
  const auto declaration = operation + "|strings|strings|" + row["call"].asString() +
                           "|count:column|" + outcome["meaning"].asString();
  const auto documentation = archive_member(src, src["documentation"].asString());
  check(sha(documentation) == src["documentation_sha256"].asString() &&
            documentation.find("\n" + declaration + "\n") != std::string::npos,
        "sequence selection declaration differs from the reviewed archive");
  source["binding"] = row;
  source["declaration"] = declaration;
  if (suffix)
    source["usage"] = job["priority"]["path"];
  write(stage / "source.json", source);
  for (const auto &[from, to] : std::map<std::string, std::string>{
           {fixture_name + ".json", "spec.json"}, {fixture_name + "-client.cpp", "client.cpp"},
           {fixture_name + "-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto fixture = load(stage / "spec.json");
  check(fixture["binding"] == record["key"], "sequence fixture names a different binding");
  const auto tools = file_qualification_tools();
  const auto compiler_flags = flags({"Qt6Core", "jsoncpp"});
  const auto exe = scratch / "client";
  Strings build{"g++-15", "-std=c++17", "-O1", "-fPIC", "-I",
                stage / "original/headers", "-I", stage / "original/providers",
                stage / "client.cpp", "-o", exe};
  append(build, compiler_flags);
  run(build);
  const auto command = sandbox(exe);
  RunOptions options{.input = dump(fixture), .seconds = 8, .probe_limits = true};
  const auto first = parse(run(command, options));
  check(first == parse(run(command, options)) &&
            first["cases"].size() == fixture["cases"].size() &&
            first["controls"].size() == fixture["controls"].size() &&
            first["size_t_bits"] == 64,
        "sequence selection standalone evidence did not reproduce");
  write(stage / "standalone.json",
        object({{"fresh_processes", 2}, {"calls_per_case", 2}, {"observations", first}}));
  write(stage / "integration.json", ordinary(work, base, bundle, row, fixture));
  check(file_qualification_tools() == tools, "sequence selection qualification tools changed");
  auto environment = path_client_environment(exe, tools);
  environment["client_flags"] = string_array(compiler_flags);
  write(stage / "environment.json", environment);
  auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  contract["qualification"]["scope"] = suffix
      ? "Detached suffix selection on the tested 64-bit C++17 ABI and bounded ordinary count fixtures."
      : "Detached prefix selection on the tested 64-bit C++17 ABI and bounded ordinary count fixtures.";
  validate(contract, load(package / "contract.schema.json"));
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace

Path qualify_first_items(const Path &package, const std::string &pin,
                         const Path &registry, const std::string &registry_pin) {
  return qualify_items(package, pin, registry, registry_pin, false);
}

Path qualify_last_items(const Path &package, const std::string &pin,
                        const Path &registry, const std::string &registry_pin) {
  return qualify_items(package, pin, registry, registry_pin, true);
}
} // namespace v5
