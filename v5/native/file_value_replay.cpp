#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include <QByteArray>
#include <algorithm>
#include <limits>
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
  recorded("libjson-c.so.5", environment["linked_json_c_sha256"]);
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

Strings compile_direct(const Path &ordinary, const Path &client, const Path &exe,
                       const J &binding, const std::string &definition) {
  const auto header = binding["header"].asString();
  check(!header.empty() && header.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") == header.npos,
        "File value control requires a direct C++ header");
  const auto include = project_file(ordinary / "bricks", header);
  check(digest(include) == binding["header_sha256"].asString(),
        "Direct client sees a different effective source header");
  fs::create_directories(exe.parent_path());
  Strings compile{"g++-15", "-std=c++17", "-O1", "-fPIC", "-I", ordinary / "bricks",
                  "-DFILE_VALUE_HEADER=\"" + header + "\"", definition, client, "-o", exe};
  const auto dependencies = ordinary_packages(ordinary);
  append(compile, flags(dependencies));
  run(compile);
  return dependencies;
}

J direct_values(const Path &work, const Path &exe, const J &tests) {
  auto direct = array();
  for (const auto &test : tests) {
    const auto name = test["name"].asString();
    const auto first = observe_json_file(exe, work / "direct" / name, test, JsonFileProbe::direct_reader);
    check(first == observe_json_file(exe, work / "direct-repeat" / name, test, JsonFileProbe::direct_reader),
          "Direct probe changed between processes: " + name);
    direct.append(first);
  }
  return direct;
}

bool callable_name(const std::string &call) {
  return !call.empty() && call.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_:<>") == call.npos;
}

