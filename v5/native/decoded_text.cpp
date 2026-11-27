#include "bundle.hpp"
#include "migration_reports.hpp"
#include "queue.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
J pinned(const Path &root, const J &ref) {
  const auto raw = bytes(project_file(root, ref["path"].asString()));
  check(sha(raw) == ref["sha256"].asString(), "Changed decoded-text evidence pin");
  return parse(raw);
}

J runtime(const Path &bundle, const J &profile, const std::string &pin) {
  const auto h3 = pinned(main_repo, profile["h3"])["project_manifest"];
  const auto units = h3["emitted_units"];
  check(h3["catalog_sha256"] == pin && h3["dependency_lock_sha256"] == profile["h3_lock"]["sha256"] &&
            units.size() >= 2 && units[0u]["binding"] == "gzip_intermediate" &&
            units[0u]["component"] == "g83" && units[0u]["to"] == "decoded_bytes" &&
            units[1u]["binding"] == "decoded_text" && units[1u]["component"] == "x09" &&
            units[1u]["from"] == "decoded_bytes" && units[1u]["to"] == "strings",
        "H3 evidence has a different decoder or conversion");
  for (const auto *member : {"headers/gzip_stream.hpp", "headers/text_ops.hpp",
                              "providers/expand_temp.hpp", "providers/provider_types.hpp"})
    check(digest(project_file(bundle, member)) ==
              h3["reused_headers"][member]["sha256"].asString(),
          "H3 implementation changed: " + std::string(member));
  const auto lock = pinned(volume / "unllm", profile["h3_lock"]);
  auto modules = object();
  for (const auto *name : {"Qt6Core", "Qt6Platform", "json-c", "zlib"}) {
    const auto &entry = lock["modules"][name];
    check(digest(entry["metadata"].asString()) == entry["metadata_sha256"].asString() &&
              run({"pkg-config", "--modversion", name}) == entry["version"].asString() + "\n",
          "Installed dependency differs from the H3 lock: " + std::string(name));
    modules[name] = entry;
  }
  return modules;
}

J linked_runtime(const Path &program) {
  auto pins = object();
  std::istringstream linked(run({"ldd", program}));
  for (std::string line; std::getline(linked, line);) {
    std::istringstream fields(line);
    std::string name, arrow, path;
    if (fields >> name >> arrow >> path && arrow == "=>" &&
        (name == "libQt6Core.so.6" || name == "libjson-c.so.5" || name == "libz.so.1"))
      pins[name] = object({{"path", fs::canonical(path).string()}, {"sha256", digest(path)}});
  }
  check(pins.size() == 3, "Missing linked gzip conversion dependencies");
  return pins;
}

J gzip_cases(const J &configured) {
  auto cases = array();
  for (auto test : configured) {
    test["temporary_directory"] = true;
    if (test.isMember("members")) {
      std::string compressed;
      for (const auto &member : test["members"])
        compressed += run({"/usr/bin/gzip", "-n", "-c"}, {.input = member.asString(), .seconds = 8});
      check(!compressed.empty(), "Empty gzip fixture bytes");
      if (test.get("truncate", false).asBool())
        compressed.pop_back();
      test["input_hex"] = QByteArray::fromStdString(compressed).toHex().toStdString();
    }
    cases.append(test);
  }
  return cases;
}

