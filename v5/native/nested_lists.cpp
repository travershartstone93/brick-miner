#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <QString>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
const std::string source_id = "retained-nested-lists";

struct CollectionReader {
  std::string id, component, output, writer, callable, fixtures, request, input_file;
};

J goal(const std::string &operation) {
  return spec_for("application/json", "application/json",
                  object({{"outcome", operation}, {"parameters", object()},
                          {"uncovered", array()}}));
}

std::string replay_input(const std::string &archive, const std::string &name,
                         const std::string &filename) {
  const auto dir = (name == "transfer" || name == "sparse") ? "held" : "run/check-initial";
  return bytes(project_file(runs, archive + "/" + dir + "/" + name + "/input/" + filename));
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
    const auto raw = replay_input(archive, name, "readings.json");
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

J object_reader_refusals(const J &labels, const J &reference, const std::string &pin,
                         const CollectionReader &reader) {
  const auto report_bytes = bytes(project_file(runs, reference["receipt"].asString()));
  check(sha(report_bytes) == reference["sha256"].asString(),
        "Replay receipt changed for " + reader.request);
  const auto report = parse(report_bytes);
  check(report["request"].asString() == reader.request &&
            report["parent_manifest_sha256"] == pin.c_str() &&
            report["input_sha256"].size() == labels.size() &&
            labels == array({"ordinary", "boundary", "empty", "transfer", "sparse"}),
        "Replay does not cover these object-reader controls for " + reader.request);
  const auto archive = reference["input_root"].asString();
  const std::string prefix = reader.id == "named_sets" ? "booking-" : "telemetry-";
  auto tests = array();
  for (const auto &label : labels) {
    const auto name = label.asString();
    const auto raw = replay_input(archive, name, reader.input_file);
    const auto hash = report["input_sha256"][name];
    const auto data = parse(raw);
    check(sha(raw) == hash.asString() && data.isArray() &&
              std::all_of(data.begin(), data.end(), [](const J &item) { return item.isObject(); }),
          "Changed replay records for " + reader.request + "/" + name);
    tests.append(object({{"name", prefix + name}, {"input", raw},
                         {"archived_input_sha256", hash}, {"error", "invalid_argument"},
                         {"message", "Expected an object"}}));
  }
  return tests;
}

J saved_object_interpretation(const J &job, const CollectionReader &reader) {
  const auto ref = job["saved_interpretation"];
  const auto raw = bytes(project_file(runs, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "Saved interpretation changed for " + reader.request);
  const auto response = parse(raw);
  const auto operations = array({object({{"outcome", reader.id}, {"parameters", object()}})});
  auto roles = array();
  check(response["input_type"] == "application/json" && response["roles"].size() == 2,
        "Saved interpretation differs from the reviewed reader pairing for " + reader.request);
  for (const auto &role : response["roles"]) {
    const auto requirement = role["requirement"];
    check(requirement["operations"] == operations && role["output_type"] == "text/plain" &&
              !requirement["uncovered"].empty(),
          "Changed role reader, destination or residuals for " + reader.request);
    roles.append(object({{"id", role["id"]}, {"output_type", role["output_type"]},
                         {"operations", operations}, {"uncovered", requirement["uncovered"]}}));
  }
  return object({{"source", ref}, {"request", reader.request}, {"roles", roles}});
}

J expected_collection(const J &test, const std::string &reader) {
  auto input = parse(test["input"].asString());
  if (reader == "object_keys") {
    check(input.isObject(), "Expected independent JSON object");
    auto names = input.getMemberNames();
    std::sort(names.begin(), names.end());
    return string_array(names);
  }
  if (reader != "named_sets")
    return input;
  auto expected = object();
  for (const auto &name : input.getMemberNames()) {
    auto values = strings(input[name]);
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    expected[name] = string_array(values);
  }
  return expected;
}

J object_keys_context(const Path &package, const std::string &pin, const J &job,
                      const J &report, const J &record, const J &rows) {
  auto identity = record;
  identity.removeMember("contract_sha256");
  identity.removeMember("qualification");
  const auto &entries = report["active_bindings"];
  const auto matches = std::count_if(entries.begin(), entries.end(), [&](const J &entry) {
    return entry["binding"] == identity && entry["ledger_revision"] == job["priority"]["ledger_revision"] &&
           entry["disposition"] == "pending-qualification" &&
           entry["saved_interpretation_requests"].empty() && entry["supplied_requests"].empty();
  });
  check(matches == 1 && report["needs_evidence_with_saved_interpretation_use"].empty(),
        "Object keys differ from the selected pending binding");
  const auto writer = object({{"id", "write_texts"}, {"brick", "j85"}, {"header", "json_sequence.hpp"},
                              {"call", "unllm::write_json_sequence"}, {"destination_first", true},
                              {"from", "strings"}, {"to", "out:application/json"}});
  check(std::count(rows.begin(), rows.end(), writer) == 1, "Unexpected string writer binding");
  const auto writer_identity = file_binding_identity(writer, package / "bundle");
  auto exact = writer_identity["key"];
  exact["binding_sha256"] = writer_identity["binding_sha256"];
  exact["header_sha256"] = writer_identity["header_sha256"];
  const auto scope = review_scoped_json_writer(package, pin, job["writer"], exact);
  const auto runtime = sources()["retained-json-text-writer"]["runtime"]["files"];
  for (const auto &member : runtime.getMemberNames())
    check(digest(Path("/") / member) == runtime[member].asString(),
          "Changed installed string writer dependency: " + member);
  const auto ref = job["preflight"];
  const auto raw = bytes(project_file(runs, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "Changed JSON key-list planner preflight");
  const auto preflight = parse(raw);
  const auto &provider = preflight["providers"][0u];
  check(preflight["providers"].size() == 1 && provider["status"] == "complete" &&
            provider["typed_gaps"].empty(), "Object-key preflight is incomplete");
  return object({{"writer", scope}, {"emission_sha256", sha(provider["source"].asString())}});
}

void check_key_writer_scope(const J &names, const J &context) {
  const auto limit = context["writer"]["record_scope"]["all_of"][1u]["value"].asInt();
  for (const auto &name : names) {
    const auto bytes = QByteArray::fromStdString(name.asString());
    check(bytes.size() <= limit && QString::fromUtf8(bytes).toUtf8() == bytes,
          "Observed key escaped the verified writer input scope");
  }
}

J emitted_suite(const Path &work, const Path &catalog, const std::string &name,
                const std::string &operation, const J &chain, const J &tests) {
  return emit_json_file_suite(work, catalog, name, goal(operation), chain, tests);
}

J ordinary(const Path &work, const Path &base, const Path &bundle, const J &binding,
           const J &tests, const J &spec, const CollectionReader &reader) {
  const auto &id = reader.id;
  const auto chain = array({id, reader.writer});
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
  if (id == "named_lists") {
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
    const auto &sibling = spec["named_sibling"];
    result["remaining_named_sibling"] = emitted_suite(
        work, cut, "named-sibling", "named_lists", array({"named_lists", "write_named_lists"}),
        array({sibling}));
    if (id == "named_sets") {
      check(sibling["input"] == tests[0u]["input"] && sibling["expected"] != tests[0u]["expected"],
            "List control must change the archived set example");
      const auto boundary = std::find_if(tests.begin(), tests.end(), [](const J &test) {
        return test["name"] == "booking-ordinary";
      });
      check(boundary != tests.end(), "Missing booking-array control for the scheduling alias");
      auto alias = binding;
      alias.removeMember("effect");
      alias["id"] = "read_named_sets";
      const auto rows = load(cut / "providers/contracts.json")["providers"];
      check(std::count(rows.begin(), rows.end(), alias) == 1,
            "Scheduling alias must keep the same callable and ports");
      result["remaining_schedule_alias"] = emitted_suite(
          work, cut, "schedule-alias", "parallel_layers",
          array({"read_named_sets", "schedule", "write_nested_lists"}),
          array({spec["schedule_sibling"], *boundary}));
      result["remaining_schedule_alias"]["reader"] = alias;
    }
  }
  return result;
}

Path qualify_list_reader(const Path &package, const std::string &pin, const Path &registry,
                         const std::string &registry_pin, const CollectionReader &reader) {
  verify(package, pin);
  const auto &id = reader.id, &fixtures = reader.fixtures, &request = reader.request;
  const bool named = !request.empty();
  const bool keys = id == "object_keys";
  const bool repeat = named || keys;
  const auto src = sources()[source_id];
  const auto job = retained_binding_job(registry, id, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", id) &&
            job["source"] == source_id && job["route"] == "direct" &&
            job["stream"] == "foundational" && job["tests"] == "v5/fixtures/" + fixtures + ".json" &&
            (!repeat || !job["approval_reference"].asString().empty()),
        "Unapproved or changed list reader source or job");
  const auto work = fresh_run("v5-" + fixtures), stage = work / ".stage",
             scratch = work / ".test-programs", bundle = package / "bundle",
             base = verified_base();
  fs::create_directory(scratch);
  auto source = retained_source(stage, source_id, "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  const auto defs = load(bundle / "providers/contracts.json");
  const auto row = select_binding(defs["providers"], id, reader.component,
                                  "in:application/json", reader.output);
  const auto record = file_binding_identity(row, bundle);
  check(row["id"] == id && row["args"] == array() && row["call"] == job["callable"] &&
            row["call"].asString() == reader.callable &&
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
            prior["catalog_sha256"] == pin && (keys || priority["binding"] == record["key"]),
        "List reader job differs from the pinned migration priority");
  J keys_context;
  if (keys) {
    keys_context = object_keys_context(package, pin, job, prior, record, defs["providers"]);
    source["job"] = job;
    source["pipeline"] = keys_context;
  }
  if (named) {
    const auto &rows = prior["active_bindings"];
    const auto match = std::find_if(rows.begin(), rows.end(), [&](const J &entry) {
      return entry["ledger_revision"] == priority["ledger_revision"];
    });
    check(priority["requests"] == array({request}) && match != rows.end() &&
              (*match)["binding"]["key"] == record["key"] &&
              (*match)["disposition"] == "pending-qualification" &&
              (*match)["binding"]["binding_sha256"] == record["binding_sha256"] &&
              (*match)["binding"]["header_sha256"] == record["header_sha256"],
          "Object reader differs from the frozen inventory");
    write(stage / "saved-interpretation.json", saved_object_interpretation(job, reader));
    source["job"] = job;
  }
  source["priority"] = job["priority"];
  if (!keys)
    source["telemetry"] = job["telemetry"];
  source["binding"] = row;

  for (const auto &[from, to] : std::map<std::string, std::string>{
           {fixtures + ".json", "spec.json"}, {fixtures + "-client.cpp", "client.cpp"},
           {fixtures + "-annotation.json", "annotation.json"}}) {
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
    if (keys)
      check(digest(stage / to) == job["fixture_files"][to].asString(),
            "Changed object-key fixture: " + from);
  }
  const auto spec = load(stage / "spec.json");
  check(spec["binding"] == record["key"], "List reader fixture has the wrong binding");
  auto archived = [&](const std::string &key) {
    const auto raw = archive_member(src, src[key].asString());
    check(sha(raw) == src[key + "_sha256"].asString(), "Changed project " + key);
    return raw;
  };
  const auto declaration = id + "|in:application/json|" + reader.output + "|" + row["call"].asString() +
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
  if (id == "named_lists")
    check(spec["set_sibling"]["expected"] == examples["cases"]["named_sets"]["expected"],
          "Named-set control differs from the archived example");
  if (id == "named_sets")
    check(spec["named_sibling"]["expected"] == examples["cases"]["named_lists"]["expected"],
          "Named-list control differs from the archived example");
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
  if (!keys) {
    const auto telemetry = named ? object_reader_refusals(spec["telemetry"], job["telemetry"], pin, reader)
                                 : telemetry_cases(spec["telemetry"], job["telemetry"]);
    for (const auto &test : telemetry)
      tests.append(test);
  }
  auto direct = array();
  for (const auto &test : tests) {
    if (test.isMember("expected"))
      check(expected_collection(test, id) == test["expected"],
            "Independent JSON parser differs from frozen expected collections");
    const auto name = test["name"].asString();
    auto observation = observe_json_file(exe, work / "direct" / name, test, JsonFileProbe::direct_reader);
    if (keys && observation["exit"] == 0)
      check_key_writer_scope(observation["value"], keys_context);
    if (repeat)
      check(observation == observe_json_file(exe, work / "direct-repeat" / name, test,
                                             JsonFileProbe::direct_reader),
            "Inconsistent object reader observation for " + name);
    direct.append(observation);
  }
  auto standalone = object({{"cases", direct}});
  if (repeat)
    standalone["processes_per_case"] = 2;
  write(stage / "standalone.json", standalone);
  const auto integration = ordinary(work, base, bundle, row, tests, spec, reader);
  if (keys)
    check(integration["baseline"]["emission_sha256"] == keys_context["emission_sha256"],
          "Object keys differ from the pinned preflight emission");
  write(stage / "integration.json", integration);
  check(tools == file_qualification_tools(), "List reader toolchain changed in qualification");
  const auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace

Path qualify_nested_lists(const Path &package, const std::string &pin,
                          const Path &registry, const std::string &registry_pin) {
  return qualify_list_reader(package, pin, registry, registry_pin,
                             {"nested_lists", "x03", "layers", "write_nested_lists",
                              "bricks::groups", "nested-lists", "", ""});
}

Path qualify_named_lists(const Path &package, const std::string &pin,
                         const Path &registry, const std::string &registry_pin) {
  return qualify_list_reader(package, pin, registry, registry_pin,
                             {"named_lists", "x01", "named_lists", "write_named_lists",
                              "bricks::named<bricks::NamedLists>", "named-lists", "H037", "readings.json"});
}

Path qualify_named_sets(const Path &package, const std::string &pin,
                        const Path &registry, const std::string &registry_pin) {
  return qualify_list_reader(package, pin, registry, registry_pin,
                             {"named_sets", "x02", "prerequisites", "write_named_sets",
                              "bricks::named<brick_data::Graph>", "named-sets", "H096", "bookings.json"});
}

Path qualify_object_keys(const Path &package, const std::string &pin,
                         const Path &registry, const std::string &registry_pin) {
  return qualify_list_reader(package, pin, registry, registry_pin,
                             {"object_keys", "x04", "strings", "write_texts",
                              "bricks::keys", "object-keys", "", ""});
}
} // namespace v5