Replay replay(const Path &package, const Path &work, const Path &client,
              const J &entry, const J &raw, const J &writer) {
  const auto &binding = entry["binding"], &key = binding["key"];
  const auto id = key["binding_id"].asString(), call = raw["call"].asString();
  check(callable_name(call), "File value control requires the supported direct C++ ABI");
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
  const auto dependencies = compile_direct(ordinary, client, exe, binding, "-DFILE_VALUE_READ=" + call);
  const auto runtime = pinned_libraries(exe, load(archive / "environment.json"));
  const auto direct = direct_values(work, exe, tests);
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

J raw_row(const J &catalog, const J &name) {
  J found;
  for (const auto &row : catalog["providers"]) {
    if (row["id"] == name) {
      check(found.isNull(), "Ambiguous replay binding: " + name.asString());
      found = row;
    }
  }
  check(found.isObject(), "Missing replay binding: " + name.asString());
  return found;
}

J integer_writer_proof(const Path &package, const Path &regular, const std::string &regular_pin,
                       const Path &manifest, const std::string &pin, const J &raw) {
  check(manifest.filename() == "manifest.json", "Expected a signed integer writer stage manifest");
  const auto stage = project_file(runs, manifest.lexically_relative(runs).string()).parent_path();
  const auto catalog = load(regular / "bundle/providers/contracts.json");
  const auto identity = file_binding_identity(raw, package / "bundle");
  check(raw["from"] == "integers" && raw["to"] == "out:application/json" &&
            raw["destination_first"] == true && raw["effect"].isNull() && raw["args"].empty() &&
            raw_row(catalog, raw["id"]) == raw && file_binding_identity(raw, regular / "bundle") == identity,
        "The signed integer writer differs from the approved regular binding");
  auto exact = identity["key"];
  exact["binding_sha256"] = identity["binding_sha256"];
  exact["header_sha256"] = identity["header_sha256"];
  const auto binding = review_binding_stage(regular, regular_pin,
      object({{"manifest", manifest.lexically_relative(runs).string()}, {"sha256", pin}}), exact);
  const auto sealed = load(manifest);
  const auto &files = sealed["files"];
  auto members = tree_hashes(stage);
  members.removeMember("manifest.json");
  check(files == members, "Unexpected files in the signed integer writer evidence");
  const auto registry = package / qualified_registry;
  const auto source = load(stage / "source.json"), contract = load(stage / "contract.json");
  const auto approved = approved_source_entry(load(registry), source["source_id"]);
  const auto job = retained_binding_job(registry, raw["id"].asString());
  check(source["binding"] == raw && source["job"] == job && job["source"] == approved["id"] &&
            job["callable"] == raw["call"] && job["route"] == "direct" &&
            !job["approval_reference"].asString().empty() &&
            approved_source_entry(load(stage / "sources.json"), approved["id"]) == approved &&
            source["archive_sha256"] == approved["sha256"] && source["revision"] == approved["revision"] &&
            contract["source"]["id"] == approved["id"] &&
            contract["source"]["source_registry_sha256"] == files["sources.json"] &&
            files["original/headers/" + raw["header"].asString()] == identity["header_sha256"] &&
            files["notices/project-LICENSE"] == approved["rights"]["notice_sha256"],
        "Signed integer writer source or approval differs from the archived binding");
  for (const auto &name : {"client.cpp", "spec.json", "annotation.json"})
    check(job["fixture_files"][name].isString() && job["fixture_files"][name] == files[name],
          "Signed integer writer fixture differs from its approved job");
  const auto env = load(stage / "environment.json");
  const auto standalone = load(stage / "standalone.json");
  const auto abi = object({{"bits", 64}, {"min", std::numeric_limits<Json::Int64>::min()},
                           {"max", std::numeric_limits<Json::Int64>::max()}});
  const auto &runtime = approved["runtime"]["files"];
  check(source["runtime"] == approved["runtime"] &&
            files["notices/json-c-COPYING"] == runtime["usr/share/licenses/json-c/COPYING"] &&
            dump(env["integer_abi"]) == dump(abi) && standalone["integer_abi"] == env["integer_abi"] &&
            standalone["processes_per_case_and_state"] == 2 && !standalone["cases"].empty() &&
            env["linked_json_c_sha256"] == runtime["usr/lib/libjson-c.so.5.5.0"] &&
            env["target"] == run({"g++-15", "-dumpmachine"}),
        "Signed integer writer runtime, input ABI or standalone evidence differs");
  for (const auto &member : runtime.getMemberNames())
    check(runtime[member] == digest(Path("/") / member), "Changed installed integer writer dependency: " + member);
  return object({{"binding", binding}, {"manifest_sha256", pin}, {"environment_sha256", files["environment.json"]},
                 {"fixture_sha256", files["spec.json"]}, {"integration_sha256", files["integration.json"]},
                 {"standalone_sha256", files["standalone.json"]}, {"integer_abi", abi},
                 {"linked_json_c_sha256", env["linked_json_c_sha256"]}, {"claim_scope", contract["qualification"]["scope"]}});
}

Replay replay_integer_control(const Path &work, const Path &bundle, const Path &reduced, const Path &client,
                              const J &reader, const J &binding, const J &writer, const J &scope,
                              const J &trial, const J &frozen) {
  const auto &id = binding["key"]["binding_id"];
  const auto chain = array({reader["id"], id, writer["id"]});
  const auto spec = spec_for(reader["from"].asString().substr(3), "application/json",
      object({{"outcome", binding["effect"]}, {"parameters", object()}, {"uncovered", array()}}));
  const auto &prior = trial["staged"];
  check(trial["spec"] == spec && trial["bindings"] == chain && prior == trial["baseline"] &&
            frozen.isArray() && !frozen.empty() && reader["header"] == binding["header"] &&
            callable_name(reader["call"].asString()) && callable_name(binding["call"].asString()),
        "Signed integer writer control differs from its frozen input path");
  auto direct_tests = array(), tests = array();
  for (const auto &fixture : frozen) {
    const auto &name = fixture["name"];
    const auto fault = fixture["fault"].asString();
    auto direct = object({{"name", name}, {"input", fixture["input"]}, {"expected", fixture["values"]}});
    verify_signed_json_records(direct["expected"]);
    direct_tests.append(direct);
    if (fixture.isMember("expected_bytes"))
      direct["expected_bytes"] = fixture["expected_bytes"];
    if (!fault.empty()) {
      direct["error"] = fault;
      direct["fault"] = fault;
      direct["both_destinations"] = fault.starts_with("limit-");
    }
    tests.append(direct);
  }
  const auto ordinary = work / "ordinary", exe = work / ".test-programs/direct";
  const auto provider = complete_file_plan(bundle, ordinary, spec, chain);
  compile_direct(ordinary, client, exe, binding,
      "-DFILE_VALUE_READ(path)=" + binding["call"].asString() + "(" + reader["call"].asString() + "(path))");
  const auto direct = direct_values(work, exe, direct_tests);
  for (const auto &observed : direct)
    verify_signed_json_records(observed["value"]);
  const auto writer_header = project_file(ordinary / "bricks", writer["header"].asString());
  check(scope["binding"]["header_sha256"] == digest(writer_header), "Emission uses a different integer writer header");
  const auto program = work / ".test-programs/ordinary";
  const auto emitted = run_planned_json_file_suite(ordinary, program, provider, chain, tests);
  check(prior["program_sha256"] == emitted["program_sha256"] && prior["emission_sha256"] == emitted["emission_sha256"] &&
            prior["input_headers"] == tree_hashes(ordinary / "bricks") && prior["cases"].size() == emitted["cases"].size(),
        "Signed integer writer ordinary program differs from sealed evidence");
  for (Json::ArrayIndex i = 0; i < emitted["cases"].size(); ++i) {
    const auto &previous = prior["cases"][i], &current = emitted["cases"][i];
    check(previous["case"] == current["case"] && previous["exit"] == current["exit"] &&
              current["destination_before"] == (previous["destination_before"] == "regular" ? J("existing") : previous["destination_before"]),
          "Signed integer writer case changed from sealed evidence");
    if (previous.isMember("output_hex")) {
      const auto hex = QByteArray::fromStdString(previous["output_hex"].asString());
      const auto content = QByteArray::fromHex(hex);
      check(content.toHex() == hex && current["destination_after_sha256"] == sha(content.toStdString()),
            "Signed integer writer output bytes changed from sealed evidence");
    }
  }
  const auto removal = observe_removed_json_sink(reduced, work / "removed", spec, writer);
  check(removal["steps"] == trial["removed"]["steps"] && removal["typed_gaps"] == trial["removed"]["typed_gaps"],
        "Integer writer removal changed the reader, measure or typed hole");
  write(work / "fixtures.json", tests);
  return {object({{"binding", binding}, {"direct", direct}, {"direct_executable_sha256", digest(exe)},
      {"direct_processes_per_case", 2}, {"fixtures_sha256", digest(work / "fixtures.json")}, {"ordinary", emitted},
      {"runtime_files", pinned_libraries(program, scope)}, {"exact_removal", removal}}), direct_tests, exe};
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

Path replay_integer_file_values(const Path &package, const std::string &pin, const Path &regular,
                                const Path &writer_manifest, const std::string &writer_pin) {
  verify(package, pin);
  check(load(package / "manifest.json")["interfaces"]["qualified_bindings"] == qualified_binding_interface(),
        "Integer file value replay requires the exact qualified-binding view");
  const auto regular_pin = load(package / retained_import_record)["parent_sha256"].asString();
  verify(regular, regular_pin);
  const auto bundle = package / "bundle";
  const auto catalog = load(bundle / "providers/contracts.json");
  const auto writer = raw_row(catalog, "write_numbers");
  const auto scope = integer_writer_proof(package, regular, regular_pin, writer_manifest, writer_pin, writer);
  const auto archive = writer_manifest.parent_path();
  const auto integration = load(archive / "integration.json"), fixtures = load(archive / "spec.json");
  check(fixtures["binding"] == scope["binding"]["key"], "Numeric writer fixture has a different binding");
  const auto prior_catalog = load(regular / "bundle/providers/contracts.json");
  const auto contracts = load(regular / "contracts.json");
  const auto tools = file_qualification_tools();
  const auto work = fresh_run("v5-file-value-integer-replay"), client = work / "client.cpp", reduced = work / ".control-bundle";
  fs::copy_file(v5_root() / "fixtures/file-value-client.cpp", client);
  write_tree(reduced, remove_binding(read_tree(bundle), writer));
  const auto survivors = load(reduced / "providers/contracts.json")["providers"];
  auto expected = array();
  for (const auto &row : catalog["providers"])
    if (row != writer)
      expected.append(row);
  check(survivors == expected, "Exact integer sink removal changed a sibling raw row");

  std::vector<Replay> finished;
  auto results = array(), substitutions = array();
  for (const auto &name : integration.getMemberNames()) {
    const auto &trial = integration[name], &chain = trial["bindings"];
    if (!trial.isMember("removed"))
      continue;
    check(chain.isArray() && chain.size() == 3 && chain[1u] == name && chain[2u] == writer["id"],
          "Unexpected sealed integer writer control chain");
    const auto reader = raw_row(catalog, chain[0u]), measure = raw_row(catalog, name);
    const auto binding = file_binding_identity(measure, bundle);
    check(reader["from"].asString().starts_with("in:") && reader["to"] == measure["from"] &&
              measure["to"] == writer["from"] && measure["args"].empty() && !measure.isMember("when") &&
              reader["args"].empty() && !reader.isMember("when") &&
              reader == raw_row(prior_catalog, reader["id"]) && measure == raw_row(prior_catalog, name) &&
              file_binding_identity(reader, bundle) == file_binding_identity(reader, regular / "bundle") &&
              binding == file_binding_identity(measure, regular / "bundle"),
          "Integer writer replay requires unchanged controls from its regular parent");
    check(std::count_if(contracts.begin(), contracts.end(), [&](const J &contract) {
      const auto &iface = contract["interface"];
      return contract["provider_id"] == measure["brick"] && contract["capability_id"] == measure["effect"] &&
             iface["structural_input"] == measure["from"] && iface["structural_output"] == measure["to"] &&
             iface["callable"] == measure["call"] && iface["parameters"].empty() &&
             contract["source"]["implementation_sha256"] == binding["header_sha256"] &&
             contract["qualification"]["level"] == "ordinary-emission-tested";
    }) == 1, "Integer writer control lacks an exact approved measurement contract");
    auto result = replay_integer_control(work / name, bundle, reduced, client, reader, binding, writer, scope, trial, fixtures[name]);
    for (const auto &peer : finished) {
      auto control = reject_sibling(work / name / "substitution", result, peer);
      if (control.isObject())
        substitutions.append(control);
    }
    results.append(result.record);
    finished.push_back(std::move(result));
  }
  check(!results.empty() && !substitutions.empty() && tools == file_qualification_tools(),
        "Integer writer replay lacks measured controls or the toolchain changed");
  const auto out = work / "receipt.json";
  write(work / ".receipt.json", object({{"schema", "unllm.file-value-integer-writer-replay/1"},
      {"catalog_sha256", pin}, {"regular_parent_sha256", regular_pin}, {"writer_scope", scope},
      {"toolchain", tools}, {"direct_client_sha256", digest(client)}, {"results", results},
      {"substitution_controls", substitutions}, {"retained_raw_rows", survivors.size()},
      {"input_route", "existing approved measured-output controls with the legacy file reader"},
      {"distinct_capabilities_acquired", 0}, {"catalog_stage_performed", false}}));
  run({"sync", "-f", work / ".receipt.json"});
  for (const auto &item : finished)
    fs::remove_all(item.executable.parent_path());
  fs::remove_all(reduced);
  fs::rename(work / ".receipt.json", out);
  return out;
}
} // namespace v5
