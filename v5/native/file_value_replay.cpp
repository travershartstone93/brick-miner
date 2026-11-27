#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
J writer_proof(const Path &regular, const std::string &pin, const J &registry) {
  J writer;
  for (const auto &job : registry["jobs"]) {
    const auto &scope = job["writer"];
    if (scope.isObject() && scope["record_scope"].isObject()) {
      check(writer.isNull() || writer == scope, "Ambiguous reviewed string writer scope");
      writer = scope;
    }
  }
  check(writer.isObject(), "Missing reviewed string writer scope");
  return review_scoped_json_writer(regular, pin, writer);
}

J pinned_libraries(const Path &exe, const J &environment) {
  auto actual = object(), pinned = object();
  std::istringstream linked(run({"ldd", exe}));
  for (std::string line; std::getline(linked, line);) {
    std::istringstream fields(line);
    std::string soname, arrow, path;
    if (fields >> soname >> arrow >> path && arrow == "=>" && path.starts_with('/'))
      actual[soname] = digest(path);
  }
  const auto recorded = [&](const std::string &soname, const J &pin) {
    if (pin.isString()) {
      check(actual[soname] == pin, "Direct reader linked a different " + soname);
      pinned[soname] = pin;
    }
  };
  recorded("libarchive.so.13", environment["linked_libarchive_sha256"]);
  recorded("libQt6Core.so.6", environment["qt_core_sha256"]);
  const auto &direct = environment["direct_libraries"];
  for (const auto &soname : direct.getMemberNames())
    recorded(soname, direct[soname]["sha256"]);
  return pinned;
}

Strings ordinary_packages(const Path &ordinary) {
  std::set<std::string> packages;
  const auto helpers = load(ordinary / "components/helpers.json");
  for (const auto &helper : helpers)
    for (const auto &package : helper["packages"])
      packages.insert(package.asString());
  packages.insert("jsoncpp");
  return {packages.begin(), packages.end()};
}

J normalized_prior(J prior) {
  if (prior.isMember("names")) {
    prior["value"] = prior["names"];
    prior.removeMember("names");
  }
  if (!prior.isMember("direct_exception"))
    prior["direct_exception"] = J();
  return prior;
}

J input_pin(const J &test) {
  if (test.isMember("input"))
    return sha(test["input"].asString());
  if (test.isMember("input_hex")) {
    const auto hex = QByteArray::fromStdString(test["input_hex"].asString());
    const auto bytes = QByteArray::fromHex(hex);
    check(bytes.toHex() == hex, "Noncanonical file value fixture bytes");
    return sha(bytes.toStdString());
  }
  return {};
}

J validate_cases(const J &tests, const J &prior) {
  check(tests.isArray() && !tests.empty() && prior["cases"].size() == 2 * tests.size(),
        "Replay requires the frozen fixture matrix in both destination states");
  auto expected = array();
  std::set<std::string> unique;
  for (Json::ArrayIndex i = 0; i < tests.size(); ++i) {
    const auto &test = tests[i];
    const auto name = test["name"].asString();
    check(!name.empty() && Path(name).filename() == name && name != "." && name != ".." && unique.insert(name).second,
          "Missing or repeated file value fixture name");
    check(test.isMember("expected") != test.isMember("error"), "Fixture needs an output or an exact error");
    if (test.isMember("expected")) {
      const auto &values = test["expected"];
      check(values.isArray() && std::all_of(values.begin(), values.end(), [](const J &value) {
        return value.isString();
      }), "File value fixture needs string sequence output");
    }
    for (Json::ArrayIndex j = 0; j < 2; ++j) {
      const auto original = normalized_prior(prior["cases"][2 * i + j]);
      check(original["case"] == name && original["input_sha256"] == input_pin(test) &&
                original["destination_before"] == (j == 0 ? "absent" : "existing") &&
                original["exit"] == (test.isMember("error") ? 1 : 0) &&
                original["value"] == test["expected"],
            "Fixture differs from its sealed ordinary result: " + name);
      expected.append(original);
    }
  }
  return expected;
}

