#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
const std::string operation = "text_column";
const std::string mime = "application/vnd.sqlite3";

J pinned(const Path &path, const J &pin) {
  const auto raw = bytes(path);
  check(sha(raw) == pin.asString(), "Changed qualification input " + path.string());
  return parse(raw);
}

J goal(const std::string &effect, const J &parameters) {
  return spec_for(mime, "application/json",
                  object({{"outcome", effect}, {"parameters", parameters}, {"uncovered", array()}}));
}

J observe_column(const Path &exe, const Path &dir, const Path &fixtures,
                  const J &test, bool ordinary, bool existing = false) {
  fs::create_directories(dir);
  if (test.isMember("db"))
    fs::copy_file(project_file(fixtures, test["db"].asString()), dir / "in");
  if (existing)
    save(dir / "out", "sentinel");
  auto tree = tree_hashes(dir);
  auto argv = sandbox(exe, dir);
  argv.push_back("in");
  if (ordinary)
    argv.push_back("out");
  const auto result = execute(argv, {.input = ordinary ? "" : dump(test["parameters"]),
                                     .seconds = 8, .probe_limits = true});
  const auto name = test["name"].asString();
  const auto failed = test.isMember("error");
  check(result.status == (failed ? 1 : 0), "Unexpected text-column exit for " + name);
  J observed, error;
  if (!failed) {
    const auto raw = ordinary ? bytes(dir / "out") : result.out;
    observed = parse(raw);
    check(observed == test["expected"], "Unexpected text-column output for " + name);
    if (ordinary)
      tree["out"] = sha(raw);
  } else if (!ordinary) {
    error = parse(result.out);
    check(error["type"] == test["error"] &&
              error["message"].asString().find(test["message"].asString()) != std::string::npos,
          "Unexpected text-column failure for " + name);
  }
  check(tree_hashes(dir) == tree, "Unexpected SQLite input or output change for " + name);
  return object({{"name", name}, {"exit", result.status}, {"value", observed}, {"error", error},
                 {"input_sha256", tree["in"]}, {"output_sha256", tree["out"]},
                 {"destination_before", ordinary ? J(existing ? "existing" : "absent") : J()}});
}

J prepared_fixtures(const Path &stage, const J &job, const J &src, const std::string &pin,
                    const J &binding, const J &spec) {
  const auto ref = job["preflight"];
  const auto path = project_file(runs, ref["path"].asString());
  const auto preflight = pinned(path, ref["sha256"]);
  const auto root = path.parent_path();
  check(preflight["schema"] == "brick-miner.x38-preflight/1" &&
            preflight["catalog"]["manifest"] == pin && preflight["definition"] == binding &&
            preflight["source"]["archive_sha256"] == src["sha256"] &&
            digest(root / "SHA256SUMS") == ref["files_sha256"].asString(),
        "Preflight does not match the x38 binding or parent");
  run({"sha256sum", "--strict", "--quiet", "-c", "SHA256SUMS"}, {.cwd = root});
  const auto db = stage / "fixtures";
  fs::create_directory(db);
  for (auto [file, observed] : std::vector<std::pair<std::string, J>>{
           {"fixture.db", preflight["probe"]["database_sha256"]},
           {"malformed.db", ref["malformed_sha256"]}}) {
    const auto first = root / "first" / file, repeat = root / "repeat" / file;
    check(digest(first) == observed.asString() && digest(repeat) == observed.asString(),
          "Preflight database fixture bytes changed");
    fs::copy_file(first, db / file);
  }

  const auto upstream = run({"git", "-C", main_repo, "show", src["examples_revision"].asString() +
                                                            ":" + src["examples"].asString()});
  check(sha(upstream) == src["examples_sha256"].asString(), "Changed upstream text-column example");
  const auto gallery = parse(upstream);
  const auto example = gallery["cases"][operation];
  const auto &witness = spec["cases"][0u];
  check(witness["db"] == "historical.db" && example["params"] == witness["parameters"] &&
            example["expected"] == witness["expected"], "Historical x38 fixture drift");
  const auto hex = QByteArray::fromStdString(gallery["files_hex"][example["source"].asString()].asString());
  const auto raw = QByteArray::fromHex(hex);
  check(!raw.isEmpty() && raw.toHex() == hex, "Invalid archived SQLite bytes");
  save(db / "historical.db", raw.toStdString());
  write(stage / "preflight.json", preflight);
  return example;
}

