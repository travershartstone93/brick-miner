#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
const std::string operation = "xml_attributes";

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

J ordinary_xml(const Path &work, const Path &bundle, const J &binding, const J &fixture) {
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
    check(baseline == staged, "Retained XML attribute reader changed between catalog arms");
    const auto removed = plan(cut, spec, work / ("removed-" + suffix));
    check(removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
              removed["providers"].isArray() && removed["providers"].empty() &&
              removed["gaps"]["r"].asString().find(operation) != std::string::npos,
          "Exact XML attribute removal did not block the fixed selector");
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
  const auto sibling = select_binding(rows, "xml_text", "x06", "in:application/xml", "strings");
  check(sibling["header"] == binding["header"] && sibling["id"] == "xml_text" &&
            sibling["call"] == "bricks::xml_text", "Wrong remaining XML value reader");
  const auto &value_test = fixture["text_sibling"];
  const auto values = emit_json_file_suite(work, cut, "remaining-xml-text",
      goal("xml_text", object({{"xpath", value_test["xpath"]}})),
      array({"xml_text", "write_texts"}), array({value_test}));
  return object({{"trials", trials}, {"invalid_parameters", invalid_parameters},
                 {"removed_bundle_sha256", digest(cut / "SHA256SUMS")}, {"remaining_xml_text", values}});
}

J saved_h047(const Path &work, const Path &bundle, const J &job, const J &fixture) {
  const auto interpretation = pinned(job["saved_interpretation"]);
  const auto prior = pinned(job["saved_emission"]);
  const auto &roles = interpretation["roles"];
  auto comparisons = array();
  check(interpretation["input_type"] == "application/xml" && roles.size() == 2 &&
            prior["providers"].size() == roles.size(), "Unexpected saved H047 roles");
  const auto xpath = fixture["saved_xpath"];
  auto witness = std::find_if(fixture["cases"].begin(), fixture["cases"].end(), [&](const J &test) {
    return test["name"] == "saved-h047-attribute-names" && test["xpath"] == xpath;
  });
  check(witness != fixture["cases"].end(), "Missing H047 selector fixture");
  const auto op = object({{"outcome", operation}, {"parameters", object({{"xpath", xpath}})}});
  for (Json::ArrayIndex i = 0; i < roles.size(); ++i) {
    const auto &role = roles[i];
    const auto &req = role["requirement"];
    const auto &before = prior["providers"][i];
    check(role["output_type"] == "text/plain" && req["operations"] == array({op}) &&
              !req["uncovered"].empty() && before["status"] == "partial" &&
              before["plan"]["steps"][0u]["provider"] == operation &&
              before["plan"]["steps"][1u]["provider"] == "write_lines",
          "Saved H047 attribute-only selection changed");
    const auto fresh = plan(bundle, spec_for("application/xml", "text/plain", req),
                            work / ("saved-h047-" + std::to_string(i)));
    const auto &p = fresh["providers"][0u];
    check(fresh["providers"].size() == 1 && fresh["interpretation_errors"].empty() &&
              fresh["clarifications"].empty() && p["status"] == before["status"] &&
              p["plan"]["steps"] == before["plan"]["steps"] &&
              p["typed_gaps"].empty() && p["uncovered"] == before["uncovered"],
          "Saved H047 no longer reproduces the missing semantic operations");
    comparisons.append(object({{"role", role["id"]}, {"steps", p["plan"]["steps"]},
                               {"typed_gaps", p["typed_gaps"]}, {"uncovered", p["uncovered"]}}));
  }
  return object({{"request", "H047"}, {"source", job["saved_interpretation"]},
                 {"emission", job["saved_emission"]}, {"roles", comparisons},
                 {"witness", witness->get("name", "")}, {"attribute_names", (*witness)["expected"]}});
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
} // namespace

