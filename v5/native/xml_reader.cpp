#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
struct XmlSibling {
  std::string operation, component, fixture;
};

struct XmlReader {
  std::string operation, component, fixture, request;
  std::string saved_output, saved_writer, witness, result_field;
  std::vector<XmlSibling> siblings;
  Json::ArrayIndex role_count;
  std::string qualification;
};

J pinned(const J &ref) {
  const auto raw = bytes(project_file(runs, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "Changed XML input " + ref["path"].asString());
  return parse(raw);
}

J goal(const std::string &outcome, const J &parameters) {
  return spec_for("application/xml", "application/json",
                  object({{"outcome", outcome}, {"parameters", parameters}, {"uncovered", array()}}));
}

J direct_xml(const Path &work, const Path &stage, const Path &exe, const J &cases) {
  Strings command{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I", stage / "original/providers",
                 stage / "client.cpp", "-o", exe};
  append(command, flags({"Qt6Core", "pugixml", "jsoncpp"}));
  run(command);
  auto results = array();
  for (const auto &test : cases) {
    const auto name = test["name"].asString();
    const auto input = dump(test["xpath"]);
    const auto first = observe_json_file(exe, work / "direct" / name, test,
                                         JsonFileProbe::direct_reader, false, input);
    check(first == observe_json_file(exe, work / "direct-repeat" / name, test,
                                      JsonFileProbe::direct_reader, false, input),
          "Direct XPath result did not reproduce " + name);
    results.append(first);
  }
  return object({{"processes_per_case", 2}, {"cases", results}});
}

J ordinary_xml(const Path &work, const Path &bundle, const J &binding, const J &fixture,
                const XmlReader &reader) {
  const auto &operation = reader.operation;
  std::map<std::string, J> groups;
  for (const auto &test : fixture["cases"])
    if (!test.get("direct_only", false).asBool())
      groups[test["xpath"].asString()].append(test);
  const auto cut = work / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), binding));
  auto trials = array(), invalid_parameters = array();
  const auto chain = array({operation, "write_texts"});
  const auto base = verified_base();
  unsigned index = 0;
  for (const auto &[xpath, tests] : groups) {
    const auto spec = goal(operation, object({{"xpath", xpath}}));
    const auto suffix = std::to_string(index++);
    const auto baseline = emit_json_file_suite(work, base, "baseline-" + suffix, spec, chain, tests);
    const auto staged = emit_json_file_suite(work, bundle, "staged-" + suffix, spec, chain, tests);
    check(baseline == staged, "Retained XML reader changed between catalog arms");
    const auto removed = plan(cut, spec, work / ("removed-" + suffix));
    check(removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
              removed["providers"].isArray() && removed["providers"].empty() &&
              removed["gaps"]["r"].asString().find(operation) != std::string::npos,
          "Exact XML reader removal did not block the fixed selector");
    trials.append(object({{"xpath", xpath}, {"baseline", baseline}, {"staged", staged},
                          {"removed_gaps", removed["gaps"]}}));
  }
  for (const auto &test : fixture["invalid_parameters"]) {
    const auto name = test["name"].asString();
    const auto rejected = plan(bundle, goal(operation, test["parameters"]), work / ("invalid-" + name));
    check(rejected["providers"].isArray() && rejected["providers"].empty() &&
              !rejected["interpretation_errors"].empty(), "Wrong parameter type was planned: " + name);
    invalid_parameters.append(object({{"name", name}, {"errors", rejected["interpretation_errors"]}}));
  }
  const auto rows = load(cut / "providers/contracts.json")["providers"];
  auto receipt = object({{"trials", trials}, {"invalid_parameters", invalid_parameters},
                          {"removed_bundle_sha256", digest(cut / "SHA256SUMS")}});
  for (const auto &control : reader.siblings) {
    const auto sibling = select_binding(rows, control.operation, control.component,
                                        "in:application/xml", "strings");
    check(sibling["header"] == binding["header"] && sibling["id"] == control.operation &&
              sibling["call"] == "bricks::" + control.operation, "Wrong remaining XML reader");
    const auto &test = fixture[control.fixture];
    receipt["remaining_" + control.operation] = emit_json_file_suite(
        work, cut, "remaining-" + replace(control.operation, "_", "-"),
        goal(control.operation, object({{"xpath", test["xpath"]}})),
        array({control.operation, "write_texts"}), array({test}));
  }
  return receipt;
}

J fixed_xml_context(const Path &package, const std::string &pin, const J &job) {
  const auto preflight = pinned(job["preflight"]);
  const auto &provider = preflight["providers"][0u];
  check(preflight["providers"].size() == 1 && provider["status"] == "complete" &&
            provider["typed_gaps"].empty(), "Pinned XML planner preflight is incomplete");
  return object({{"writer", review_scoped_json_writer(package, pin, job["writer"])},
                 {"emission_sha256", sha(provider["source"].asString())}});
}