J annotation() {
  auto claim = [](const char *status, const char *detail, J evidence = array()) {
    return object({{"status", status}, {"detail", detail}, {"evidence", evidence}});
  };
  auto claims = object();
  for (const auto *name : {"mathematical_properties", "formal_predicates", "concurrency", "thread_affinity"})
    claims[name] = claim("unknown", "Unmeasured in this qualification.");
  claims["preconditions"] = claim("declared", "The caller supplies a non-null ByteFile whose path remains live for the call.",
                                  array({"source.json", "client.cpp"}));
  claims["postconditions"] = claim("observed", "Returned ordered owned records split at LF on the tested byte files.",
                                   array({"standalone.json", "integration.json"}));
  claims["refinements"] = claim("observed", "Preserved CR, NUL and high bytes in direct probes. The file-to-JSON trials used UTF-8 records.",
                                 array({"spec.json", "standalone.json"}));
  claims["effects"] = claim("observed", "Read the input file without modifying it. A missing decoded file raised a runtime error.",
                              array({"standalone.json"}));
  claims["invariants"] = claim("observed", "Preserved encounter order and empty records on the byte probes.",
                                  array({"standalone.json"}));
  claims["state_protocol"] = claim("observed", "The producer's temporary directory was empty after each tested ordinary execution.",
                                      array({"integration.json"}));
  claims["ownership"] = claim("observed", "Borrowed ByteFile for an eager read. Direct outputs survived release of the caller's path owner.",
                                 array({"client.cpp", "standalone.json"}));
  claims["upstream_usage"] = claim("observed", "The pinned H3 route and the gzip-to-trim route both used this exact conversion.",
                                      array({"source.json", "integration.json"}));
  claims["specification_question"] = claim("not-applicable", "An internal file-to-records conversion with no parameters.");
  return object({{"description", "Read ordered byte records from the live file path carried by decoded_bytes."},
                 {"primary_family", "files_storage"},
                 {"interface", object({{"semantic_input", "Borrowed file-backed decoded bytes"},
                                        {"semantic_output", "Ordered owned byte records"}, {"parameters", object()}})},
                 {"claims", claims},
                 {"facets", object({{"technical_hierarchy", array({"files_storage", "file-backed byte conversion"})},
                   {"application", array({"compressed text processing"})}, {"construction_role", array({"file reader"})},
                   {"abstraction", array({"internal conversion"})}, {"implementation_form", array({"retained C++"})},
                   {"platform", array({"tested Linux x86_64"})}, {"dependencies", array({"C++17 standard library", "Qt6Core headers"})},
                   {"resources", array({"Holds returned records in memory. Scaling unmeasured."})}})}});
}
} // namespace