Path qualify_xml_attributes(const Path &package, const std::string &pin,
                             const Path &registry, const std::string &registry_pin) {
  verify(package, pin);
  const auto src = sources()["retained-nested-lists"];
  const auto job = retained_binding_job(registry, operation, registry_pin);
  check(src["approval"] == "local-pilot" && src["method"] == "reviewed-local-git-archive" &&
            digest(src["archive"].asString()) == src["sha256"].asString() &&
            job == retained_binding_job(v5_root() / "sources.json", operation) &&
            job["source"] == src["id"] && job["route"] == "direct" && job["stream"] == "foundational" &&
            job["tests"] == "v5/fixtures/xml-attributes.json" && !job["approval_reference"].asString().empty(),
        "Unapproved or changed XML attribute job");
  const auto bundle = package / "bundle";
  const auto defs = load(bundle / "providers/contracts.json");
  const auto binding = select_binding(defs["providers"], operation, "x08", "in:application/xml", "strings");
  const auto record = file_binding_identity(binding, bundle);
  const auto ledger = pinned(job["priority"]);
  const auto &selected = ledger["needs_evidence_with_saved_interpretation_use"][0u];
  const auto &rows = ledger["active_bindings"];
  const auto ranked = std::find_if(rows.begin(), rows.end(), [&](const J &entry) {
    return entry["ledger_revision"] == selected["ledger_revision"];
  });
  check(ledger["catalog_sha256"] == pin && selected["binding"] == record["key"] &&
            selected["requests"] == array({"H047"}) && ranked != rows.end() &&
            (*ranked)["disposition"] == "pending-qualification" &&
            (*ranked)["binding"]["key"] == record["key"] &&
            (*ranked)["binding"]["binding_sha256"] == record["binding_sha256"] &&
            (*ranked)["binding"]["header_sha256"] == record["header_sha256"] &&
            binding["id"] == operation && binding["call"] == job["callable"] &&
            binding["args"] == array({"xpath"}) &&
            defs["outcomes"][operation]["parameters"] == object({{"xpath", "text"}}),
        "XML attribute binding differs from the reviewed priority or parameter interface");
  const auto work = fresh_run("v5-xml-attributes"), stage = work / ".stage";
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
        "XML attribute declaration changed");
  for (const auto &[from, to] : std::map<std::string, std::string>{
           {"xml-attributes.json", "spec.json"}, {"xml-attributes-client.cpp", "client.cpp"},
           {"xml-attributes-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto fixture = load(stage / "spec.json");
  const auto raw_examples = archive_member(src, src["examples"].asString());
  check(sha(raw_examples) == src["examples_sha256"].asString() && fixture["binding"] == record["key"],
        "XML attribute examples or fixture binding changed");
  const auto gallery = parse(raw_examples);
  const auto example = gallery["cases"][operation];
  const auto &witness = fixture["cases"][0u];
  const auto input = QByteArray::fromStdString(witness["input"].asString());
  check(example["expected"] == witness["expected"] && example["params"]["xpath"] == witness["xpath"] &&
            gallery["files_hex"][example["source"].asString()] == input.toHex().toStdString(),
        "XML attributes differ from the pinned upstream example");
  const auto runtime = job["runtime"];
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
  write(stage / "source.json", source);
  const auto tools = file_qualification_tools();
  const auto exe = work / ".test-programs/direct";
  write(stage / "standalone.json", direct_xml(work, stage, exe, fixture["cases"]));
  write(stage / "integration.json", ordinary_xml(work, bundle, binding, fixture));
  write(stage / "saved-use.json", saved_h047(work, bundle, job, fixture));
  write(stage / "environment.json", runtime_environment(exe, src, runtime, tools));
  auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  contract["qualification"]["scope"] =
      "Detached local evidence on pugixml 1.16. Element attributes tested in document and attribute "
      "source order. Ordinary XPath scope is NUL-free.";
  validate(contract, load(package / "contract.schema.json"));
  return seal_file_qualification(work, package, pin, array({record}), 0, contract);
}
} // namespace v5