J stable_unique(const J &input) {
  auto output = array();
  for (const auto &text : input)
    if (std::find(output.begin(), output.end(), text) == output.end())
      output.append(text);
  return output;
}

J saved_xml_use(const Path &work, const Path &bundle, const J &job, const J &fixture,
                 const XmlReader &reader) {
  const auto &operation = reader.operation;
  const auto interpretation = pinned(job["saved_interpretation"]);
  const auto prior = pinned(job["saved_emission"]);
  const auto &roles = interpretation["roles"];
  auto comparisons = array();
  check(interpretation["input_type"] == "application/xml" && roles.size() == reader.role_count &&
            prior["providers"].size() == roles.size(), "Unexpected saved XML roles");
  const auto xpath = fixture["saved_xpath"];
  auto witness = std::find_if(fixture["cases"].begin(), fixture["cases"].end(), [&](const J &test) {
    return test["name"].asString() == reader.witness && test["xpath"] == xpath;
  });
  check(witness != fixture["cases"].end(), "Missing saved XML selector fixture");
  const auto op = object({{"outcome", operation}, {"parameters", object({{"xpath", xpath}})}});
  for (Json::ArrayIndex i = 0; i < roles.size(); ++i) {
    const auto &role = roles[i];
    const auto &req = role["requirement"];
    const auto &before = prior["providers"][i];
    check(role["output_type"].asString() == reader.saved_output && req["operations"] == array({op}) &&
              !req["uncovered"].empty() && before["status"] == "partial" &&
              before["plan"]["steps"][0u]["provider"] == operation &&
              before["plan"]["steps"][1u]["provider"].asString() == reader.saved_writer,
          "Saved XML selection changed");
    const auto fresh = plan(bundle, spec_for("application/xml", reader.saved_output, req),
                            work / ("saved-" + reader.fixture + "-" + std::to_string(i)));
    const auto &p = fresh["providers"][0u];
    check(fresh["providers"].size() == 1 && fresh["interpretation_errors"].empty() &&
              fresh["clarifications"].empty() && p["status"] == before["status"] &&
              p["plan"]["steps"] == before["plan"]["steps"] &&
              p["typed_gaps"].empty() && p["uncovered"] == before["uncovered"],
          "Saved XML route no longer reproduces the missing semantic operations");
    comparisons.append(object({{"role", role["id"]}, {"steps", p["plan"]["steps"]},
                               {"typed_gaps", p["typed_gaps"]}, {"uncovered", p["uncovered"]}}));
  }
  auto result = object({{"request", reader.request}, {"source", job["saved_interpretation"]},
                        {"emission", job["saved_emission"]}, {"roles", comparisons},
                        {"witness", (*witness)["name"]}, {reader.result_field, (*witness)["expected"]}});
  if (operation == "xml_text") {
    const auto expected = fixture["dedup_expected"];
    check(expected == stable_unique((*witness)["expected"]) && expected != (*witness)["expected"],
          "H041 witness does not distinguish stable deduplication");
    auto test = *witness;
    test["expected"] = expected;
    const auto req = object({{"operations", array({
        op, object({{"outcome", "unique_lines"}, {"parameters", object()}})})},
        {"uncovered", array()}});
    result["supplied_dedup_control"] = emit_json_file_suite(
        work, bundle, "with-stable-dedup", spec_for("application/xml", reader.saved_output, req),
        array({"op_0_xml_text", "op_1_unique_lines", reader.saved_writer}), array({test}));
  }
  return result;
}

