#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>

namespace v5 {
namespace {
const std::string id = "parent_paths", source_id = "retained-recursive-files";
const std::string basename_id = "basenames";

J registry_job(const Path &registry, const std::string &operation,
               const std::string &call, const std::string &fixture) {
  auto job = retained_binding_job(registry, operation);
  check(job["source"] == source_id && job["route"] == "direct" &&
            job["stream"] == "foundational" &&
            job["callable"] == call &&
            job["tests"] == "v5/fixtures/" + fixture + ".json",
        "missing or ineligible path projection job");
  return job;
}

J path_measure(const Path &work, const Path &bundle, const std::string &arm,
               const J &goal, const J &chain, const J &tests) {
  const auto dest = work / arm, exe = work / ".test-programs" / arm;
  const auto chosen = complete_file_plan(bundle, dest, goal, chain);
  build_emission(chosen, dest, exe, "g++-15");
  return object({{"chain", chain},
                 {"program_sha256", digest(exe)},
                 {"emission_sha256", digest(dest / "component.hpp")},
                 {"outcomes", ordinary_file_probes(exe, dest, tests)}});
}

J plain_goal(const std::string &operation) {
  return spec_for("text/plain", "application/json",
                  object({{"outcome", operation},
                          {"parameters", object()},
                          {"uncovered", array()}}));
}

J removed_projection(const Path &cut, const Path &dest, const J &goal,
                     const std::string &operation) {
  const auto absent = plan(cut, goal, dest);
  check(absent["interpretation_errors"].empty() && absent["clarifications"].empty() &&
            absent["providers"].isArray() && absent["providers"].empty() &&
            absent["gaps"]["r"].asString().find(operation) != std::string::npos,
        "removal did not isolate the missing path projection: " + dump(absent));
  return absent["gaps"];
}

J ordinary(const Path &work, const Path &bundle, const J &row, const J &cases,
           const J &upstream_basename) {
  const auto goal = plain_goal(id),
             probes = sequence_requirements(cases, "expected")["cases"];
  J result = object({{"spec", goal}, {"cases", probes}});
  auto measure = [&](const Path &catalog, const std::string &arm,
                     const std::string &operation, const J &tests) {
    return path_measure(work, catalog, arm, plain_goal(operation),
                        array({"read_lines", operation, "write_texts"}), tests);
  };
  result["baseline"] = measure(verified_base(), "baseline", id, probes);
  result["staged"] = measure(bundle, "staged", id, probes);
  auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), row));
  result["removed"] = object({{"gaps", removed_projection(cut, work / "removed", goal, id)},
                              {"bundle_sha256", digest(cut / "SHA256SUMS")}});
  auto witness = probes[0u];
  check(witness["json"] != upstream_basename,
        "sibling witness is indistinguishable");
  witness["json"] = upstream_basename;
  result["basename_control"] =
      measure(cut, "basename-control", "basenames", array({witness}));
  result["basename_control"]["case"] = witness;
  return result;
}

J archive_goal(const Strings &operations) {
  auto steps = array();
  for (const auto &name : operations)
    steps.append(object({{"outcome", name}, {"parameters", object()}}));
  return spec_for("application/zip", "application/json",
                  object({{"operations", steps}, {"uncovered", array()}}));
}

