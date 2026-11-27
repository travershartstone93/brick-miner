#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
const std::string id = "nested_lists";
const std::string source_id = "retained-nested-lists";

J goal(const std::string &operation) {
  return spec_for("application/json", "application/json",
                  object({{"outcome", operation}, {"parameters", object()},
                          {"uncovered", array()}}));
}

J telemetry_cases(const J &labels, const J &reference) {
  const auto report = project_file(runs, reference["receipt"].asString());
  const auto report_bytes = bytes(report);
  check(sha(report_bytes) == reference["sha256"].asString(),
        "Telemetry reader receipt changed");
  const auto prior = parse(report_bytes)["fixtures"];
  const auto archive = reference["input_root"].asString();
  auto tests = array();
  for (const auto &label : labels) {
    const auto name = label.asString();
    const auto dir = (name == "transfer" || name == "sparse") ? "held" : "run/check-initial";
    const auto file = project_file(runs, archive + "/" + dir + "/" + name + "/input/readings.json");
    const auto raw = bytes(file);
    const auto historical = prior[name];
    check(sha(raw) == historical["input_sha256"].asString(),
          "Telemetry input changed: " + name);
    const auto data = parse(raw);
    const auto old = historical["projections"][0u]["observed"];
    check(data.isArray() && (data.empty() ? old["nested_list_count"] == 0
                                        : old["nested_list_error"] == "Expected an array") &&
              std::all_of(data.begin(), data.end(), [](const J &item) { return item.isObject(); }),
          "Unexpected archived reader control: " + name);
    auto test = object({{"name", "telemetry-" + name}, {"input", raw},
                        {"archived_input_sha256", historical["input_sha256"]}});
    if (data.empty())
      test["expected"] = array();
    else {
      test["error"] = "invalid_argument";
      test["message"] = old["nested_list_error"];
    }
    tests.append(test);
  }
  return tests;
}

J observe(const Path &exe, const Path &dir, const J &test, bool ordinary,
          bool existing = false) {
  fs::create_directories(dir);
  if (test.isMember("input"))
    save(dir / "in", test["input"].asString());
  if (existing)
    save(dir / "out", "sentinel");
  auto tree = tree_hashes(dir);
  auto argv = sandbox(exe, dir);
  argv.push_back("in");
  if (ordinary)
    argv.push_back("out");
  const auto result = execute(argv, {.seconds = 8, .probe_limits = true});
  const auto name = test["name"].asString();
  const auto failed = test.isMember("error");
  check(result.status == (failed ? 1 : 0), "Unexpected reader exit for " + name);
  J value, failure;
  if (!failed) {
    const auto raw = ordinary ? bytes(dir / "out") : result.out;
    value = parse(raw);
    check(value == test["expected"], "Decoded groups or order changed: " + name);
    if (ordinary)
      tree["out"] = sha(raw);
  } else if (!ordinary) {
    failure = parse(result.out);
    check(failure["type"] == test["error"] &&
              (!test.isMember("message") || failure["message"] == test["message"]),
          "Wrong reader exception for " + name);
  }
  check(tree_hashes(dir) == tree, "Unexpected file effect: " + name);
  return object({{"case", name}, {"input_sha256", tree["in"]},
                 {"exit", result.status}, {"value", value},
                 {"direct_exception", failure},
                 {"destination_before", ordinary ? J(existing ? "existing" : "absent") : J()},
                 {"destination_after_sha256", tree["out"]}});
}

J emitted_suite(const Path &work, const Path &catalog, const std::string &name,
                const std::string &operation, const J &chain, const J &tests) {
  const auto dir = work / name, exe = work / ".test-programs" / name;
  const auto provider = complete_file_plan(catalog, dir, goal(operation), chain);
  build_emission(provider, dir, exe, "g++-15");
  auto cases = array();
  for (const auto &test : tests)
    for (const bool existing : {false, true})
      cases.append(observe(exe, dir / test["name"].asString() /
                                  (existing ? "existing" : "absent"),
                           test, true, existing));
  return object({{"chain", chain}, {"program_sha256", digest(exe)},
                 {"emission_sha256", digest(dir / "component.hpp")}, {"cases", cases}});
}

J ordinary(const Path &work, const Path &base, const Path &bundle, const J &binding,
           const J &tests, const J &sibling) {
  const auto chain = array({id, "write_nested_lists"});
  auto baseline = emitted_suite(work, base, "baseline", id, chain, tests);
  const auto staged = emitted_suite(work, bundle, "staged", id, chain, tests);
  check(baseline == staged, "Active and staged nested-list results differ");

  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), binding));
  const auto removed = plan(cut, goal(id), work / "removed");
  check(removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
            removed["providers"].isArray() && removed["providers"].empty() &&
            removed["gaps"]["r"].asString().find(id) != std::string::npos,
        "Exact nested-list removal left an unexpected plan");
  const auto sibling_chain = array({"named_lists", "write_named_lists"});
  return object({{"baseline", baseline}, {"staged", staged},
                 {"removed", object({{"gaps", removed["gaps"]},
                                     {"bundle_sha256", digest(cut / "SHA256SUMS")}})},
                 {"remaining_named_sibling", emitted_suite(
                      work, cut, "named-sibling", "named_lists", sibling_chain, array({sibling}))}});
}
} // namespace