void qualify_decoded_text(const J &batch, const J &candidate, const Path &out) {
  const Path package = batch["parent"].asString(), stage = out / ".stage", scratch = out / ".test-programs";
  const auto pin = batch["parent_sha256"].asString();
  const auto &profile = batch["profile"], &row = candidate["binding"], &record = candidate["record"];
  const auto bundle = package / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  const auto exact = object({{"id", "decoded_text"}, {"brick", "x09"}, {"call", "bricks::decoded_lines"},
                             {"header", "text_ops.hpp"}, {"from", "decoded_bytes"}, {"to", "strings"}});
  const auto src = sources()[profile["source"].asString()];
  check(src["id"] == "retained-text-measures" && src["approval"] == "local-pilot" &&
            row == exact && std::count(rows.begin(), rows.end(), row) == 1 &&
            file_binding_identity(row, bundle) == record,
        "Unapproved or changed decoded-text conversion");
  const auto locked = runtime(bundle, profile, pin);
  auto source = retained_source(stage, src["id"].asString(), "project-LICENSE");
  source["binding"] = row;
  source["h3"] = profile["h3"];
  source["h3_lock"] = profile["h3_lock"];
  source["preflight"] = profile["preflight"];
  write(stage / "source.json", source);
  save_file_registry(stage, src, v5_root() / "sources.json", "");

  const auto fixture = load(project_file(v5_root(), profile["probes"].asString()));
  check(fixture["schema"] == decoded_text_probes && !fixture["direct"].empty() &&
            !fixture["ordinary"].empty(), "Missing decoded-text probe fixtures");
  fs::copy_file(project_file(v5_root(), profile["client"].asString()), stage / "client.cpp");
  fs::create_directory(scratch);
  const auto exe = scratch / "direct";
  Strings compile{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I", stage / "original/headers",
                  "-I", stage / "original/providers", stage / "client.cpp", "-o", exe};
  append(compile, flags({"Qt6Core", "jsoncpp"}));
  run(compile);
  const auto direct = [&](const Path &root) {
    auto found = array();
    for (const auto &test : fixture["direct"])
      found.append(observe_json_file(exe, root / test["name"].asString(), test, JsonFileProbe::direct_reader));
    return found;
  };
  const auto observed = direct(out / "direct");
  auto result = object({{"binding", record["key"]}, {"origin", "retained"}, {"control", candidate["control"]}});
  if (candidate["control"].asBool()) {
    const auto &control = fixture["control"];
    const auto trial = std::find_if(observed.begin(), observed.end(), [&](const J &entry) {
      return entry["case"] == control["case"];
    });
    check(candidate["rule"] == "strip_cr" && trial != observed.end() &&
              (*trial)["exit"] == 0 && (*trial)["value"] != control["expected"],
          "Seeded CR-stripping oracle unexpectedly passed");
    result["disposition"] = "rejected";
    result["reason"] = "Direct conversion disagrees with the CR-stripping oracle";
    result["observed"] = (*trial)["value"];
    result["expected"] = control["expected"];
    result["binary_sha256"] = digest(exe);
    fs::remove_all(scratch);
    write(out / "result.json", result);
    return;
  }
  check(candidate["rule"] == "decoded_text" && direct(out / "direct-repeat") == observed,
        "Decoded text observations did not reproduce");
  write(stage / "standalone.json", object({{"cases", observed}, {"fresh_processes", 2}}));
  const auto tools = file_qualification_tools();
  auto env = path_client_environment(exe, tools);
  env["h3_modules"] = locked;
  env["fixture_gzip_sha256"] = digest("/usr/bin/gzip");

  const auto spec = spec_for("application/gzip", "application/json", object({{"uncovered", array()},
      {"operations", array({object({{"outcome", "original_bytes"}, {"parameters", object()}}),
                              object({{"outcome", "trim_lines"}, {"parameters", object()}})})}}));
  const auto chain = array({"op_0_gzip_intermediate", "decoded_text", "op_1_trim_lines", "write_texts"});
  const auto cases = gzip_cases(fixture["ordinary"]);
  write(stage / "spec.json", object({{"binding", record["key"]}, {"direct", fixture["direct"]},
                                    {"ordinary", cases}, {"goal", spec}}));
  const auto baseline = emit_json_file_suite(out, verified_base(), "baseline", spec, chain, cases);
  const auto staged = emit_json_file_suite(out, bundle, "staged", spec, chain, cases);
  const auto preflight = pinned(runs, profile["preflight"])["providers"];
  check(preflight.size() == 1 && staged["emission_sha256"] == sha(preflight[0u]["source"].asString()) &&
            baseline == staged, "Decoded text ordinary route differs from its preflight or baseline");
  env["linked_runtime"] = linked_runtime(scratch / "staged");

  const auto cut = out / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), row));
  const auto removed = plan(cut, spec, out / "removed");
  const auto &providers = removed["providers"];
  auto gaps = array();
  for (const auto &provider : providers) {
    check(provider["status"] == "partial", "Exact decoded-text removal still delivers");
    for (const auto &gap : provider["typed_gaps"])
      gaps.append(gap);
  }
  check(removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
            ((providers.empty() && !removed["gaps"]["r"].asString().empty()) ||
             std::any_of(gaps.begin(), gaps.end(), [](const J &gap) {
               return gap["from"] == "decoded_bytes" && gap["to"] == "strings";
             })),
        "Exact removal did not isolate decoded_bytes to strings");
  write(stage / "integration.json", object({{"baseline", baseline}, {"staged", staged},
      {"removed", object({{"gaps", removed["gaps"]}, {"typed_gaps", gaps}})}}));
  check(tools == file_qualification_tools() && runtime(bundle, profile, pin) == locked,
        "Decoded-text qualification environment changed");
  write(stage / "environment.json", env);
  write(stage / "annotation.json", annotation());
  const auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  const auto manifest = seal_file_qualification(out, package, pin, array({record}), 0, contract);
  result["disposition"] = "qualified";
  result["manifest"] = "stage/manifest.json";
  result["manifest_sha256"] = digest(manifest);
  write(out / "result.json", result);
}
} // namespace v5