J direct_column(const Path &work, const Path &stage, const J &cases) {
  const auto exe = work / ".test-programs/direct";
  Strings command{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I", stage / "original/headers",
                 stage / "client.cpp", "-o", exe};
  append(command, flags({"sqlite3", "Qt6Core", "jsoncpp"}));
  run(command);
  auto results = array();
  for (const auto &test : cases) {
    const auto name = test["name"].asString();
    const auto first = observe_column(exe, work / "direct" / name, stage / "fixtures", test, false);
    check(first == observe_column(exe, work / "direct-repeat" / name, stage / "fixtures", test, false),
          "Text-column probe did not reproduce " + name);
    results.append(first);
  }
  return object({{"processes_per_case", 2}, {"cases", results}});
}

J emitted_column(const Path &work, const Path &catalog, const std::string &arm,
                  const J &spec, const J &chain, const Path &fixtures, const J &cases,
                  const J &binding) {
  const auto dir = work / arm, exe = work / ".test-programs" / arm;
  auto provider = complete_file_plan(catalog, dir, spec, chain);
  const auto &bricks = provider["bricks"];
  check(std::find(bricks.begin(), bricks.end(), binding["brick"]) != bricks.end() &&
            provider["source"].asString().find(binding["call"].asString() + "(") != std::string::npos,
        "Wrong emitted SQLite implementation in " + arm);
  build_emission(provider, dir, exe, "g++-15");
  auto results = array();
  for (const auto &test : cases)
    for (bool existing : {false, true})
      results.append(observe_column(exe, dir / test["name"].asString() /
                                               (existing ? "existing" : "absent"),
                                      fixtures, test, true, existing));
  return object({{"chain", chain}, {"cases", results}, {"program_sha256", digest(exe)},
                 {"emitted_sha256", digest(dir / "component.hpp")}});
}

J ordinary_column(const Path &work, const Path &bundle, const Path &fixtures,
                   const J &binding, const J &spec) {
  std::map<std::string, J> groups;
  for (const auto &test : spec["cases"])
    if (test.get("ordinary", false).asBool())
      groups[dump(test["parameters"], false)].append(test);
  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), binding));
  const auto chain = array({"text_column", "write_texts"});
  auto trials = array(), rejected = array();
  unsigned index = 0;
  for (const auto &[key, cases] : groups) {
    const auto parameters = parse(key);
    const auto fixed = goal(operation, parameters);
    const auto suffix = std::to_string(index++);
    const auto base = emitted_column(work, verified_base(), "baseline-" + suffix, fixed, chain,
                                     fixtures, cases, binding);
    const auto staged = emitted_column(work, bundle, "staged-" + suffix, fixed, chain,
                                       fixtures, cases, binding);
    check(base == staged, "Text-column behavior changed between catalog arms");
    const auto absent = plan(cut, fixed, work / ("removed-" + suffix));
    check(absent["interpretation_errors"].empty() && absent["clarifications"].empty() &&
              absent["providers"].isArray() && absent["providers"].empty() &&
              absent["gaps"]["r"].asString().find(operation) != std::string::npos,
          "Exact x38 removal did not block the fixed typed goal");
    trials.append(object({{"parameters", parameters}, {"baseline", base}, {"staged", staged},
                          {"removed_gaps", absent["gaps"]}}));
  }
  for (const auto &test : spec["invalid_parameters"]) {
    const auto invalid = plan(bundle, goal(operation, test["parameters"]),
                              work / ("invalid-" + test["name"].asString()));
    check(invalid["providers"].isArray() && invalid["providers"].empty() &&
              !invalid["interpretation_errors"].empty(), "Malformed x38 parameters produced a plan");
    rejected.append(object({{"name", test["name"]}, {"errors", invalid["interpretation_errors"]}}));
  }
  const auto rows = load(cut / "providers/contracts.json")["providers"];
  const auto sibling = select_binding(rows, "database_tables", "x31", "in:" + mime, "strings");
  check(sibling["id"] == "database_tables" && sibling["header"] == binding["header"],
        "Wrong remaining SQLite sibling");
  const auto remaining = emitted_column(work, cut, "remaining-table-reader",
      goal("database_tables", object()), array({"database_tables", "write_texts"}),
      fixtures, array({spec["table_reader"]}), sibling);
  return object({{"trials", trials}, {"invalid_parameters", rejected},
                 {"removed_bundle_sha256", digest(cut / "SHA256SUMS")},
                 {"remaining_table_reader", remaining}});
}

