#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
const std::string writer_id = "write_nested_lists";

J pinned(const Path &path, const J &pin) {
  const auto raw = bytes(path);
  check(sha(raw) == pin.asString(), "Changed nested writer input " + path.string());
  return parse(raw);
}

J goal(const std::string &effect) {
  return spec_for("application/json", "application/json",
                  object({{"outcome", effect}, {"parameters", object()}, {"uncovered", array()}}));
}

J precedence(const Path &package, const std::string &pin, const J &job, const J &record) {
  const auto ref = job["priority"];
  const auto prior = pinned(project_file(runs, ref["path"].asString()), ref["sha256"]);
  const auto &selected = prior["needs_evidence_with_saved_interpretation_use"][0u];
  const auto &rows = prior["active_bindings"];
  const auto found = std::find_if(rows.begin(), rows.end(), [&](const J &row) {
    return row["ledger_revision"] == selected["ledger_revision"];
  });
  check(prior["catalog_sha256"] == pin && selected["binding"] == record["key"] &&
            selected["requests"] == array({"H085"}) && found != rows.end() &&
            (*found)["disposition"] == "pending-qualification" &&
            (*found)["binding"]["key"] == record["key"] &&
            (*found)["binding"]["binding_sha256"] == record["binding_sha256"] &&
            (*found)["binding"]["header_sha256"] == record["header_sha256"],
        "Named writer differs from the next reviewed binding");
  const auto bundle = package / "bundle";
  const auto definitions = load(bundle / "providers/contracts.json");
  const auto raw = select_binding(definitions["providers"], "parallel_layers", "d82",
                                  "prerequisites", "layers");
  const auto scheduler = file_binding_identity(raw, bundle);
  auto key = scheduler["key"];
  key["binding_sha256"] = scheduler["binding_sha256"];
  key["header_sha256"] = scheduler["header_sha256"];
  const auto &scope = job["scheduler"];
  auto receipt = review_binding_stage(package, pin, scope, key);
  return object({{"scope", scope}, {"binding", receipt}});
}

J direct_writer(const Path &work, const Path &stage, const Path &exe, const J &cases) {
  Strings cmd{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I", stage / "original/providers",
              stage / "client.cpp", "-o", exe};
  append(cmd, flags({"Qt6Core", "pugixml", "jsoncpp"}));
  run(cmd);
  auto results = array();
  for (const auto &test : cases) {
    if (test.isMember("expected") && !test.get("direct_only", false).asBool())
      check(parse(test["input"].asString()) == test["expected"], "Frozen nested JSON oracle differs");
    for (bool existing : {false, true}) {
      if (existing && !test.get("both_destinations", true).asBool())
        continue;
      const auto name = test["name"].asString();
      const auto suffix = existing ? "existing" : "absent";
      const auto first = observe_json_file(exe, work / "direct" / name / suffix, test,
                                          JsonFileProbe::direct_writer, existing);
      check(first == observe_json_file(exe, work / "direct-repeat" / name / suffix, test,
                                       JsonFileProbe::direct_writer, existing),
            "Nested writer did not reproduce " + name);
      results.append(first);
    }
  }
  return object({{"processes_per_case_and_state", 2}, {"cases", results}});
}

J sink_removed(const Path &cut, const Path &out, const J &spec, const J &writer,
               const J &remaining) {
  const auto plan_after = plan(cut, spec, out);
  const auto &provider = plan_after["providers"][0u];
  const auto &gaps = provider["typed_gaps"];
  auto retained = array();
  for (const auto &step : provider["plan"]["steps"])
    if (step.isMember("provider"))
      retained.append(step["provider"]);
  check(plan_after["providers"].size() == 1 && plan_after["interpretation_errors"].empty() &&
            plan_after["clarifications"].empty() && provider["status"] == "partial" &&
            provider["uncovered"].empty() && retained == remaining && gaps.size() == 1 &&
            gaps[0u]["from"] == writer["from"] && gaps[0u]["to"] == writer["to"],
        "Nested writer removal did not isolate the sink");
  return object({{"steps", provider["plan"]["steps"]}, {"typed_gaps", gaps}});
}