J reject_removed(const Path &bundle, const Path &work, const J &raw, const J &spec) {
  const auto cut = work / "control-bundle";
  const auto original = load(bundle / "providers/contracts.json")["providers"];
  write_tree(cut, remove_binding(read_tree(bundle), raw));
  auto expected = array();
  for (const auto &entry : original)
    if (entry != raw)
      expected.append(entry);
  check(load(cut / "providers/contracts.json")["providers"] == expected,
        "Exact ablation modified a sibling raw row");
  const auto result = plan(cut, spec, work / "removed");
  check(result["providers"].isArray() && result["providers"].empty() &&
            result["clarifications"].empty() && result["interpretation_errors"].empty() &&
            result["gaps"]["r"].asString().find(raw["effect"].asString()) != std::string::npos,
        "Exact removal did not block delivery at the expected outcome");
  const auto evidence = object({{"bundle_sha256", digest(cut / "SHA256SUMS")}, {"gaps", result["gaps"]},
                              {"retained_raw_rows", expected.size()}});
  fs::remove_all(cut);
  return evidence;
}

struct Replay {
  J record, tests;
  Path executable;
};

Replay replay(const Path &package, const Path &work, const Path &client,
              const J &entry, const J &raw, const J &writer) {
  const auto &binding = entry["binding"], &key = binding["key"];
  const auto id = key["binding_id"].asString(), header = raw["header"].asString(), call = raw["call"].asString();
  check(!header.empty() && header.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") == header.npos &&
            !call.empty() && call.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_:<>") == call.npos,
        "File value control requires the supported direct C++ ABI");
  const auto archive = project_file(package, entry["manifest"].asString()).parent_path();
  const auto spec_record = load(archive / "spec.json");
  check(spec_record["binding"] == key, "Fixture names a different exact binding");
  const auto &frozen = spec_record["cases"];
  const auto tests = !frozen.empty() && frozen[0u]["format"].isString()
      ? archive_file_value_cases(archive, work / ".archive-inputs") : frozen;
  const auto integration = load(archive / "integration.json"), prior = integration["staged"];
  const auto chain = array({id, "write_texts"});
  check(prior.get("chain", integration["chain"]) == chain, "Archived fixture used a different ordinary chain");
  const auto expected = validate_cases(tests, prior);
  const auto spec = spec_for(key["from"].asString().substr(3), "application/json",
      object({{"outcome", binding["effect"]}, {"parameters", object()}, {"uncovered", array()}}));
  const auto bundle = package / "bundle";
  fs::create_directories(work / ".test-programs");
  if (fs::exists(work / ".archive-inputs"))
    fs::remove_all(work / ".archive-inputs");
  write(work / "fixtures.json", tests);
  const auto ordinary = work / "ordinary", exe = work / ".test-programs/direct";
  const auto provider = complete_file_plan(bundle, ordinary, spec, chain);
  const auto include = project_file(ordinary / "bricks", header);
  check(digest(include) == binding["header_sha256"].asString(), "Direct client sees a different effective source header");
  Strings compile{"g++-15", "-std=c++17", "-O1", "-fPIC", "-I", ordinary / "bricks",
                  "-DFILE_VALUE_HEADER=\"" + header + "\"", "-DFILE_VALUE_READ=" + call,
                  client, "-o", exe};
  const auto dependencies = ordinary_packages(ordinary);
  append(compile, flags(dependencies));
  run(compile);
  const auto runtime = pinned_libraries(exe, load(archive / "environment.json"));
  auto direct = array();
  for (const auto &test : tests) {
    const auto name = test["name"].asString();
    const auto first = observe_json_file(exe, work / "direct" / name, test, JsonFileProbe::direct_reader);
    check(first == observe_json_file(exe, work / "direct-repeat" / name, test, JsonFileProbe::direct_reader),
          "Direct probe changed between processes: " + name);
    direct.append(first);
  }
  unsigned writer_scope_checks = 0;
  for (const auto &trial : direct)
    if (trial["exit"] == 0) {
      verify_scoped_json_records(trial["value"], writer);
      ++writer_scope_checks;
    }
  const auto observed = run_planned_json_file_suite(ordinary, work / ".test-programs/ordinary",
                                                    provider, chain, tests);
  check(observed["cases"] == expected && observed["program_sha256"] == prior["program_sha256"] &&
            observed["emission_sha256"] == prior["emission_sha256"],
        "Ordinary replay differs from the sealed program or file results: " + id);
  auto out = object({{"binding", binding}, {"original_manifest_sha256", entry["manifest_sha256"]},
      {"fixtures_sha256", digest(work / "fixtures.json")}, {"ordinary", observed}, {"direct", direct},
      {"direct_executable_sha256", digest(exe)}, {"direct_processes_per_case", 2},
      {"writer_scope_checks", writer_scope_checks},
      {"dependency_packages", string_array(dependencies)}, {"runtime_files", runtime},
      {"exact_removal", reject_removed(bundle, work, raw, spec)}});
  return {out, tests, exe};
}