J saved_h029(const Path &work, const Path &bundle, const J &preflight) {
  const auto ref = preflight["replay"];
  const auto saved = pinned(project_file(runs, ref["interpretation"].asString()), ref["interpretation_sha256"]);
  const auto prior = pinned(project_file(runs, ref["emission"].asString()), ref["emission_sha256"]);
  const auto requirement = saved["roles"][0u]["requirement"];
  const auto &before = prior["providers"][0u];
  check(ref["request"] == "H029" && saved["input_type"] == mime.c_str() &&
            saved["roles"].size() == 1 && saved["roles"][0u]["output_type"] == "text/tab-separated-values" &&
            requirement["operations"] == array({
                object({{"outcome", operation}, {"parameters", ref["selected_parameters"]}}),
                object({{"outcome", "last_items"}, {"parameters", object({{"count", 3}})}})}) &&
            before["plan"]["steps"][0u]["provider"] == "op_0_text_column" &&
            before["plan"]["steps"][1u]["provider"] == "op_1_last_items",
        "Changed H029 interpretation or selected bindings");
  const auto fresh = plan(bundle, spec_for(mime, "text/tab-separated-values", requirement),
                          work / "saved-h029");
  const auto &after = fresh["providers"][0u];
  const auto &gaps = after["typed_gaps"];
  check(fresh["providers"].size() == 1 && fresh["interpretation_errors"].empty() &&
            after["status"] == "partial" && after["plan"]["steps"] == before["plan"]["steps"] &&
            after["uncovered"] == before["uncovered"] && gaps == before["typed_gaps"] &&
            gaps.size() == 1 && gaps[0u]["from"] == ref["output_gap"]["from"] &&
            gaps[0u]["to"] == ref["output_gap"]["to"],
        "H029 no longer reproduces the partial saved route");
  return object({{"request", "H029"}, {"archive", ref}, {"steps", after["plan"]["steps"]},
                 {"typed_gaps", gaps}, {"uncovered", after["uncovered"]}});
}

void pin_runtimes(const Path &work, const Path &stage, const J &runtimes) {
  for (const auto &name : runtimes.getMemberNames()) {
    const auto dir = work / ("verify-" + name);
    fs::create_directory(dir);
    const auto &runtime = runtimes[name];
    const auto metadata = verified_runtime_package(dir, runtime);
    check(metadata.find("\npkgver = " + runtime["pkgver"].asString() + "\n") != std::string::npos,
          "Signed package version changed for " + name);
    save(stage / "runtime" / (name + ".PKGINFO"), metadata);
    for (const auto &file : runtime["files"].getMemberNames())
      if (file.starts_with("usr/share/licenses/"))
        save(stage / "notices" / file.substr(19), archive_member(runtime, file));
  }
  check(run({"pkg-config", "--modversion", "sqlite3"}) == runtimes["sqlite"]["version"].asString() + "\n" &&
            run({"pkg-config", "--modversion", "Qt6Core"}) == runtimes["qt"]["version"].asString() + "\n",
        "Text-column compile dependency version changed");
}
} // namespace

