#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include <QByteArray>
#include <algorithm>
#include <chrono>
#include <cstdlib>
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
                       const J &binding, const std::string &definition,
                       const Path &dependencies_file = {}) {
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
  if (!dependencies_file.empty())
    append(compile, {"-MD", "-MF", dependencies_file});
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

Path pinned_file(const Path &base, const J &ref) {
  const auto file = project_file(base, ref["path"].asString());
  check(ref["sha256"] == digest(file), "File value batch input pin differs: " + ref["path"].asString());
  return file;
}

J candidate_fixtures(const Path &packet, const J &member, const J &assets) {
  auto tests = array();
  std::set<std::string> seen;
  for (const auto &probe : member["independent_probes"]) {
    const auto name = probe["case"].asString();
    check(!name.empty() && name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == name.npos &&
              seen.insert(name).second && probe.isMember("expected") != probe.isMember("expected_exception"),
          "Malformed or repeated independent file probe for " + name);
    auto test = object({{"name", name}});
    if (!probe["input"].isNull()) {
      const auto relative = probe["input"].asString();
      check(probe["input_sha256"] == assets[relative]["sha256"], "Fixture reference differs from packet inventory");
      const auto file = pinned_file(packet, object({{"path", relative}, {"sha256", probe["input_sha256"]}}));
      const auto contents = bytes(file);
      test["input_hex"] = QByteArray::fromStdString(contents).toHex().toStdString();
    }
    if (probe.isMember("expected")) {
      check(probe["expected"].isArray(), "Expected a sequence-valued file oracle");
      test["expected"] = probe["expected"];
    } else {
      check(probe["expected_exception"] == "runtime_error", "Unsupported file reader exception oracle");
      test["error"] = probe["expected_exception"];
    }
    tests.append(test);
  }
  check(!tests.empty(), "Missing independent file-value probes");
  return tests;
}

J retain_candidate_source(const Path &out, const J &approved, const J &member) {
  const auto &source = member["source"], &binding = member["binding"];
  const auto &record = approved["members"][source["member"].asString()];
  check(approved["sha256"] == source["archive_sha256"] && approved["revision"] == source["revision"] &&
            approved["rights"] == source["rights"] && record[1u] == binding["header_sha256"] &&
            binding["header_sha256"] == source["header_sha256"] &&
            approved["sha256"] == digest(approved["archive"].asString()), "Candidate source or rights pin differs");
  const auto header = archive_member(approved, record[0u].asString()), license = archive_member(approved, "LICENSE");
  check(binding["header_sha256"] == sha(header) && source["rights"]["notice_sha256"] == sha(license),
        "Candidate archive member or notice differs");
  save(out / "original" / binding["header"].asString(), header);
  save(out / "notices/project-LICENSE", license);
  auto runtime = object();
  const auto pin_runtime = [&](const J &package) {
    const auto path = package["archive"].asString();
    check(package["sha256"] == digest(path) && package["signature_sha256"] == digest(path + ".sig"),
          "Candidate runtime package or recorded signature differs");
    const auto &files = package["files"];
    for (const auto &name : files.getMemberNames()) {
      check(files[name] == digest(Path("/") / name), "Candidate runtime installed pin differs: " + name);
      runtime[name] = files[name];
      if (name.starts_with("usr/share/licenses/"))
        fs::copy_file(Path("/") / name, out / "notices" / Path(name).filename());
    }
  };
  if (approved["runtime"].isObject())
    pin_runtime(approved["runtime"]);
  for (const auto &name : approved["runtimes"].getMemberNames())
    pin_runtime(approved["runtimes"][name]);
  check(!runtime.empty(), "Candidate has no pinned runtime");
  return runtime;
}

std::set<std::string> elf_dynamic_names(const Path &elf, const std::string &tag) {
  const auto marker = "(" + tag + ")";
  std::istringstream dynamic(run({"/usr/bin/readelf", "--dynamic", "--wide", elf},
                                 {.environment = {{"LC_ALL", "C"}}}));
  std::set<std::string> names;
  for (std::string line; std::getline(dynamic, line);) {
    if (line.find(marker) == line.npos)
      continue;
    const auto first = line.find('['), last = line.find(']', first);
    check(first != line.npos && last != line.npos && last > first + 1, "Malformed ELF " + tag + " entry");
    const auto name = line.substr(first + 1, last - first - 1);
    check(name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.+-") == name.npos &&
              names.insert(name).second, "Invalid or duplicate ELF " + tag + " name");
  }
  return names;
}

J verified_elf_dependency(const Path &exe, const Path &library, const J &pin) {
  check(pin.isString() && pin == digest(library), "Pinned ELF library digest differs");
  const auto sonames = elf_dynamic_names(library, "SONAME");
  check(sonames.size() == 1, "Pinned ELF library lacks a unique SONAME");
  const auto &soname = *sonames.begin();
  check(elf_dynamic_names(exe, "NEEDED").contains(soname), "Executable lacks pinned ELF dependency " + soname);
  return pinned_libraries(exe, object({{"direct_libraries", object({{soname, object({{"sha256", pin}})}})}}));
}

Path reader_library(const J &runtime) {
  Path found;
  for (const auto &name : runtime.getMemberNames())
    if (name.starts_with("usr/lib/libarchive.so.") || name.starts_with("usr/lib/libsqlite3.so.")) {
      check(found.empty(), "Ambiguous retained reader ELF runtime");
      found = name;
    }
  check(!found.empty(), "Expected a pinned retained reader ELF runtime");
  return found;
}

std::uintmax_t scratch_bytes(const Path &work) {
  std::uintmax_t bytes = 0;
  for (const auto &entry : fs::recursive_directory_iterator(work))
    if (fs::is_regular_file(entry.symlink_status()))
      bytes += entry.file_size();
  return bytes;
}
} // namespace