J reject_sibling(const Path &work, const Replay &wanted, const Replay &peer) {
  const auto &wanted_binding = wanted.record["binding"], &peer_binding = peer.record["binding"];
  if (wanted_binding["key"]["from"] != peer_binding["key"]["from"] ||
      wanted_binding["key"]["to"] != peer_binding["key"]["to"] || wanted_binding["call"] == peer_binding["call"])
    return {};
  for (const auto &test : wanted.tests) {
    if (!test.isMember("expected"))
      continue;
    const auto alternative = std::find_if(peer.tests.begin(), peer.tests.end(), [&](const J &other) {
      return other["name"] == test["name"] && other.isMember("expected") && input_pin(test) == input_pin(other) &&
             test["expected"] != other["expected"];
    });
    if (alternative == peer.tests.end())
      continue;
    try {
      observe_json_file(peer.executable, work, test, JsonFileProbe::direct_reader);
    } catch (const std::runtime_error &error) {
      check(std::string_view(error.what()) == "JSON probe value changed: " + test["name"].asString(),
            "Sibling rejection did not come from the value oracle");
      return object({{"target", wanted_binding["key"]}, {"substitution", peer_binding["key"]},
                     {"case", test["name"]}, {"input_sha256", input_pin(test)}, {"verdict", "rejected"}});
    }
    check(false, "An incompatible sibling passed the sealed reader oracle");
  }
  return {};
}
} // namespace

std::string file_value_reader_route(const J &ports, bool needs_parameters) {
  if (!ports["from"].asString().starts_with("in:"))
    return "requires_file_input_companion";
  if (needs_parameters)
    return "requires_parameter_or_guard_support";
  if (ports["to"] == "strings")
    return "string_sequence";
  if (ports["to"] == "integers")
    return "requires_integer_sequence_delivery";
  return "outside_file_value_output_scope";
}

Path replay_file_values(const Path &package, const std::string &pin, const Path &regular) {
  verify(package, pin);
  const auto manifest = load(package / "manifest.json");
  check(manifest["interfaces"]["qualified_bindings"] == qualified_binding_interface(),
        "File value replay requires the exact qualified-binding view");
  const auto regular_pin = load(package / retained_import_record)["parent_sha256"].asString();
  verify(regular, regular_pin);
  const auto registry = load(package / qualified_registry);
  const auto writer = writer_proof(regular, regular_pin, registry);
  const auto catalog = load(package / "bundle/providers/contracts.json");
  std::map<std::string, J> raw_rows;
  for (const auto &row : catalog["providers"])
    check(raw_rows.emplace(compact_hash(row), row).second, "Duplicate raw binding");
  const auto discovery = load(package / qualified_records);
  const auto tools = file_qualification_tools();
  const auto work = fresh_run("v5-file-value-replay"), client = work / "client.cpp";
  fs::copy_file(v5_root() / "fixtures/file-value-client.cpp", client);
  std::vector<Replay> finished;
  auto results = array(), controls = array();
  for (const auto &entry : discovery["records"]) {
    const auto &binding = entry["binding"], &key = binding["key"];
    const auto &raw = raw_rows.at(binding["binding_sha256"].asString());
    if (file_value_reader_route(key, !raw["args"].empty() || raw.isMember("when")) != "string_sequence")
      continue;
    const auto directory = work / binding["logical_id"].asString();
    auto current = replay(package, directory, client, entry, raw, writer);
    for (const auto &peer : finished) {
      const auto proof = reject_sibling(directory / "sibling-control" /
          peer.record["binding"]["logical_id"].asString(), current, peer);
      if (proof.isObject())
        controls.append(proof);
    }
    results.append(current.record);
    finished.push_back(std::move(current));
  }
  check(!results.empty() && tools == file_qualification_tools(), "File value replay lacked matches or tools changed");
  const auto out = work / "receipt.json";
  write(work / ".receipt.json", object({{"schema", "unllm.file-value-replay/1"}, {"catalog_sha256", pin},
      {"regular_parent_sha256", regular_pin}, {"writer_scope", writer}, {"toolchain", tools},
      {"direct_client_sha256", digest(client)}, {"source", "existing exact qualified reader controls"},
      {"results", results}, {"substitution_controls", controls},
      {"distinct_capabilities_acquired", 0}, {"catalog_stage_performed", false}}));
  run({"sync", "-f", work / ".receipt.json"});
  for (const auto &item : finished)
    fs::remove_all(item.executable.parent_path());
  fs::rename(work / ".receipt.json", out);
  return out;
}
} // namespace v5
