#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
const std::string source_id = "retained-nested-lists";

J goal(const std::string &operation) {
  return spec_for("application/json", "application/json",
                  object({{"outcome", operation}, {"parameters", object()},
                          {"uncovered", array()}}));
}

std::string telemetry_input(const std::string &archive, const std::string &name) {
  const auto dir = (name == "transfer" || name == "sparse") ? "held" : "run/check-initial";
  return bytes(project_file(runs, archive + "/" + dir + "/" + name + "/input/readings.json"));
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
    const auto raw = telemetry_input(archive, name);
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

J named_telemetry_cases(const J &labels, const J &reference, const std::string &pin) {
  const auto report_bytes = bytes(project_file(runs, reference["receipt"].asString()));
  check(sha(report_bytes) == reference["sha256"].asString(), "H037 replay receipt changed");
  const auto report = parse(report_bytes);
  check(report["request"] == "H037" && report["parent_manifest_sha256"] == pin.c_str() &&
            report["input_sha256"].size() == labels.size() &&
            labels == array({"ordinary", "boundary", "empty", "transfer", "sparse"}),
        "H037 replay does not cover these named-list controls");
  const auto archive = reference["input_root"].asString();
  auto tests = array();
  for (const auto &label : labels) {
    const auto name = label.asString();
    const auto raw = telemetry_input(archive, name);
    const auto hash = report["input_sha256"][name];
    const auto data = parse(raw);
    check(sha(raw) == hash.asString() && data.isArray() &&
              std::all_of(data.begin(), data.end(), [](const J &item) { return item.isObject(); }),
          "Changed H037 sensor records: " + name);
    tests.append(object({{"name", "telemetry-" + name}, {"input", raw},
                         {"archived_input_sha256", hash}, {"error", "invalid_argument"},
                         {"message", "Expected an object"}}));
  }
  return tests;
}

J named_interpretation(const J &job) {
  const auto ref = job["saved_interpretation"];
  const auto raw = bytes(project_file(runs, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "H037 saved interpretation changed");
  const auto response = parse(raw);
  const auto operations = array({object({{"outcome", "named_lists"}, {"parameters", object()}})});
  auto roles = array();
  check(response["input_type"] == "application/json" && response["roles"].size() == 2,
        "H037 saved interpretation differs from the reviewed reader pairing");
  for (const auto &role : response["roles"]) {
    const auto requirement = role["requirement"];
    check(requirement["operations"] == operations && role["output_type"] == "text/plain" &&
              !requirement["uncovered"].empty(),
          "Changed H037 role reader, destination or residuals");
    roles.append(object({{"id", role["id"]}, {"output_type", role["output_type"]},
                         {"operations", operations}, {"uncovered", requirement["uncovered"]}}));
  }
  return object({{"source", ref}, {"request", "H037"}, {"roles", roles}});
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
           const J &tests, const J &spec, bool named) {
  const auto id = binding["id"].asString();
  const auto chain = array({id, named ? "write_named_lists" : "write_nested_lists"});
  auto baseline = emitted_suite(work, base, "baseline", id, chain, tests);
  const auto staged = emitted_suite(work, bundle, "staged", id, chain, tests);
  check(baseline == staged, "Active and staged results differ for " + id);

  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), binding));
  const auto removed = plan(cut, goal(id), work / "removed");
  check(removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
            removed["providers"].isArray() && removed["providers"].empty() &&
            removed["gaps"]["r"].asString().find(id) != std::string::npos,
        "Exact removal left an unexpected plan for " + id);
  auto result = object({{"baseline", baseline}, {"staged", staged},
                        {"removed", object({{"gaps", removed["gaps"]},
                                            {"bundle_sha256", digest(cut / "SHA256SUMS")}})}});
  if (named) {
    result["remaining_nested_sibling"] = emitted_suite(
        work, cut, "nested-sibling", "nested_lists", array({"nested_lists", "write_nested_lists"}),
        array({spec["nested_sibling"]}));
    const auto &sibling = spec["set_sibling"];
    check(sibling["input"] == tests[0u]["input"] && sibling["expected"] != tests[0u]["expected"],
          "Set control must change the archived list example");
    result["remaining_set_sibling"] = emitted_suite(
        work, cut, "set-sibling", "named_sets", array({"named_sets", "write_named_sets"}),
        array({sibling}));
  } else {
    result["remaining_named_sibling"] = emitted_suite(
        work, cut, "named-sibling", "named_lists", array({"named_lists", "write_named_lists"}),
        array({spec["named_sibling"]}));
  }
  return result;
}