J ordinary_writer(const Path &work, const Path &bundle, const J &writer, const J &fixture) {
  auto list_cases = array();
  for (const auto &test : fixture["cases"])
    if (!test.get("direct_only", false).asBool())
      list_cases.append(test);
  const auto read = goal("nested_lists"), schedule = goal("parallel_layers");
  const auto lists = array({"nested_lists", writer_id});
  const auto waves = array({"read_named_sets", "schedule", writer_id});
  const auto base = verified_base();
  const auto baseline_lists = emit_json_file_suite(work, base, "baseline-lists", read, lists, list_cases);
  const auto staged_lists = emit_json_file_suite(work, bundle, "staged-lists", read, lists, list_cases);
  const auto baseline_waves = emit_json_file_suite(work, base, "baseline-waves", schedule, waves,
                                                  fixture["schedule"]);
  const auto staged_waves = emit_json_file_suite(work, bundle, "staged-waves", schedule, waves,
                                                fixture["schedule"]);
  check(baseline_lists == staged_lists && baseline_waves == staged_waves,
        "Nested writer differs between active and staged programs");
  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), writer));
  const auto reduced_lists = sink_removed(cut, work / "removed-lists", read, writer, array({"nested_lists"}));
  const auto reduced_waves = sink_removed(cut, work / "removed-waves", schedule, writer,
                                         array({"read_named_sets", "schedule"}));
  const auto rows = load(cut / "providers/contracts.json")["providers"];
  auto sibling = writer;
  sibling["id"] = "write_named_lists";
  sibling["from"] = "named_lists";
  sibling["call"] = "bricks::save_named";
  check(std::count(rows.begin(), rows.end(), sibling) == 1, "Wrong remaining named-list writer");
  const auto named = emit_json_file_suite(work, cut, "remaining-named-writer", goal("named_lists"),
      array({"named_lists", "write_named_lists"}), array({fixture["sibling"]}));
  return object({{"lists", object({{"baseline", baseline_lists}, {"staged", staged_lists},
                                    {"removed", reduced_lists}})},
                 {"waves", object({{"baseline", baseline_waves}, {"staged", staged_waves},
                                    {"removed", reduced_waves}})},
                 {"removed_bundle_sha256", digest(cut / "SHA256SUMS")},
                 {"remaining_named_writer", named}});
}

J saved_h085(const Path &work, const Path &bundle, const J &job) {
  const auto scope = job["scheduler"];
  const auto manifest = project_file(runs, scope["manifest"].asString());
  const auto files = pinned(manifest, scope["sha256"])["files"];
  const auto prior = pinned(manifest.parent_path() / "saved-use.json", files["saved-use.json"]);
  const auto ref = job["saved_interpretation"];
  const auto archived = pinned(project_file(runs, ref["path"].asString()), ref["sha256"]);
  const auto requirement = archived["roles"][0u]["requirement"];
  check(prior["request"] == "H085" && prior["saved_interpretation"] == ref &&
            archived["input_type"] == "text/tab-separated-values" &&
            archived["roles"].size() == 1 && archived["roles"][0u]["output_type"] == "application/json" &&
            prior["steps"][2u]["provider"] == writer_id,
        "H085 saved route differs from the pinned schedule receipt");
  const auto fresh = plan(bundle, spec_for("text/tab-separated-values", "application/json", requirement),
                          work / "saved-h085");
  const auto &provider = fresh["providers"][0u];
  check(fresh["providers"].size() == 1 && fresh["interpretation_errors"].empty() &&
            provider["status"] == "partial" && provider["plan"]["steps"] == prior["steps"] &&
            provider["typed_gaps"] == prior["typed_gaps"] && provider["uncovered"] == prior["uncovered"],
        "H085 saved writer replay changed the scheduling boundary");
  return prior;
}

