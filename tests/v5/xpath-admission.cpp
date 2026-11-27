#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QByteArray>
#include "xpath-input.hpp"
#include <algorithm>
#include <iostream>
#include <map>

using namespace v5;

namespace {
using namespace xpath_pilot;
const std::string snapshot_path = "/checked.xml";

J check_snapshot(const Path &self, const std::string &scope,
                 const std::optional<std::string> &document, const std::string &xpath) {
  if (!document)
    return object({{"status", "input_missing"}, {"selector_sha256", sha(xpath)}});
  if (document->size() > document_limit || xpath.size() > selector_limit)
    return object({{"status", xpath.size() > selector_limit ? "selector_limit" : "document_limit"},
                   {"document_sha256", sha(*document)}, {"selector_sha256", sha(xpath)},
                   {"document_bytes", Json::UInt64(document->size())}});
  const auto hex = [](const auto &input) {
    return QByteArray::fromStdString(input).toHex().toStdString();
  };
  auto args = sandbox(self);
  args.push_back(scope);
  const auto request = object({{"document_hex", hex(*document)}, {"selector_hex", hex(xpath)}});
  const auto result = parse(run(args, {.input = dump(request, false), .seconds = 8, .probe_limits = true}));
  check(result["document_sha256"] == sha(*document) && result["selector_sha256"] == sha(xpath),
        "Input check differs from the captured bytes");
  return result;
}

Strings snapshot_sandbox(const Path &program, const Path &writable = {}) {
  auto args = sandbox(program, writable);
  args.insert(args.end() - 1, {"--ro-bind-data", "0", snapshot_path});
  return args;
}

struct Program {
  Path path;
  std::string pin, emission_pin;
};

Program build_program(const Path &bundle, const Path &work, const Path &program,
             const std::string &operation, const std::string &xpath) {
  const auto spec = spec_for("application/xml", "application/json",
      object({{"outcome", operation}, {"parameters", object({{"xpath", xpath}})},
              {"uncovered", array()}}));
  const auto emitted = complete_file_plan(bundle, work, spec, array({operation, "write_texts"}));
  build_emission(emitted, work, program, "g++-15");
  write(work / "snapshot-spec.json", spec);
  return {program, digest(program), digest(work / "component.hpp")};
}

J verified_bindings(const Path &bundle, const J &preflight) {
  auto bindings = object();
  const auto definitions = load(bundle / "providers/contracts.json");
  const auto &rows = definitions["providers"];
  for (const auto &candidate : preflight["candidates"]) {
    const auto &binding = candidate["binding"], &evidence = candidate["evidence"];
    const auto operation = binding["key"]["binding_id"].asString();
    const auto manifest_path = project_file(runs, evidence["manifest"].asString());
    check(digest(manifest_path) == evidence["manifest_sha256"].asString(), "Changed reader archive");
    const auto manifest = load(manifest_path);
    const auto directory = manifest_path.parent_path();
    const auto contract = load(directory / "contract.json");
    const auto proof = load(directory / "source.json");
    const auto &raw = proof["binding"], &iface = contract["interface"];
    auto exact = file_binding_identity(raw, bundle);
    exact.removeMember("contract_sha256");
    exact.removeMember("qualification");
    check(digest(directory / "source.json") == manifest["files"]["source.json"].asString() &&
              digest(directory / "contract.json") == evidence["contract_sha256"].asString() &&
              manifest["files"]["contract.json"] == evidence["contract_sha256"] &&
              manifest["binding_id"] == binding["logical_id"] &&
              std::count(rows.begin(), rows.end(), raw) == 1 &&
              exact == binding && raw["id"] == raw["effect"] &&
              raw["args"] == array({"xpath"}) && raw["from"] == "in:application/xml" && raw["to"] == "strings" &&
              iface["parameters"] == object({{"xpath", "text"}}) &&
              definitions["outcomes"][operation]["parameters"] == iface["parameters"] &&
              !bindings.isMember(operation),
          "Reader evidence differs from its exact selector binding: " + operation);
    const auto &scope = candidate["ordinary"]["declared_scope"]["xpath_result"];
    check(scope == "node_set" || scope == "element_nodes", "Unrecognized scoped XPath result");
    bindings[operation] = object({{"binding", binding}, {"contract_sha256", evidence["contract_sha256"]},
        {"archive_sha256", evidence["manifest_sha256"]}, {"result_scope", scope}});
  }
  check(bindings.size() == 4, "The isolated pilot expects all four XPath readers");
  return bindings;
}

struct Case {
  std::string label, operation, selector, status;
  std::optional<std::string> document;
  J value;
};

std::vector<Case> cases(const J &fixture, const J &bindings) {
  std::vector<Case> result;
  for (const auto &entry : fixture["selectors"]) {
    const auto id = entry["id"].asString(), xpath = entry["xpath"].asString();
    for (const auto &probe : entry["probes"]) {
      const auto label = probe["id"].asString();
      const auto &data = fixture["documents"][probe["document"].asString()];
      const auto document = data.isNull() ? std::optional<std::string>{} : data.asString();
      for (const auto &operation : bindings.getMemberNames()) {
        const auto &value = probe["expected"][operation];
        std::string status = "accepted";
        if (!document)
          status = "input_missing";
        else if (id == "scalar")
          status = "selector_result_type";
        else if (id == "invalid")
          status = "selector_syntax";
        else if (id == "nul-selector")
          status = "selector_nul";
        else if (label == "utf8-nul-suffix")
          status = "document_nul";
        else if (label == "malformed-file" || label == "empty-file")
          status = "document_xml";
        else if (operation == "xml_paths" && (id == "attributes" || id == "mixed-union" ||
                                               label == "mixed-content-document"))
          status = "non_element_result";
        check(status != "accepted" || value.isArray(), "Missing independent output oracle");
        result.push_back({label, operation, xpath, status, document, value});
      }
    }
  }
  const std::string standard = "<?xml version='1.0' encoding='UTF-8'?><manifest><bay>ok</bay></manifest>";
  const std::string selector = "/manifest/dock | /manifest/bay";
  result.insert(result.end(), {
      {"invalid-utf8-tail", "xml_text", selector, "document_utf8", standard + '\xc3', {}},
      {"invalid-utf8-selector", "xml_text", selector + '\xc3', "selector_utf8", standard, {}},
      {"second-document-root", "xml_text", selector, "document_xml", standard + "<extra/>", {}},
      {"illegal-character-reference", "xml_text", selector, "document_xml", "<manifest>&#0;</manifest>", {}},
      {"doctype", "xml_text", selector, "document_dtd", "<!DOCTYPE manifest><manifest/>", {}},
      {"other-encoding", "xml_text", selector, "document_encoding",
          "<?xml version='1.0' encoding='ISO-8859-1'?><manifest/>", {}},
      {"utf8-bom", "xml_text", selector, "accepted", "\xef\xbb\xbf" + standard, array({"ok"})},
      {"document-budget", "xml_text", selector, "document_limit", std::string(document_limit + 1, ' '), {}},
      {"selector-budget", "xml_text", std::string(selector_limit + 1, ' '), "selector_limit", standard, {}},
  });
  return result;
}

J prove_snapshot(const Path &self, const Path &directory, const Program &program,
                 const Case &test, const J &guarded, const std::string &scope,
                 const std::string &mixed) {
  const auto source = directory / "mutable-original.xml";
  save(source, *test.document);
  const auto snapshot = bytes(source);
  const auto before = check_snapshot(self, scope, snapshot, test.selector);
  check(before == guarded && before["status"] == "accepted", "Captured element document lacks evidence");
  save(source, mixed);
  const auto changed = check_snapshot(self, scope, bytes(source), test.selector);
  check(changed["status"] == "non_element_result" && changed["document_sha256"] != before["document_sha256"],
        "An input mutation reused prior element evidence");

  auto hash_args = snapshot_sandbox("/usr/bin/sha256sum");
  hash_args.push_back(snapshot_path);
  check(run(hash_args, {.input = snapshot}) == sha(snapshot) + "  " + snapshot_path + "\n",
        "Mounted input digest differs from the admitted snapshot");
  auto write_args = snapshot_sandbox("/usr/bin/truncate");
  append(write_args, {"-s", "0", snapshot_path});
  const auto mutation = execute(write_args, {.input = snapshot});
  check(mutation.status == 1 && mutation.err.find("Read-only file system") != std::string::npos,
        "Admitted snapshot could be modified");
  const auto destination = directory / "snapshot-transfer";
  fs::create_directory(destination);
  auto deliver = snapshot_sandbox(program.path, destination);
  append(deliver, {snapshot_path, "out.json"});
  run(deliver, {.input = snapshot, .seconds = 8, .probe_limits = true});
  check(load(destination / "out.json") == test.value,
        "Delivery did not use the admitted document after its source path changed");
  return object({{"captured", before}, {"source_after_replacement", changed},
                 {"mounted_input_sha256", sha(snapshot)}, {"mount_write_exit", mutation.status},
                 {"delivered_output_sha256", digest(destination / "out.json")}});
}
} // namespace