Path qualify_text_column(const Path &package, const std::string &pin, const Path &registry,
                         const std::string &registry_pin) {
  verify(package, pin);
  const auto src = sources()["retained-text-column"];
  const auto job = retained_binding_job(registry, operation, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", operation) &&
            job["source"] == src["id"] && job["route"] == "direct" &&
            job["stream"] == "foundational" && job["tests"] == "v5/fixtures/text-column.json",
        "Unapproved or changed text-column source or job");
  const auto bundle = package / "bundle";
  const auto defs = load(bundle / "providers/contracts.json");
  const auto binding = select_binding(defs["providers"], operation, "x38", "in:" + mime, "strings");
  const auto record = file_binding_identity(binding, bundle);
  const auto ref = job["priority"];
  const auto priority = pinned(project_file(runs, ref["path"].asString()), ref["sha256"]);
  const auto &selected = priority["needs_evidence_with_saved_interpretation_use"][0u];
  const auto &rows = priority["active_bindings"];
  const auto ranked = std::find_if(rows.begin(), rows.end(), [&](const J &entry) {
    return entry["ledger_revision"] == selected["ledger_revision"];
  });
  const auto expected_parameters = object({{"table", "text"}, {"column", "text"}});
  check(priority["catalog_sha256"] == pin && selected["binding"] == record["key"] &&
            selected["requests"] == array({"H029"}) && ranked != rows.end() &&
            (*ranked)["binding"]["key"] == record["key"] &&
            (*ranked)["binding"]["binding_sha256"] == record["binding_sha256"] &&
            (*ranked)["binding"]["header_sha256"] == record["header_sha256"] &&
            (*ranked)["disposition"] == "pending-qualification" &&
            binding["id"] == operation && binding["call"] == job["callable"] &&
            binding["call"] == src["symbols"][0u] && binding["args"] == array({"table", "column"}) &&
            defs["outcomes"][operation]["parameters"] == expected_parameters,
        "Text column differs from the verified priority, binding or parameter interface");
  const auto work = fresh_run("v5-text-column"), stage = work / ".stage";
  fs::create_directory(work / ".test-programs");
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  const auto reference = archive_member(src, src["documentation"].asString());
  const auto declaration = operation + "|in:" + mime + "|strings|" + binding["call"].asString() +
      "|table:text,column:text|" + defs["outcomes"][operation]["meaning"].asString();
  check(sha(reference) == src["documentation_sha256"].asString() &&
            reference.find("\n" + declaration + "\n") != std::string::npos &&
            record["header_sha256"] == digest(stage / "original/headers/sql_ops.hpp"),
        "Text-column declaration or retained source differs");
  for (const auto &[from, to] : std::map<std::string, std::string>{
           {"text-column.json", "spec.json"}, {"text-column-client.cpp", "client.cpp"},
           {"text-column-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto spec = load(stage / "spec.json");
  check(spec["binding"] == record["key"], "Text-column fixture uses the wrong binding");
  source["archive_example"] = prepared_fixtures(stage, job, src, pin, binding, spec);
  source["binding"] = binding;
  source["declaration"] = declaration;
  source["job"] = job;
  source["runtimes"] = src["runtimes"];
  write(stage / "source.json", source);
  const auto tools = file_qualification_tools();
  pin_runtimes(work, stage, src["runtimes"]);
  write(stage / "standalone.json", direct_column(work, stage, spec["cases"]));
  write(stage / "integration.json", ordinary_column(work, bundle, stage / "fixtures", binding, spec));
  write(stage / "saved-use.json", saved_h029(work, bundle, load(stage / "preflight.json")));
  const auto exe = work / ".test-programs/direct";
  auto environment = path_client_environment(exe, tools);
  std::istringstream linked(run({"ldd", exe}));
  for (std::string line; std::getline(linked, line);) {
    std::istringstream row(line);
    std::string soname, arrow, file;
    if (row >> soname >> arrow >> file && soname == "libsqlite3.so.0" && arrow == "=>")
      environment["sqlite_sha256"] = digest(file);
  }
  check(tools == file_qualification_tools() &&
            environment["sqlite_sha256"] == src["runtimes"]["sqlite"]["files"]["usr/lib/libsqlite3.so.3.54.1"],
        "Text-column tools or linked SQLite changed during qualification");
  write(stage / "environment.json", environment);
  auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  contract["qualification"]["scope"] =
      "Detached local evidence on pinned SQLite 3.54.1. Hidden-rowid ordering covers unshadowed "
      "rowid tables whose selected values have SQLite TEXT storage class. Ordinary JSON cases cover valid UTF-8.";
  validate(contract, load(package / "contract.schema.json"));
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace v5
