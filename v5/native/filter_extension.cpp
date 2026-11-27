#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <algorithm>

namespace v5 {
namespace {
J filter_goal(const std::string &effect, const J &parameters) {
  return spec_for("text/plain", "application/json",
                  object({{"outcome", effect},
                          {"parameters", parameters},
                          {"uncovered", array()}}));
}

J removed_filter(const Path &bundle, const J &spec, const Path &dest,
                 const std::string &effect) {
  const auto absent = plan(bundle, spec, dest);
  check(absent["interpretation_errors"].empty() &&
            absent["clarifications"].empty() && absent["providers"].isArray() &&
            absent["providers"].empty() &&
            absent["gaps"]["r"].asString().find(effect) != std::string::npos,
        "exact removal did not block " + effect);
  return absent["gaps"];
}

J ordinary(const Path &work, const Path &bundle, const J &row, const J &fixture,
           const std::string &parameter, bool substring) {
  std::map<std::string, J> groups;
  for (const auto &test : fixture["cases"])
    if (!test.get("standalone_only", false).asBool())
      groups[test[parameter].asString()].append(test);
  const auto effect = row["id"].asString();
  const auto chain = array({"read_lines", effect, "write_texts"});
  auto report = object({{"chain", chain}, {"trials", array()}});
  const auto base = verified_base();
  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), row));
  unsigned trial = 0;
  for (const auto &[value, group] : groups) {
    const auto spec = filter_goal(effect, object({{parameter, value}}));
    auto tests = sequence_requirements(group, "expected")["cases"];
    if (value != ".csv")
      tests.resize(group.size());
    J entry = object({{"spec", spec}, {"cases", tests}});
    for (const auto &[arm, catalog] : std::vector<std::pair<std::string, Path>>{
             {"baseline", base}, {"staged", bundle}}) {
      auto name = arm + "-" + std::to_string(trial);
      auto dest = work / name, exe = work / ".test-programs" / name;
      auto plan = complete_file_plan(catalog, dest, spec, chain);
      build_emission(plan, dest, exe, "g++-15");
      entry[arm] =
          object({{"source_sha256", digest(dest / "component.hpp")},
                  {"program_sha256", digest(exe)},
                  {"outcomes", ordinary_file_probes(exe, dest, tests)}});
    }
    check(entry["baseline"] == entry["staged"],
          "retained filter differs on active and staged bundles");
    if (substring)
      entry["removed_gaps"] = removed_filter(
          cut, spec, work / ("removed-" + std::to_string(trial)), effect);
    report["trials"].append(entry);
    ++trial;
  }
  const auto cut_pin = digest(cut / "SHA256SUMS");
  if (!substring) {
    const auto spec = filter_goal(effect, object({{parameter, ".csv"}}));
    report["removed"] =
        object({{"gaps", removed_filter(cut, spec, work / "removed", effect)},
                {"bundle_sha256", cut_pin}});
    return report;
  }

  report["removed_bundle_sha256"] = cut_pin;
  report["invalid_parameters"] = array();
  for (const auto &test : fixture["invalid_parameters"]) {
    const auto name = test["name"].asString();
    const auto rejected = plan(bundle, filter_goal(effect, test["parameters"]),
                               work / ("invalid-" + name));
    check(rejected["providers"].isArray() && rejected["providers"].empty(),
          "unexpected filter plan for invalid selector " + name);
    report["invalid_parameters"].append(
        object({{"name", name}, {"interpretation_errors", rejected["interpretation_errors"]},
                {"clarifications", rejected["clarifications"]}, {"gaps", rejected["gaps"]}}));
  }
  const auto &sibling = fixture["prefix_sibling"];
  const auto sibling_chain = array({"read_lines", "prefixed_lines", "write_texts"});
  const auto sibling_spec =
      filter_goal("prefixed_lines", object({{"prefix", sibling["prefix"]}}));
  const auto dir = work / "prefix-sibling", exe = work / ".test-programs/prefix-sibling";
  auto emission = complete_file_plan(cut, dir, sibling_spec, sibling_chain);
  build_emission(emission, dir, exe, "g++-15");
  const auto tests = sequence_requirements(array({sibling}), "expected")["cases"];
  report["remaining_prefix_sibling"] =
      object({{"chain", sibling_chain}, {"spec", sibling_spec}, {"cases", tests},
              {"program_sha256", digest(exe)},
              {"outcomes", ordinary_file_probes(exe, dir, tests)}});
  return report;
}

std::string fold_ascii(std::string value) {
  for (auto &ch : value)
    if (ch >= 'A' && ch <= 'Z')
      ch = char(ch - 'A' + 'a');
  return value;
}