J runtime_environment(const Path &exe, const J &src, const J &runtime, const J &tools) {
  auto env = path_client_environment(exe, tools);
  std::istringstream libs(run({"ldd", exe}));
  for (std::string line; std::getline(libs, line);) {
    std::istringstream row(line);
    std::string soname, arrow, file;
    if (row >> soname >> arrow >> file && soname.starts_with("libpugixml.so.") && arrow == "=>")
      env["pugixml_sha256"] = digest(file);
  }
  env["pugixml_version"] = run({"pkg-config", "--modversion", "pugixml"});
  check(env["pugixml_sha256"] == runtime["files"]["usr/lib/libpugixml.so.1.16"] &&
            env["pugixml_version"] == src["pugixml_version"] && env["qt_version"] == src["qt_version"] &&
            digest("/usr/lib/libQt6Core.so.6") == src["qt_core_sha256"].asString() &&
            tools == file_qualification_tools(), "Changed XML qualification environment");
  return env;
}
Path qualify_xml_reader(const Path &package, const std::string &pin,
                         const Path &registry, const std::string &registry_pin,
                         const XmlReader &reader) {
  verify(package, pin);
  const auto &operation = reader.operation;
  const bool saved = !reader.request.empty();
  const auto src = sources()["retained-nested-lists"];
  const auto job = retained_binding_job(registry, operation, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", operation) &&
            job["source"] == src["id"] && job["route"] == "direct" && job["stream"] == "foundational" &&
            job["tests"].asString() == "v5/fixtures/" + reader.fixture + ".json" &&
            !job["approval_reference"].asString().empty(),
        "Unapproved or changed XML reader job");
  const auto bundle = package / "bundle";
  const auto defs = load(bundle / "providers/contracts.json");
  const auto binding = select_binding(defs["providers"], operation, reader.component,
                                      "in:application/xml", "strings");
  const auto record = file_binding_identity(binding, bundle);
  const auto ledger = pinned(job["priority"]);
  const auto &selected = ledger["needs_evidence_with_saved_interpretation_use"][0u];
  const auto &rows = ledger["active_bindings"];
  const auto &revision = saved ? selected["ledger_revision"] : job["priority"]["ledger_revision"];
  const auto ranked = std::find_if(rows.begin(), rows.end(), [&](const J &entry) {
    return entry["ledger_revision"] == revision;
  });
  check(ledger["catalog_sha256"] == pin && revision.isString() && ranked != rows.end() &&
            (*ranked)["disposition"] == "pending-qualification" &&
            (*ranked)["binding"]["key"] == record["key"] &&
            (*ranked)["binding"]["binding_sha256"] == record["binding_sha256"] &&
            (*ranked)["binding"]["header_sha256"] == record["header_sha256"] &&
            binding["id"] == operation && binding["call"] == job["callable"] &&
            binding["args"] == array({"xpath"}) &&
            defs["outcomes"][operation]["parameters"] == object({{"xpath", "text"}}),
        "XML reader binding differs from the reviewed priority or parameter interface");
  if (saved)
    check(selected["binding"] == record["key"] && selected["requests"] == array({reader.request}),
          "XML binding differs from the saved interpretation priority");
  else
    check(ledger["needs_evidence_with_saved_interpretation_use"].empty() &&
              (*ranked)["saved_interpretation_requests"].empty() && (*ranked)["supplied_requests"].empty(),
          "Fixed XML qualification conflicts with replay priority");
  const auto work = fresh_run("v5-" + reader.fixture), stage = work / ".stage";
  fs::create_directory(work / ".test-programs");
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  save_file_registry(stage, src, registry, registry_pin);
  for (const auto &file : source["unchanged_members"].getMemberNames())
    check(digest(bundle / file) == source["unchanged_members"][file][1u].asString(),
          "XML binding source closure differs from its archive");
  const auto declaration = operation + "|in:application/xml|strings|" + binding["call"].asString() +
      "|xpath:text|" + defs["outcomes"][operation]["meaning"].asString();
  const auto upstream = archive_member(src, src["documentation"].asString());
  check(sha(upstream) == src["documentation_sha256"].asString() &&
            upstream.find("\n" + declaration + "\n") != std::string::npos,
        "XML reader declaration changed");
  for (const auto &[from, to] : std::map<std::string, std::string>{
           {reader.fixture + ".json", "spec.json"}, {reader.fixture + "-client.cpp", "client.cpp"},
           {reader.fixture + "-annotation.json", "annotation.json"}}) {
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
    if (!saved)
      check(digest(stage / to) == job["fixture_files"][to].asString(),
            "Changed fixed XML fixture: " + from);
  }
  const auto fixture = load(stage / "spec.json");
  const auto raw_examples = archive_member(src, src["examples"].asString());
  check(sha(raw_examples) == src["examples_sha256"].asString() && fixture["binding"] == record["key"],
        "XML reader examples or fixture binding changed");
  const auto gallery = parse(raw_examples);
  const auto example = gallery["cases"][operation];
  const auto &witness = fixture["cases"][0u];
  const auto input = QByteArray::fromStdString(witness["input"].asString());
  check(example["expected"] == witness["expected"] && example["params"]["xpath"] == witness["xpath"] &&
            gallery["files_hex"][example["source"].asString()] == input.toHex().toStdString(),
        "XML reader differs from the pinned upstream example");
  auto runtime = job["runtime"];
  if (job.isMember("runtime_predecessor")) {
    const auto ref = job["runtime_predecessor"];
    const auto manifest = pinned(ref);
    check(manifest["catalog_sha256"] == pin, "XML runtime predecessor has a different parent");
    const auto source_ref = object({
        {"path", (Path(ref["path"].asString()).parent_path() / "source.json").string()},
        {"sha256", manifest["files"]["source.json"]}});
    const auto prior_source = pinned(source_ref);
    check(prior_source["binding"]["id"] == "xml_attributes" &&
              prior_source["unchanged_members"] == source["unchanged_members"],
          "XML runtime predecessor has a different source closure");
    runtime = prior_source["job"]["runtime"];
    source["runtime"] = runtime;
  }
  const auto info = verified_runtime_package(work, runtime);
  check(info.find("\npkgver = " + runtime["pkgver"].asString() + "\n") != std::string::npos &&
            info.find("\nlicense = " + runtime["license"].asString() + "\n") != std::string::npos,
        "Changed signed pugixml package metadata");
  save(stage / "runtime/pugixml.PKGINFO", info);
  for (const auto &notice : src["dependency_notices"]) {
    const auto path = notice["path"].asString();
    const auto raw = bytes(project_file("/usr/share/licenses", path));
    check(sha(raw) == notice["sha256"].asString(), "Changed XML qualification dependency notice");
    save(stage / "notices" / path, raw);
  }
  source["binding"] = binding;
  source["declaration"] = declaration;
  source["archived_example"] = example;
  source["job"] = job;
  const auto context = saved ? J{} : fixed_xml_context(package, pin, job);
  if (!saved)
    source["pipeline"] = context;
  write(stage / "source.json", source);
  const auto tools = file_qualification_tools();
  const auto exe = work / ".test-programs/direct";
  const auto direct = direct_xml(work, stage, exe, fixture["cases"]);
  if (!saved)
    for (const auto &test : direct["cases"])
      if (test["exit"] == 0)
        verify_scoped_json_records(test["value"], context["writer"]);
  write(stage / "standalone.json", direct);
  const auto integration = ordinary_xml(work, bundle, binding, fixture, reader);
  if (saved) {
    write(stage / "saved-use.json", saved_xml_use(work, bundle, job, fixture, reader));
  } else {
    const auto &trials = integration["trials"];
    check(std::count_if(trials.begin(), trials.end(), [&](const J &trial) {
      return trial["xpath"] == witness["xpath"] &&
             trial["baseline"]["emission_sha256"] == context["emission_sha256"];
    }) == 1, "Fixed XML emission differs from the pinned preflight");
  }
  write(stage / "integration.json", integration);
  write(stage / "environment.json", runtime_environment(exe, src, runtime, tools));
  auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  contract["qualification"]["scope"] = reader.qualification;
  validate(contract, load(package / "contract.schema.json"));
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace

Path qualify_xml_attributes(const Path &package, const std::string &pin,
                             const Path &registry, const std::string &registry_pin) {
  return qualify_xml_reader(package, pin, registry, registry_pin,
      {"xml_attributes", "x08", "xml-attributes", "H047", "text/plain", "write_lines",
       "saved-h047-attribute-names", "attribute_names", {{"xml_text", "x06", "text_sibling"}}, 2,
       "Detached local evidence on pugixml 1.16. Element attributes tested in document and attribute "
       "source order. Ordinary XPath scope is NUL-free."});
}

Path qualify_xml_text(const Path &package, const std::string &pin,
                       const Path &registry, const std::string &registry_pin) {
  return qualify_xml_reader(package, pin, registry, registry_pin,
      {"xml_text", "x06", "xml-text", "H041", "application/json", "write_texts",
       "saved-h041-published-titles", "extracted_text", {{"xml_attributes", "x08", "attributes_sibling"}}, 1,
       "Detached local evidence on pugixml 1.16 for selected node text and attribute values in "
       "document order. Ordinary XPath scope is NUL-free."});
}

Path qualify_xml_names(const Path &package, const std::string &pin,
                        const Path &registry, const std::string &registry_pin) {
  return qualify_xml_reader(package, pin, registry, registry_pin,
      {"xml_names", "x05", "xml-names", "", "", "", "", "",
       {{"xml_text", "x06", "text_sibling"}, {"xml_attributes", "x08", "attributes_sibling"}}, 0,
       "Detached local evidence on pugixml 1.16 for selected element and attribute names, "
       "including empty names for tested unnamed nodes. Ordinary XPath scope is NUL-free."});
}

Path qualify_xml_paths(const Path &package, const std::string &pin,
                        const Path &registry, const std::string &registry_pin) {
  return qualify_xml_reader(package, pin, registry, registry_pin,
      {"xml_paths", "x07", "xml-paths", "", "", "", "", "",
       {{"xml_names", "x05", "attribute_names_sibling"}, {"xml_text", "x06", "text_sibling"}}, 0,
       "Detached local evidence on pugixml 1.16 for absolute element paths in document order. "
       "Ordinary XPath scope is NUL-free and selects elements. Direct probes record other node types."});
}
} // namespace v5