int main(int argc, char **argv) try {
  check(argc == 7, "Usage: v5-xpath-admission PACKAGE SHA REVIEW SHA CASES SHA");
  const Path self = fs::canonical(argv[0]), package = fs::canonical(argv[1]), bundle = package / "bundle";
  const auto validator = fs::canonical(self.parent_path() / "v5-xpath-input");
  const Path review = fs::canonical(argv[3]), fixture = fs::canonical(argv[5]);
  check(digest(review) == argv[4] && digest(fixture) == argv[6], "Changed review or independent fixture");
  verify(package, argv[2]);
  const auto preflight = load(review), oracle = load(fixture);
  check(preflight["schema"] == "unllm.qualified-batch-review/1" &&
            preflight["evidence_profile"] == "xml-xpath/1" && preflight["admission"] == "review-only" &&
            preflight["package_sha256"].asString() == argv[2] &&
            oracle["schema"] == "unllm.xml-reader-preflight-cases/1" &&
            oracle["catalog"]["sha256"].asString() == argv[2],
        "Pilot inputs differ from the admitted research context");
  const auto pugixml = digest("/usr/lib/libpugixml.so.1.16");
  const auto tools = file_qualification_tools();
  for (const auto &candidate : preflight["candidates"])
    check(candidate["ordinary"]["pugixml_sha256"].asString() == pugixml, "Different XPath runtime");
  const auto bindings = verified_bindings(bundle, preflight);
  const auto work = fresh_run("v5-xpath-admission"), scratch = work / ".test-programs";
  fs::create_directory(scratch);
  std::map<std::pair<std::string, std::string>, Program> programs;
  auto results = array();
  J snapshot_control;
  for (const auto &test : cases(oracle, bindings)) {
    const auto case_dir = work / "cases" / std::to_string(results.size());
    const auto scope = bindings[test.operation]["result_scope"].asString();
    const auto guarded = check_snapshot(validator, scope, test.document, test.selector);
    check(guarded["status"] == test.status, "Unexpected guard verdict: " + test.operation + "/" +
          test.label + " (" + guarded["status"].asString() + ")");
    const Program *program = nullptr;
    J binary;
    if (guarded["status"] == "accepted") {
      const auto key = std::pair(test.operation, test.selector);
      auto slot = programs.find(key);
      if (slot == programs.end()) {
        const auto number = std::to_string(programs.size());
        slot = programs.emplace(key, build_program(bundle, work / "emissions" / number,
                                          scratch / number, test.operation, test.selector)).first;
      }
      program = &slot->second;
      binary = object({{"program_sha256", program->pin}, {"emission_sha256", program->emission_pin}});
    }
    auto effects = array();
    for (const bool existing : {false, true}) {
      const auto destination = case_dir / (existing ? "existing" : "absent");
      const auto output = destination / "out.json";
      fs::create_directories(destination);
      if (existing)
        save(output, "sentinel");
      if (program) {
        // The emitted program opens only the read-only mount of the checked buffer.
        auto args = snapshot_sandbox(program->path, destination);
        append(args, {snapshot_path, "out.json"});
        run(args, {.input = *test.document, .seconds = 8, .probe_limits = true});
        const auto value = load(output);
        check(value == test.value, "Delivered output differs from independent oracle: " + test.label);
        verify_scoped_json_records(value, preflight["writer_scope"]);
      } else {
        check(existing ? bytes(output) == "sentinel" : !fs::exists(output),
              "A refused delivery touched its destination");
      }
      effects.append(object({{"prior", existing ? "existing" : "absent"},
          {"result_sha256", fs::exists(output) ? J(digest(output)) : J()}}));
    }
    if (test.operation == "xml_paths" && test.label == "element-only-document") {
      check(program && snapshot_control.isNull(), "Snapshot control requires one admitted program");
      snapshot_control = prove_snapshot(validator, case_dir, *program, test, guarded, scope,
                                        oracle["documents"]["mixed"].asString());
    }
    results.append(object({{"case", test.label}, {"binding", test.operation}, {"check", guarded},
                           {"program", binary}, {"destinations", effects}}));
  }
  check(snapshot_control.isObject(), "Missing snapshot substitution control");
  check(tools == file_qualification_tools() && pugixml == digest("/usr/lib/libpugixml.so.1.16"),
        "XPath runtime or emitter tools changed during the pilot");
  const auto receipt = object({{"schema", "unllm.xpath-admission-pilot/1"},
      {"scope", "Private UTF-8 DTD-free snapshot pilot with bounded inputs and the existing scoped writer"},
      {"catalog_sha256", argv[2]}, {"review_sha256", argv[4]}, {"oracle_sha256", argv[6]},
      {"runner_sha256", digest(self)}, {"validator_sha256", digest(validator)}, {"pugixml_sha256", pugixml},
      {"qt_core_sha256", digest("/usr/lib/libQt6Core.so.6")},
      {"sandbox_sha256", digest("/usr/bin/bwrap")}, {"compiler_sha256", digest("/usr/bin/g++-15")},
      {"emission_tools", tools},
      {"document_byte_limit", Json::UInt64(document_limit)}, {"selector_byte_limit", Json::UInt64(selector_limit)},
      {"bindings", bindings}, {"program_count", Json::UInt64(programs.size())},
      {"snapshot_transport", snapshot_control}, {"cases", results}});
  write(work / ".receipt.json", receipt);
  run({"sync", "-f", work / ".receipt.json"});
  fs::remove_all(scratch);
  fs::rename(work / ".receipt.json", work / "receipt.json");
  const auto out = work / "receipt.json";
  std::cout << out.string() << '\n' << digest(out) << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