J negative_controls(const J &cases, const J &direct) {
  J conflicts = object({{"fold_case", array()}, {"text_suffix", array()}});
  for (const auto &fixture : cases) {
    const auto name = fixture["name"].asString();
    const auto selector = fixture["extension"].asString();
    auto folded = array(), text_suffix = array();
    for (const auto &item : fixture["records"]) {
      auto path = item.asString();
      if (fold_ascii(fs::path(path).extension().string()) ==
          fold_ascii(selector))
        folded.append(item);
      if (path.ends_with(selector))
        text_suffix.append(item);
    }
    if (folded != direct[name])
      conflicts["fold_case"].append(
          object({{"case", name}, {"alternative", folded}}));
    if (text_suffix != direct[name])
      conflicts["text_suffix"].append(
          object({{"case", name}, {"alternative", text_suffix}}));
  }
  check(!conflicts["fold_case"].empty() && !conflicts["text_suffix"].empty(),
        "fixtures failed to discriminate extension semantics");
  return conflicts;
}
J substring_selection(const J &job, const J &binding, const std::string &pin,
                      const J &cases) {
  const auto priority = job["priority"];
  const auto report_path = project_file(runs, priority["path"].asString());
  check(digest(report_path) == priority["sha256"].asString(),
        "substring priority pin changed");
  const auto report = load(report_path);
  const auto &selected = report["needs_evidence_with_saved_interpretation_use"][0u];
  const auto &rows = report["active_bindings"];
  const auto match = std::find_if(rows.begin(), rows.end(), [&](const J &row) {
    return row["ledger_revision"] == selected["ledger_revision"];
  });
  check(report["catalog_sha256"] == pin && selected["binding"] == binding["key"] &&
            selected["requests"] == array({"H016"}) &&
            match != rows.end() && (*match)["binding"]["key"] == binding["key"] &&
            (*match)["binding"]["binding_sha256"] == binding["binding_sha256"] &&
            (*match)["binding"]["header_sha256"] == binding["header_sha256"] &&
            (*match)["disposition"] == "pending-qualification",
        "substring binding differs from the reviewed migration priority");

  const auto replay = job["saved_interpretation"];
  const auto replay_path = project_file(runs, replay["path"].asString());
  check(digest(replay_path) == replay["sha256"].asString(),
        "substring interpretation pin changed");
  const auto interpretation = load(replay_path);
  auto selectors = array(), observed = array();
  for (const auto &role : interpretation["roles"])
    for (const auto &step : role["requirement"]["operations"])
      if (step["outcome"] == binding["key"]["binding_id"])
        selectors.append(step["parameters"]["needle"]);
  for (const auto &test : cases)
    if (test.get("saved_request_witness", false).asBool())
      observed.append(test["needle"]);
  check(selectors == array({"book", "bank"}) && observed == selectors,
        "substring fixtures differ from the saved request selectors");
  return object({{"selected", selected}, {"priority", priority},
                 {"saved_interpretation", replay}, {"saved_needles", selectors}});
}