J qualify_json_file_reader(const Path &work, const Path &exe, const Path &client,
                           const J &binding, const J &cases, const Path &dependencies) {
  const auto call = binding["call"].asString();
  check(callable_name(call), "Expected an exact direct JSON reader name");
  compile_direct(work, client, exe, binding, "-DFILE_VALUE_READ=" + call, dependencies);
  return direct_values(work, exe, cases);
}

J verify_linked_library(const Path &exe, const Path &library, const J &pin) {
  return verified_elf_dependency(exe, library, pin);
}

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

Path qualify_retained_file_values(const Path &package, const Path &regular, const Path &packet_path,
                                const Path &approval_path, const std::string &approval_pin,
                                const Path &integer_writer, const Path &prior_receipt, const std::string &prior_pin) {
  using Clock = std::chrono::steady_clock;
  const auto started = Clock::now();
  check_corpus(packet_path);
  check_corpus(approval_path);
  const auto approved_bytes = bytes(approval_path), packet_bytes = bytes(packet_path);
  check(sha(approved_bytes) == approval_pin, "Retained reader batch approval digest differs");
  const auto approval = parse(approved_bytes), packet = parse(packet_bytes);
  const auto &scope = approval["scope"], &members = packet["members"];
  check(approval["schema"] == "unllm.h1b-retained-file-value-approval/1" &&
            approval["status"] == "approved_local_detached_qualification" && approval["packet_sha256"] == sha(packet_bytes) &&
            packet["schema"] == "unllm.h1b-retained-file-value-batch-review/1" &&
            packet["status"] == "awaiting_single_batch_scope_decision" && scope == packet["approval_request"] &&
            scope["max_worker_processes"] == 1 && scope["scratch_limit_mib"] == 512 &&
            scope["case_timeout_seconds"] == 8 && scope["batch_wall_budget_seconds"] == 600 &&
            scope["network"] == false && scope["production_activation"] == false &&
            scope["published_corpus_changes"] == false && scope["system_package_changes"] == false &&
            scope["redistribution"] == false && scope["external_downloads"] == false &&
            members.isArray() && !members.empty(), "Unsupported retained reader batch entitlement");
  auto expected_grants = array(), results = array();
  for (const auto &member : members) {
    expected_grants.append(object({{"binding", member["binding"]}, {"source", member["source"]["id"]}}));
    results.append(object({{"binding", member["binding"]}, {"verdict", "unrun"},
                           {"planned_fixtures", member["independent_probes"].size()}}));
  }
  check(approval["members"] == expected_grants, "Approval excludes a requested exact binding");

  J prior, carried = array();
  std::set<std::string> tested_writers;
  unsigned accepted = 0, attempted = 0, prior_attempts = 0;
  Json::Int64 prior_elapsed_ms = 0;
  std::uintmax_t prior_bytes = 0;
  if (!prior_receipt.empty()) {
    check_corpus(prior_receipt);
    check(digest(prior_receipt) == prior_pin, "Retained reader resume receipt pin differs");
    prior = load(prior_receipt);
    const auto &recorded = prior["results"];
    check(prior["schema"] == "unllm.h1b-retained-file-value-qualification/1" &&
              prior["disposition"] == "shared_blocker" && prior["approval_sha256"] == approval_pin &&
              prior["packet_sha256"] == sha(packet_bytes) && prior["catalog_sha256"] == packet["catalog_sha256"] &&
              recorded.isArray() && recorded.size() == members.size(),
          "Retained reader resume belongs to a different approved batch");
    prior_elapsed_ms = prior.get("cumulative_elapsed_ms", prior["elapsed_ms"]).asInt64();
    const auto lineage = prior.get("resume", object());
    const auto &inherited = lineage["carried"];
    prior_attempts = lineage.get("cumulative_candidate_attempts", prior["candidate_attempts"]).asUInt();
    prior_bytes = scratch_bytes(prior_receipt.parent_path()) + lineage["retained_prior_bytes"].asUInt64();
    check(prior_elapsed_ms > 0 && prior_elapsed_ms < 584000 && prior_bytes < 512u * 1024u * 1024u,
          "Retained reader resume exhausted the original budget");
    for (Json::ArrayIndex i = 0; i < recorded.size(); ++i) {
      const auto &entry = recorded[i], &verdict = entry["verdict"], &member = members[i];
      check(entry["binding"] == results[i]["binding"] && entry["planned_fixtures"].isUInt() &&
                entry["planned_fixtures"].asUInt() == member["independent_probes"].size(),
            "Retained reader resume membership differs");
      if (verdict == "blocked" || verdict == "unrun")
        continue;
      check(verdict == "passed_detached" || verdict == "failed_probe", "Unknown retained reader resume verdict");
      const auto id = entry["binding"]["logical_id"].asString();
      const auto inherited_entry = std::find_if(inherited.begin(), inherited.end(), [&](const J &item) {
        return item["logical_id"] == id;
      });
      const bool previously_carried = inherited_entry != inherited.end();
      const auto previous = previously_carried ? pinned_file(runs, (*inherited_entry)["observation"])
          : project_file(prior_receipt.parent_path(), id + "/observation.json");
      const auto fixtures = previously_carried ? pinned_file(runs, (*inherited_entry)["fixtures"])
          : project_file(prior_receipt.parent_path(), id + "/fixtures.json");
      check(load(previous) == entry && entry["fixtures_sha256"] == digest(fixtures),
            "Retained reader carried evidence differs from the pinned receipt");
      results[i] = entry;
      carried.append(object({{"logical_id", id},
          {"observation", object({{"path", previous.lexically_relative(runs).string()}, {"sha256", digest(previous)}})},
          {"fixtures", object({{"path", fixtures.lexically_relative(runs).string()}, {"sha256", entry["fixtures_sha256"]}})}}));
      if (verdict == "passed_detached") {
        ++accepted;
        if (!entry["writer_failure_control"].empty())
          tested_writers.insert(member["writer"].asString());
      }
    }
    check(prior["detached_passes"].asUInt() == accepted && carried.size() < members.size(),
          "Retained reader resume pass count or pending set differs");
  }

  const auto work = fresh_run("v5-retained-file-value-qualification");
  save(work / "packet.json", packet_bytes);
  save(work / "approval.json", approved_bytes);
  const auto scratch = work / ".scratch";
  fs::create_directory(scratch);
  check(::setenv("TMPDIR", scratch.c_str(), 1) == 0, "Cannot set run-owned compiler scratch");
  const auto elapsed_ms = [&] {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count();
  };
  std::uintmax_t sampled_bytes = 0;
  const auto budget = [&] {
    sampled_bytes = std::max(sampled_bytes, scratch_bytes(work));
    check(prior_elapsed_ms + elapsed_ms() < 584000 && prior_bytes + sampled_bytes < 512u * 1024u * 1024u,
          "Retained reader batch reached its budget boundary");
  };
  const auto progress = work / "progress.json";
  const auto checkpoint = [&] {
    write(work / ".progress.json", results);
    fs::rename(work / ".progress.json", progress);
  };
  checkpoint();
  Json::ArrayIndex current = 0;
  std::string phase = "preflight", blocker;
  J tools, string_scope, integer_scope;
  auto runtime_controls = array();
  try {
    const auto pin = packet["catalog_sha256"].asString();
    verify(package, pin);
    const auto regular_pin = load(package / retained_import_record)["parent_sha256"].asString();
    verify(regular, regular_pin);
    const auto &refs = packet["references"];
    const auto registrations = load(pinned_file(runs, refs["source_registry"]));
    const auto archive_review = pinned_file(runs, refs["source_review"]).parent_path();
    const auto admission = load(pinned_file(runs, refs["admission"]));
    const auto bundle = package / "bundle", client = work / "client.cpp";
    const auto catalog = load(bundle / "providers/contracts.json");
    const auto number_writer = raw_row(catalog, "write_numbers");
    const auto writer_registry = load(package / qualified_registry);
    const auto integer_prior = load(pinned_file(runs, refs["integer_writer_control"]));
    const auto string_prior = load(pinned_file(runs, refs["string_writer_control"]));
    const auto integer_pin = integer_prior["writer_scope"]["manifest_sha256"].asString();
    check(integer_prior["catalog_sha256"] == pin && string_prior["catalog_sha256"] == pin &&
              admission["catalog_sha256"] == packet["source_cohort_sha256"], "Writer or cohort control catalog differs");
    integer_scope = integer_writer_proof(package, regular, regular_pin, integer_writer, integer_pin, number_writer);
    string_scope = writer_proof(regular, regular_pin, writer_registry);
    check(integer_scope == integer_prior["writer_scope"] && string_scope == string_prior["writer_scope"],
          "Writer scope differs from existing exact control evidence");
    const auto json_c = integer_scope["linked_json_c_sha256"];
    const auto json_c_library = Path("/usr/lib/libjson-c.so.5.5.0");
    auto unique = std::set<std::string>();
    for (const auto &member : members) {
      const auto &binding = member["binding"], &key = binding["key"];
      const auto raw = raw_row(catalog, key["binding_id"]);
      auto identity = file_binding_identity(raw, bundle);
      identity.removeMember("contract_sha256");
      identity.removeMember("qualification");
      const auto review = load(pinned_file(archive_review, member["sealed_review"]));
      const auto route = file_value_reader_route(key, !raw["args"].empty() || raw.isMember("when"));
      check(unique.insert(binding["logical_id"].asString()).second && identity == binding &&
                raw == member["raw_binding"] && raw == review["raw_binding"] && review["binding"] == binding &&
                callable_name(raw["call"].asString()) && raw["effect"].isString() &&
                (route == "string_sequence" || route == "requires_integer_sequence_delivery") &&
                std::count_if(admission["results"].begin(), admission["results"].end(), [&](const J &row) {
                  return row["binding"] == binding && row["has_direct_value_fixture"] == true &&
                         row["execution_permitted"] == false && row["route"] == route;
                }) == 1, "Approved candidate differs from its exact retained review");
      const auto writer = key["to"] == "integers" ? "write_numbers" : "write_texts";
      check(member["writer"] == writer && member["ordinary_chain"] == array({key["binding_id"], writer}),
            "Approved candidate names a different exact writer route");
    }
    tools = file_qualification_tools();
    if (!prior.isNull())
      check(prior["toolchain"] == tools && prior["writer_scopes"] ==
                object({{"strings", string_scope}, {"integers", integer_scope}}),
            "Cannot continue retained reader batch with a changed toolchain or writer scope");
    fs::copy_file(v5_root() / "fixtures/file-value-client.cpp", client);
    for (; current < members.size(); ++current) {
      budget();
      const auto &member = members[current], &binding = member["binding"], &key = binding["key"];
      const auto name = key["binding_id"].asString();
      const auto directory = work / binding["logical_id"].asString(), ordinary = directory / "ordinary";
      const auto exe = directory / ".test-programs/direct", program = exe.parent_path() / "ordinary";
      auto &result = results[current];
      if (result["verdict"] != "unrun")
        continue;
      result["verdict"] = "started";
      ++attempted;
      const auto &raw = member["raw_binding"], &chain = member["ordinary_chain"];
      phase = "source_and_fixtures";
      const auto source = approved_source_entry(registrations, member["source"]["id"]);
      const auto runtime = retain_candidate_source(directory, source, member);
      const auto tests = candidate_fixtures(packet_path.parent_path(), member, packet["inputs"]);
      write(directory / "fixtures.json", tests);
      result["fixtures_sha256"] = digest(directory / "fixtures.json");
      result["source_archived_header_sha256"] = binding["header_sha256"];
      result["runtime_member_pins"] = runtime;
      const auto spec = spec_for(key["from"].asString().substr(3), "application/json",
          object({{"outcome", binding["effect"]}, {"parameters", object()}, {"uncovered", array()}}));
      phase = "ordinary_plan_and_direct_build";
      const auto provider = complete_file_plan(bundle, ordinary, spec, chain);
      fs::create_directories(exe.parent_path());
      const auto dependencies = compile_direct(ordinary, client, exe, binding, "-DFILE_VALUE_READ=" + raw["call"].asString());
      result["direct_executable_sha256"] = digest(exe);
      result["direct_dependencies"] = string_array(dependencies);
      phase = "direct_runtime_identity";
      const auto library = reader_library(runtime);
      const auto library_pin = runtime[library.string()];
      result["direct_runtime"] = verified_elf_dependency(exe, Path("/") / library, library_pin);
      if (runtime_controls.empty() && !prior.isNull()) {
        const auto reject = [&](const std::string &label, const Path &file, const J &pin, const std::string &expected) {
          try {
            verified_elf_dependency(exe, file, pin);
          } catch (const std::exception &error) {
            check(std::string_view(error.what()).starts_with(expected), "ELF control failed at an unexpected gate");
            runtime_controls.append(object({{"control", label}, {"verdict", "rejected"}, {"detail", error.what()}}));
            return;
          }
          check(false, "ELF identity check accepted a mismatched dependency");
        };
        reject("different-library-digest", Path("/") / library, std::string(64, '0'), "Pinned ELF library digest differs");
        const auto &other_runtime = prior["results"][0u]["runtime_member_pins"];
        const auto other = reader_library(other_runtime);
        reject("different-library-soname", Path("/") / other, other_runtime[other.string()],
            "Executable lacks pinned ELF dependency");
      }
      result["direct"] = array();
      result["ordinary"] = array();
      phase = "direct_behavior";
      bool mismatch = false;
      for (const auto &test : tests) {
        budget();
        const auto case_id = test["name"].asString();
        try {
          const auto first = observe_json_file(exe, directory / "direct" / case_id, test, JsonFileProbe::direct_reader);
          check(first == observe_json_file(exe, directory / "direct-repeat" / case_id, test, JsonFileProbe::direct_reader),
                "Direct reader evidence did not repeat");
          if (first["exit"] == 0) {
            if (key["to"] == "integers")
              verify_signed_json_records(first["value"]);
            else
              verify_scoped_json_records(first["value"], string_scope);
          }
          result["direct"].append(first);
        } catch (const std::exception &error) {
          result["case_failure"] = object({{"phase", phase}, {"case", case_id}, {"detail", error.what()}});
          mismatch = true;
          break;
        }
      }
      if (!mismatch) {
        phase = "ordinary_build";
        build_emission(provider, ordinary, program, "g++-15");
        phase = "ordinary_runtime_identity";
        result["ordinary_runtime"] = verified_elf_dependency(program, Path("/") / library, library_pin);
        const auto writer_runtime = verified_elf_dependency(program, json_c_library, json_c);
        for (const auto &soname : writer_runtime.getMemberNames())
          result["ordinary_runtime"][soname] = writer_runtime[soname];
        result["ordinary_program_sha256"] = digest(program);
        result["emission_sha256"] = digest(ordinary / "component.hpp");
        result["chain"] = chain;
        phase = "ordinary_behavior";
        for (const auto &test : tests) {
          budget();
          const auto case_id = test["name"].asString();
          for (bool existing : {false, true}) {
            try {
              const auto observed = observe_json_file(program, ordinary / case_id /
                  (existing ? "existing" : "absent"), test, JsonFileProbe::emitted, existing);
              result["ordinary"].append(observed);
            } catch (const std::exception &error) {
              result["case_failure"] = object({{"phase", phase}, {"case", case_id},
                                              {"destination_existed", existing}, {"detail", error.what()}});
              mismatch = true;
              break;
            }
          }
          if (mismatch)
            break;
        }
      }
      if (!mismatch) {
        phase = "exact_reader_removal";
        budget();
        result["exact_removal"] = reject_removed(bundle, directory, raw, spec);
        const auto writer = member["writer"].asString();
        if (!tested_writers.contains(writer)) {
          phase = "writer_failure_control";
          const auto positive = std::find_if(tests.begin(), tests.end(), [](const J &test) { return test.isMember("expected"); });
          check(positive != tests.end(), "Missing valid input for writer failure control");
          auto fault = *positive;
          fault["fault"] = "limit-1";
          fault["error"] = "writer-output-limit";
          fault["expected_bytes"] = "[";
          result["writer_failure_control"] = array();
          for (bool existing : {false, true})
            result["writer_failure_control"].append(observe_json_file(program, directory /
                (existing ? "writer-limit-existing" : "writer-limit-absent"), fault, JsonFileProbe::emitted, existing));
          tested_writers.insert(writer);
        }
        ++accepted;
      }
      result["verdict"] = mismatch ? "failed_probe" : "passed_detached";
      write(directory / "observation.json", result);
      run({"sync", "-f", directory / "observation.json"});
      if (!mismatch)
        fs::remove_all(exe.parent_path());
      checkpoint();
    }
    phase = "final_tool_check";
    check(tools == file_qualification_tools(), "Retained reader batch tools changed");
  } catch (const std::exception &error) {
    blocker = error.what();
    if (current < results.size() && results[current]["verdict"] == "started")
      results[current]["verdict"] = "blocked";
    checkpoint();
  }
  sampled_bytes = std::max(sampled_bytes, scratch_bytes(work));
  auto report = object({{"schema", "unllm.h1b-retained-file-value-qualification/1"},
      {"disposition", blocker.empty() ? "completed" : "shared_blocker"}, {"packet_sha256", sha(packet_bytes)},
      {"approval_sha256", approval_pin}, {"catalog_sha256", packet["catalog_sha256"]}, {"results", results},
      {"writer_scopes", object({{"strings", string_scope}, {"integers", integer_scope}})},
      {"toolchain", tools}, {"elapsed_ms", Json::Int64(elapsed_ms())}, {"sampled_work_bytes", Json::UInt64(sampled_bytes)},
      {"runtime_verifier", object({{"readelf_sha256", digest("/usr/bin/readelf")}, {"ldd_sha256", digest("/usr/bin/ldd")}})},
      {"runtime_controls", runtime_controls},
      {"candidate_attempts", attempted}, {"detached_passes", accepted}, {"catalog_staged", 0},
      {"distinct_capabilities_acquired", 0}, {"per_binding_code_edits", 0}, {"hand_authored_oracle_tables", 6}});
  if (!prior.isNull())
    report["resume"] = object({{"prior_receipt_sha256", prior_pin}, {"carried", carried},
         {"prior_elapsed_ms", prior_elapsed_ms}, {"cumulative_candidate_attempts", prior_attempts + attempted},
         {"retained_prior_bytes", Json::UInt64(prior_bytes)}});
  report["cumulative_elapsed_ms"] = Json::Int64(prior_elapsed_ms + report["elapsed_ms"].asInt64());
  if (!blocker.empty())
    report["first_blocker"] = object({{"phase", phase}, {"detail", blocker}});
  const auto out = work / "receipt.json";
  write(work / ".receipt.json", report);
  run({"sync", "-f", work / ".receipt.json"});
  fs::rename(work / ".receipt.json", out);
  return out;
}
} // namespace v5