J writer_environment(const Path &stage, const Path &exe, J tools, const J &src) {
  for (const auto &notice : src["dependency_notices"]) {
    const auto path = notice["path"].asString();
    const auto raw = bytes(project_file("/usr/share/licenses", path));
    check(sha(raw) == notice["sha256"].asString(), "Changed nested writer dependency notice");
    save(stage / "notices" / path, raw);
  }
  auto env = path_client_environment(exe, tools);
  std::istringstream libs(run({"ldd", exe}));
  for (std::string line; std::getline(libs, line);) {
    std::istringstream row(line);
    std::string soname, arrow, file;
    if (row >> soname >> arrow >> file && soname == "libQt6Core.so.6" && arrow == "=>")
      env["qt_core_sha256"] = digest(file);
  }
  env["pugixml_version"] = run({"pkg-config", "--modversion", "pugixml"});
  check(env["qt_core_sha256"] == src["qt_core_sha256"] && env["qt_version"] == src["qt_version"] &&
            env["pugixml_version"] == src["pugixml_version"] && tools == file_qualification_tools(),
        "Changed nested writer runtime or compiler inputs");
  return env;
}
} // namespace

Path qualify_nested_writer(const Path &package, const std::string &pin, const Path &registry,
                           const std::string &registry_pin) {
  verify(package, pin);
  const auto src = sources()["retained-nested-lists"];
  const auto job = retained_binding_job(registry, writer_id, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", writer_id) &&
            job["source"] == src["id"] && job["route"] == "direct" &&
            job["stream"] == "foundational" && job["tests"] == "v5/fixtures/write-nested-lists.json" &&
            !job["approval_reference"].asString().empty(),
        "Unapproved or changed nested-list writer job");
  const auto bundle = package / "bundle";
  const auto writer = object({{"id", writer_id}, {"brick", "j85"}, {"header", "structure.hpp"},
                              {"call", "bricks::save_groups"}, {"args", array()},
                              {"from", "layers"}, {"to", "out:application/json"}});
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  check(job["callable"] == writer["call"] && std::count(rows.begin(), rows.end(), writer) == 1,
        "Wrong parameter-free layers writer registration");
  const auto record = file_binding_identity(writer, bundle);
  const auto scheduler = precedence(package, pin, job, record);
  const auto work = fresh_run("v5-write-nested-lists"), stage = work / ".stage";
  fs::create_directory(work / ".test-programs");
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  for (const auto &file : source["unchanged_members"].getMemberNames())
    check(digest(bundle / file) == source["unchanged_members"][file][1u].asString(),
          "Nested writer source closure differs from its archive");
  const auto ref = job["registration"];
  const auto registration = run({"git", "-C", main_repo, "show",
                                  src["revision"].asString() + ":" + ref["path"].asString()});
  check(sha(registration) == ref["sha256"].asString() &&
            registration.find("adapter(base, \"write_\" + base,") != std::string::npos &&
            registration.find("port == \"layers\" ? \"bricks::save_groups\"") != std::string::npos,
        "Archived layers writer registration changed");
  for (const auto &[from, to] : std::map<std::string, std::string>{
           {"write-nested-lists.json", "spec.json"}, {"write-nested-lists-client.cpp", "client.cpp"},
           {"write-nested-lists-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto spec = load(stage / "spec.json");
  const auto raw_examples = archive_member(src, src["examples"].asString());
  check(sha(raw_examples) == src["examples_sha256"].asString() && spec["binding"] == record["key"],
        "Nested writer examples or exact fixture binding changed");
  const auto gallery = parse(raw_examples);
  const auto &example = gallery["cases"]["nested_lists"];
  const auto &witness = spec["cases"][0u];
  const auto input = QByteArray::fromStdString(witness["input"].asString());
  check(example["expected"] == witness["expected"] &&
            gallery["files_hex"][example["source"].asString()] == input.toHex().toStdString(),
        "Nested writer upstream round trip differs from the pinned example");
  source["binding"] = writer;
  source["job"] = job;
  source["scheduler"] = scheduler;
  source["archived_round_trip"] = example;
  write(stage / "source.json", source);
  const auto tools = file_qualification_tools();
  const auto exe = work / ".test-programs/direct";
  write(stage / "standalone.json", direct_writer(work, stage, exe, spec["cases"]));
  write(stage / "integration.json", ordinary_writer(work, bundle, writer, spec));
  write(stage / "saved-use.json", saved_h085(work, bundle, job));
  write(stage / "environment.json", writer_environment(stage, exe, tools, src));
  auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  contract["qualification"]["scope"] =
      "Detached local evidence for nested JSON text on pinned Qt6Core and Linux/ext4. "
      "Byte replacement and destination faults cover the recorded cases.";
  validate(contract, load(package / "contract.schema.json"));
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace v5