Path qualify_filter(const Path &package, const std::string &pin,
                    const Path &registry, const std::string &registry_pin,
                    bool substring) {
  verify(package, pin);
  const std::string effect = substring ? "matching_lines" : "filter_extension";
  const std::string parameter = substring ? "needle" : "extension";
  const std::string fixture = substring ? "matching-lines" : "filter-extension";
  const std::string header = substring ? "text_ops.hpp" : "path_ops.hpp";
  const std::string source_id = substring ? "retained-text-measures" : "retained-recursive-files";
  auto src = sources()[source_id];
  check(src["approval"] == "local-pilot" &&
            digest(src["archive"].asString()) == src["sha256"].asString(),
        "unapproved or changed path archive");
  const auto job = retained_binding_job(v5_root() / "sources.json", effect);
  check(job["source"] == source_id && job["route"] == "direct" &&
            job["stream"] == "foundational" &&
            job["callable"] == (substring ? "bricks::contains_text" : "bricks::suffix") &&
            job["tests"] == "v5/fixtures/" + fixture + ".json",
        "missing or ineligible filter job");
  const auto work = fresh_run("v5-" + fixture), stage = work / ".stage",
             scratch = work / ".test-programs", bundle = package / "bundle";
  fs::create_directory(scratch);
  save_file_registry(stage, src, registry, registry_pin);
  check(job == retained_binding_job(stage / "sources.json", effect),
        "changed filter job");
  auto source = retained_source(stage, source_id, "project-LICENSE");
  const auto defs = load(bundle / "providers/contracts.json");
  const auto raw =
      select_binding(defs["providers"], effect, substring ? "x15" : "x25",
                     "strings", "strings");
  const auto record = file_binding_identity(raw, bundle);
  check(raw["id"] == effect && raw["args"] == array({parameter}) &&
            raw["call"] == job["callable"] &&
            defs["outcomes"][effect]["parameters"] ==
                object({{parameter, "text"}}) &&
            record["header_sha256"] ==
                digest(stage / "original/headers" / header),
        "filter binding, parameter or header changed");
  fs::copy_file(project_file(root, job["tests"].asString()),
                stage / "spec.json");
  fs::copy_file(v5_root() / "fixtures" / (fixture + "-client.cpp"),
                stage / "client.cpp");
  fs::copy_file(v5_root() / "fixtures" / (fixture + "-annotation.json"),
                stage / "annotation.json");
  const auto spec = load(stage / "spec.json"), cases = spec["cases"];
  check(record["key"] == spec["binding"], "unreviewed filter ports");
  auto archived = [&](const std::string &field) {
    auto data = archive_member(src, src[field].asString());
    const auto hash = src.get(field + "_sha256", job[field + "_sha256"]);
    check(sha(data) == hash.asString(), "changed " + field);
    return data;
  };
  auto declaration = effect + "|strings|strings|" + raw["call"].asString() +
                     "|" + parameter + ":text|" +
                     defs["outcomes"][effect]["meaning"].asString();
  check(archived("documentation").find("\n" + declaration + "\n") !=
            std::string::npos,
        "unmatched project operation declaration");
  auto examples = J();
  if (substring) {
    write(stage / "selection.json", substring_selection(job, record, pin, cases));
    const auto &ref = job["example"];
    const auto input = run({"git", "-C", main_repo, "show",
                            ref["revision"].asString() + ":" + ref["path"].asString()});
    check(sha(input) == ref["sha256"].asString(), "substring project example pin changed");
    source["usage"] = ref;
    examples = parse(input);
  } else {
    examples = parse(archived("examples"));
  }
  const auto example = examples["cases"][effect];
  const auto sample = QByteArray::fromStdString(
      join(strings(cases[0]["records"]), "\n") + "\n");
  check(example["expected"] == cases[0]["expected"] &&
            example["params"][parameter] == cases[0][parameter] &&
            examples["files_hex"][example["source"].asString()] ==
                sample.toHex().toStdString(),
        "fixture differs from the pinned project example");
  source["example"] = example;
  source["declaration"] = declaration;
  source["binding"] = raw;
  source["job"] = job;
  write(stage / "source.json", source);

  auto tools = file_qualification_tools();
  auto exe = scratch / "direct";
  Strings cmd{"g++-15",
              "-std=c++17",
              "-O1",
              "-I",
              stage / "original/headers"};
  if (substring)
    append(cmd, {"-I", stage / "original/providers"});
  append(cmd, {stage / "client.cpp", "-o", exe});
  append(cmd, substring ? flags({"jsoncpp", "Qt6Core"}) : flags({"jsoncpp"}));
  run(cmd);
  RunOptions opts{.input = dump(spec), .seconds = 8, .probe_limits = true};
  const auto results = parse(run(sandbox(exe), opts));
  const auto observations = substring ? results["cases"] : results;
  check(results == parse(run(sandbox(exe), opts)) && observations.size() == cases.size(),
        "inconsistent direct filter observations");
  for (const auto &fixture : cases)
    check(observations[fixture["name"].asString()] == fixture["expected"],
          "direct observations did not match frozen fixtures");
  write(stage / "standalone.json",
        object({{"processes", 2},
                {"cases", observations},
                {"negative_controls", substring ? results["controls"]
                                                : negative_controls(cases, results)}}));
  write(stage / "integration.json", ordinary(work, bundle, raw, spec, parameter, substring));
  check(tools == file_qualification_tools(),
        "filter qualification tools changed");
  write(stage / "environment.json", path_client_environment(exe, tools));
  const auto contract =
      file_contract(stage, package, record, src, stage / "sources.json");
  return seal_file_qualification(work, package, pin, array({record}), 0,
                                 contract);
}
} // namespace

Path qualify_filter_extension(const Path &package, const std::string &pin,
                              const Path &registry, const std::string &registry_pin) {
  return qualify_filter(package, pin, registry, registry_pin, false);
}

Path qualify_matching_lines(const Path &package, const std::string &pin,
                            const Path &registry, const std::string &registry_pin) {
  return qualify_filter(package, pin, registry, registry_pin, true);
}
} // namespace v5