J ordinary_basenames(const Path &work, const Path &bundle, const J &row,
                     const J &spec, const J &job) {
  auto lines = array();
  for (const auto &test : spec["cases"])
    if (!test.get("standalone_only", false).asBool())
      lines.append(test);
  const auto witness = project_file(runs, job["zip_witness"].asString());
  check(digest(witness) == job["zip_witness_sha256"].asString(),
        "changed H051 archive witness receipt");
  const auto archives = load(witness)["witness_archives"];
  auto projected = array(), distinct = array();
  for (const auto &test : spec["archive_cases"]) {
    const auto name = test["name"].asString();
    const auto input = project_file(witness.parent_path(), name + ".zip");
    const auto raw = bytes(input);
    check(sha(raw) == test["sha256"].asString() &&
              archives[name]["sha256"] == test["sha256"],
          "changed frozen H051 archive: " + name);
    const auto hex = QByteArray::fromStdString(raw).toHex().toStdString();
    projected.append(object({{"input", hex}, {"json", test["projected"]}}));
    distinct.append(object({{"input", hex}, {"json", test["distinct"]}}));
  }
  check(spec["archive_cases"][0u]["projected"] != spec["archive_cases"][0u]["distinct"],
        "H051 witness needs distinct projection and deduplication outputs");
  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), row));
  auto compare = [&](const std::string &name, const J &goal, const J &chain, const J &tests) {
    auto baseline = path_measure(work, verified_base(), name + "-baseline", goal, chain, tests);
    const auto staged = path_measure(work, bundle, name + "-staged", goal, chain, tests);
    check(baseline == staged, "baseline and staged basename observations differ");
    return object({{"spec", goal}, {"baseline", baseline}, {"staged", staged},
                   {"case_count", tests.size()},
                   {"removed_gaps", removed_projection(cut, work / (name + "-removed"),
                                                        goal, basename_id)}});
  };

  auto result = object({{"binding_removed_bundle_sha256", digest(cut / "SHA256SUMS")},
                        {"zip_witness_sha256", job["zip_witness_sha256"]}});
  result["plain"] = compare("plain", plain_goal(basename_id),
                           array({"read_lines", basename_id, "write_texts"}),
                           sequence_requirements(lines, "expected")["cases"]);
  result["h051"] = compare("h051", archive_goal({"archive_files", basename_id, "unique_lines"}),
                          array({"op_0_archive_files_zip", "op_1_basenames",
                                 "op_2_unique_lines", "write_texts"}), distinct);
  result["projection_only"] =
      path_measure(work, bundle, "projection-only", archive_goal({"archive_files", basename_id}),
                   array({"op_0_archive_files_zip", "op_1_basenames", "write_texts"}), projected);
  return result;
}
Path qualify_path_projection(const Path &package, const std::string &pin,
                             const Path &registry, const std::string &registry_pin,
                             bool basename) {
  verify(package, pin);
  const auto &operation = basename ? basename_id : id;
  const std::string fixture = basename ? "basenames" : "parent-paths";
  const auto *call = basename ? "bricks::basename" : "bricks::parent";
  auto src = sources()[source_id];
  check(src["approval"] == "local-pilot" &&
            digest(src["archive"].asString()) == src["sha256"].asString(),
        "unapproved or changed path operations archive");
  const auto job = registry_job(v5_root() / "sources.json", operation, call, fixture);
  auto work = fresh_run("v5-" + fixture), stage = work / ".stage",
       scratch = work / ".test-programs", bundle = package / "bundle";
  fs::create_directory(scratch);
  save_file_registry(stage, src, registry, registry_pin);
  check(job == registry_job(stage / "sources.json", operation, call, fixture),
        "changed path projection job");
  auto source = retained_source(stage, source_id, "project-LICENSE");
  auto defs = load(bundle / "providers/contracts.json");
  const auto raw = select_binding(defs["providers"], operation,
                                  basename ? "x26" : "x29", "strings", "strings"),
             record = file_binding_identity(raw, bundle);
  check(raw["id"] == operation && raw["args"] == array() &&
            raw["call"] == job["callable"] &&
            record["header_sha256"] ==
                digest(stage / "original/headers/path_ops.hpp"),
        "path projection binding, callable or header changed");
  if (basename) {
    const auto priority = rank_job_usage(job);
    const auto selection = select_ranked_scope(package, pin, priority, job);
    const auto &selected = selection["selected"];
    check(selected["binding_id"] == operation &&
              selected["binding_sha256"] == record["binding_sha256"] &&
              selected["header_sha256"] == record["header_sha256"],
          "basename projection differs from the selected ranked binding");
    write(stage / "priority.json", priority);
    write(stage / "selection.json", selection);
  }
  fs::copy_file(project_file(root, job["tests"].asString()),
                stage / "spec.json");
  for (const auto &[from, to] :
       std::vector<std::pair<std::string, std::string>>{
           {fixture + "-client.cpp", "client.cpp"},
           {fixture + "-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto spec = load(stage / "spec.json"), cases = spec["cases"];
  check(record["key"] == spec["binding"], "unreviewed path projection ports");
  auto archived = [&](const std::string &field) {
    auto data = archive_member(src, src[field].asString());
    check(sha(data) == src[field + "_sha256"].asString(), "changed " + field);
    return data;
  };
  auto declaration = operation + "|strings|strings|" + raw["call"].asString() + "||" +
                     defs["outcomes"][operation]["meaning"].asString();
  check(archived("documentation").find("\n" + declaration + "\n") !=
            std::string::npos,
        "unmatched project operation declaration");
  auto examples = parse(archived("examples"));
  const auto &example = examples["cases"][operation],
             &leaf = examples["cases"]["basenames"];
  auto sample = QByteArray::fromStdString(
      join(strings(cases[0]["records"]), "\n") + "\n");
  check(example["expected"] == cases[0]["expected"] &&
            example["source"] == leaf["source"] &&
            examples["files_hex"][example["source"].asString()] ==
                sample.toHex().toStdString(),
        "frozen case differs from archived project example");
  source["example"] = example;
  if (!basename)
    source["basename_example"] = leaf;
  source["declaration"] = declaration;
  source["binding"] = raw;
  source["job"] = job;
  write(stage / "source.json", source);
  auto tools = file_qualification_tools();
  auto exe = scratch / "direct";
  Strings cmd = {"g++-15",
                 "-std=c++17",
                 "-O1",
                 "-I",
                 stage / "original/headers",
                 stage / "client.cpp",
                 "-o",
                 exe};
  append(cmd, flags({"jsoncpp"}));
  run(cmd);
  RunOptions opts{.input = dump(spec), .seconds = 8, .probe_limits = true};
  auto direct = parse(run(sandbox(exe), opts));
  check(direct == parse(run(sandbox(exe), opts)) && direct["constructed_triples"] == 35,
        "incomplete repeated path projection observations");
  if (basename) {
    check(direct["cases"].size() == cases.size(), "incomplete basename cases");
    for (const auto &c : cases)
      check(direct["cases"][c["name"].asString()] == c["expected"],
            "basename observation disagrees with frozen fixture");
  } else {
    check(direct["fixed"].size() == cases.size() &&
              direct["fixed"]["archived-example"]["basenames"] == leaf["expected"],
          "incomplete parent or basename sibling observations");
    for (const auto &c : cases)
      check(direct["fixed"][c["name"].asString()]["parents"] == c["expected"],
            "parent observation disagrees with frozen fixture");
  }
  direct["processes"] = 2;
  write(stage / "standalone.json", direct);
  const auto integration = basename ? ordinary_basenames(work, bundle, raw, spec, job)
                                    : ordinary(work, bundle, raw, cases, leaf["expected"]);
  write(stage / "integration.json", integration);
  check(tools == file_qualification_tools(),
        "changed path projection environment");
  write(stage / "environment.json", path_client_environment(exe, tools));
  auto contract =
      file_contract(stage, package, record, src, stage / "sources.json");
  return seal_file_qualification(work, package, pin, array({record}), 0,
                                 contract);
}
} // namespace

Path qualify_parent_paths(const Path &package, const std::string &pin,
                          const Path &registry, const std::string &registry_pin) {
  return qualify_path_projection(package, pin, registry, registry_pin, false);
}

Path qualify_basenames(const Path &package, const std::string &pin,
                       const Path &registry, const std::string &registry_pin) {
  return qualify_path_projection(package, pin, registry, registry_pin, true);
}
} // namespace v5