Path qualify_nested_lists(const Path &package, const std::string &pin,
                          const Path &registry, const std::string &registry_pin) {
  verify(package, pin);
  const auto src = sources()[source_id];
  const auto job = retained_binding_job(registry, id, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", id) &&
            job["source"] == source_id && job["route"] == "direct" &&
            job["stream"] == "foundational" && job["tests"] == "v5/fixtures/nested-lists.json",
        "Unapproved or changed nested-list source or job");
  const auto work = fresh_run("v5-nested-lists"), stage = work / ".stage",
             scratch = work / ".test-programs", bundle = package / "bundle",
             base = verified_base();
  fs::create_directory(scratch);
  auto source = retained_source(stage, source_id, "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  const auto defs = load(bundle / "providers/contracts.json");
  const auto row = select_binding(defs["providers"], id, "x03", "in:application/json", "layers");
  const auto record = file_binding_identity(row, bundle);
  check(row["id"] == id && row["args"] == array() && row["call"] == job["callable"] &&
            row["call"] == src["symbols"][0] &&
            defs["outcomes"][id]["parameters"] == object() &&
            record["header_sha256"] == digest(stage / "original/providers/structure.hpp") &&
            digest(bundle / "providers/provider_types.hpp") ==
                digest(stage / "original/providers/provider_types.hpp"),
        "Nested-list binding or ABI differs from retained source");
  const auto prior_path = project_file(runs, job["priority"]["path"].asString());
  const auto prior_bytes = bytes(prior_path);
  const auto prior = parse(prior_bytes);
  const auto &priority = prior["needs_evidence_with_saved_interpretation_use"][0u];
  check(sha(prior_bytes) == job["priority"]["sha256"].asString() &&
            prior["catalog_sha256"] == pin && priority["binding"] == record["key"],
        "Nested-list job differs from the pinned migration priority");
  source["priority"] = job["priority"];
  source["telemetry"] = job["telemetry"];
  source["binding"] = row;

  for (const auto &[from, to] : std::map<std::string, std::string>{
           {"nested-lists.json", "spec.json"}, {"nested-lists-client.cpp", "client.cpp"},
           {"nested-lists-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto spec = load(stage / "spec.json");
  check(spec["binding"] == record["key"], "Nested-list fixture has the wrong binding");
  auto archived = [&](const std::string &key) {
    const auto raw = archive_member(src, src[key].asString());
    check(sha(raw) == src[key + "_sha256"].asString(), "Changed project " + key);
    return raw;
  };
  const auto declaration = id + "|in:application/json|layers|" + row["call"].asString() +
                           "||" + defs["outcomes"][id]["meaning"].asString();
  check(archived("documentation").find("\n" + declaration + "\n") != std::string::npos,
        "Missing exact project operation declaration");
  const auto examples = parse(archived("examples"));
  const auto &example = examples["cases"][id];
  const auto &fixture = spec["cases"][0u];
  check(fixture["name"] == "archived-example" && fixture["expected"] == example["expected"] &&
            examples["files_hex"][example["source"].asString()] ==
                QByteArray::fromStdString(fixture["input"].asString()).toHex().toStdString(),
        "Nested-list fixture differs from the archived example");
  source["declaration"] = declaration;
  source["archived_example"] = example;
  write(stage / "source.json", source);

  const auto tools = file_qualification_tools();
  for (const auto &notice : src["dependency_notices"]) {
    const auto path = project_file("/usr/share/licenses", notice["path"].asString());
    const auto raw = bytes(path);
    check(sha(raw) == notice["sha256"].asString(), "Installed dependency notice changed");
    save(stage / "notices" / notice["path"].asString(), raw);
  }
  const auto exe = scratch / "direct";
  Strings command{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I",
                  stage / "original/providers", stage / "client.cpp", "-o", exe};
  append(command, flags({"Qt6Core", "pugixml", "jsoncpp"}));
  run(command);
  auto env = path_client_environment(exe, tools);
  std::istringstream linked(run({"ldd", exe}));
  for (std::string line; std::getline(linked, line);) {
    std::istringstream row(line);
    std::string name, arrow, path;
    if (row >> name >> arrow >> path && name == "libQt6Core.so.6" && arrow == "=>")
      env["qt_core_sha256"] = digest(path);
  }
  env["pugixml_version"] = run({"pkg-config", "--modversion", "pugixml"});
  check(env["qt_core_sha256"] == src["qt_core_sha256"] &&
            env["qt_version"] == src["qt_version"] &&
            env["pugixml_version"] == src["pugixml_version"],
        "Nested-list dependency version or runtime differs from the registry");
  write(stage / "environment.json", env);
  auto tests = spec["cases"];
  for (const auto &test : telemetry_cases(spec["telemetry"], job["telemetry"]))
    tests.append(test);
  auto direct = array();
  for (const auto &test : tests) {
    if (test.isMember("expected"))
      check(parse(test["input"].asString()) == test["expected"],
            "Independent JSON parser differs from frozen expected groups");
    direct.append(observe(exe, work / "direct" / test["name"].asString(), test, false));
  }
  write(stage / "standalone.json", object({{"cases", direct}}));
  write(stage / "integration.json",
        ordinary(work, base, bundle, row, tests, spec["named_sibling"]));
  check(tools == file_qualification_tools(), "Nested-list toolchain changed in qualification");
  const auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace v5