Path qualify_list_reader(const Path &package, const std::string &pin, const Path &registry,
                         const std::string &registry_pin, bool named) {
  verify(package, pin);
  const std::string id = named ? "named_lists" : "nested_lists";
  const std::string fixtures = named ? "named-lists" : "nested-lists";
  const std::string output = named ? "named_lists" : "layers";
  const auto src = sources()[source_id];
  const auto callable = named ? J("bricks::named<bricks::NamedLists>") : src["symbols"][0u];
  const auto job = retained_binding_job(registry, id, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", id) &&
            job["source"] == source_id && job["route"] == "direct" &&
            job["stream"] == "foundational" && job["tests"] == "v5/fixtures/" + fixtures + ".json" &&
            (!named || !job["approval_reference"].asString().empty()),
        "Unapproved or changed list reader source or job");
  const auto work = fresh_run("v5-" + fixtures), stage = work / ".stage",
             scratch = work / ".test-programs", bundle = package / "bundle",
             base = verified_base();
  fs::create_directory(scratch);
  auto source = retained_source(stage, source_id, "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  const auto defs = load(bundle / "providers/contracts.json");
  const auto row = select_binding(defs["providers"], id, named ? "x01" : "x03",
                                  "in:application/json", output);
  const auto record = file_binding_identity(row, bundle);
  check(row["id"] == id && row["args"] == array() && row["call"] == job["callable"] &&
            row["call"] == callable &&
            defs["outcomes"][id]["parameters"] == object() &&
            record["header_sha256"] == digest(stage / "original/providers/structure.hpp") &&
            digest(bundle / "providers/provider_types.hpp") ==
                digest(stage / "original/providers/provider_types.hpp"),
        "List reader binding or ABI differs from retained source");
  const auto prior_path = project_file(runs, job["priority"]["path"].asString());
  const auto prior_bytes = bytes(prior_path);
  const auto prior = parse(prior_bytes);
  const auto &priority = prior["needs_evidence_with_saved_interpretation_use"][0u];
  check(sha(prior_bytes) == job["priority"]["sha256"].asString() &&
            prior["catalog_sha256"] == pin && priority["binding"] == record["key"],
        "List reader job differs from the pinned migration priority");
  if (named) {
    const auto &rows = prior["active_bindings"];
    const auto match = std::find_if(rows.begin(), rows.end(), [&](const J &entry) {
      return entry["ledger_revision"] == priority["ledger_revision"];
    });
    check(priority["requests"] == array({"H037"}) && match != rows.end() &&
              (*match)["disposition"] == "pending-qualification" &&
              (*match)["binding"]["binding_sha256"] == record["binding_sha256"] &&
              (*match)["binding"]["header_sha256"] == record["header_sha256"],
          "Named-list provider differs from the frozen inventory");
    write(stage / "saved-interpretation.json", named_interpretation(job));
    source["job"] = job;
  }
  source["priority"] = job["priority"];
  source["telemetry"] = job["telemetry"];
  source["binding"] = row;

  for (const auto &[from, to] : std::map<std::string, std::string>{
           {fixtures + ".json", "spec.json"}, {fixtures + "-client.cpp", "client.cpp"},
           {fixtures + "-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto spec = load(stage / "spec.json");
  check(spec["binding"] == record["key"], "List reader fixture has the wrong binding");
  auto archived = [&](const std::string &key) {
    const auto raw = archive_member(src, src[key].asString());
    check(sha(raw) == src[key + "_sha256"].asString(), "Changed project " + key);
    return raw;
  };
  const auto declaration = id + "|in:application/json|" + output + "|" + row["call"].asString() +
                           "||" + defs["outcomes"][id]["meaning"].asString();
  check(archived("documentation").find("\n" + declaration + "\n") != std::string::npos,
        "Missing exact project operation declaration");
  const auto examples = parse(archived("examples"));
  const auto &example = examples["cases"][id];
  const auto &fixture = spec["cases"][0u];
  check(fixture["name"] == "archived-example" && fixture["expected"] == example["expected"] &&
            examples["files_hex"][example["source"].asString()] ==
                QByteArray::fromStdString(fixture["input"].asString()).toHex().toStdString(),
        "List reader fixture differs from the archived example");
  if (named)
    check(spec["set_sibling"]["expected"] == examples["cases"]["named_sets"]["expected"],
          "Named-set control differs from the archived example");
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
        "List reader dependency version or runtime differs from the registry");
  write(stage / "environment.json", env);
  auto tests = spec["cases"];
  const auto telemetry = named ? named_telemetry_cases(spec["telemetry"], job["telemetry"], pin)
                               : telemetry_cases(spec["telemetry"], job["telemetry"]);
  for (const auto &test : telemetry)
    tests.append(test);
  auto direct = array();
  for (const auto &test : tests) {
    if (test.isMember("expected"))
      check(parse(test["input"].asString()) == test["expected"],
            "Independent JSON parser differs from frozen expected collections");
    const auto name = test["name"].asString();
    auto observation = observe(exe, work / "direct" / name, test, false);
    if (named)
      check(observation == observe(exe, work / "direct-repeat" / name, test, false),
            "Inconsistent named-list reader observation for " + name);
    direct.append(observation);
  }
  auto standalone = object({{"cases", direct}});
  if (named)
    standalone["processes_per_case"] = 2;
  write(stage / "standalone.json", standalone);
  write(stage / "integration.json", ordinary(work, base, bundle, row, tests, spec, named));
  check(tools == file_qualification_tools(), "List reader toolchain changed in qualification");
  const auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace

Path qualify_nested_lists(const Path &package, const std::string &pin,
                          const Path &registry, const std::string &registry_pin) {
  return qualify_list_reader(package, pin, registry, registry_pin, false);
}

Path qualify_named_lists(const Path &package, const std::string &pin,
                         const Path &registry, const std::string &registry_pin) {
  return qualify_list_reader(package, pin, registry, registry_pin, true);
}
} // namespace v5
