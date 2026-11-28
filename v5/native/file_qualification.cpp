#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QStandardPaths>
#include <QString>
#include <charconv>
#include <sstream>
#include <sys/stat.h>
namespace v5 {
Strings duckdb_sandbox(const Path &exe, const Path &directory, const Path &bundle) {
  auto args = sandbox(exe, directory);
  args.pop_back();
  append(args, {"--ro-bind", bundle / "runtime/duckdb/lib", "/runtime",
                "--setenv", "LD_LIBRARY_PATH", "/runtime"});
  return args;
}
J retained_binding_job(const Path &registry, const std::string &target,
                       const std::string &registry_pin) {
  const auto raw = bytes(registry);
  check(registry_pin.empty() || sha(raw) == registry_pin, "Source registry changed");
  J job;
  for (const auto &row : parse(raw).get("jobs", array()))
    if (row["target"] == target) {
      check(job.isNull(), "duplicate retained job: " + target);
      job = row;
    }
  return job;
}
std::string archive_member(const J &s, const std::string &file) {
  return run({"bsdtar", "-xOf", s["archive"].asString(), file});
}
std::string verified_runtime_package(const Path &work, const J &s) {
  Path arc = s["archive"].asString(), sig = arc.string() + ".sig",
       ring = work / "runtime-keyring.gpg";
  const auto keyring = s.get("keyring", "cachyos").asString();
  check(keyring == "archlinux" || keyring == "cachyos", "Unexpected package keyring");
  check(digest(arc) == s["sha256"].asString() &&
            digest(sig) == s["signature_sha256"].asString(),
        "changed installed runtime archive or signature");
  run({"gpg", "--batch", "--dearmor", "--output", ring,
       "/usr/share/pacman/keyrings/" + keyring + ".gpg"});
  auto status = run({"gpgv", "--keyring", ring, "--status-fd", "1", sig, arc});
  check(status.find("[GNUPG:] VALIDSIG " + s["signer"].asString() + " ") !=
            std::string::npos,
        "unexpected installed runtime signer");
  for (const auto &f : s["files"].getMemberNames())
    check(sha(archive_member(s, f)) == s["files"][f].asString() &&
              digest(Path("/") / f) == s["files"][f].asString(),
          "installed runtime differs from signed package: " + f);
  return archive_member(s, ".PKGINFO");
}
J complete_file_plan(const Path &bundle, const Path &out, const J &spec,
                     const J &expected) {
  auto emitted = plan(bundle, spec, out);
  check(emitted["providers"].size() == 1 &&
            emitted["interpretation_errors"].empty() &&
            emitted["clarifications"].empty(),
        "file interpretation did not bind");
  auto p = emitted["providers"][0];
  J ids = array();
  for (const auto &step : p["plan"]["steps"])
    ids.append(step["provider"]);
  check(p["status"] == "complete" && p["uncovered"].empty() &&
            p["typed_gaps"].empty() && ids == expected,
        "unexpected emitted bindings " + dump(ids));
  return p;
}
void apply_probe_file_limit(Strings &argv, const std::string &fault) {
  if (!fault.starts_with("limit-"))
    return;
  unsigned limit = 0;
  const auto end = fault.data() + fault.size();
  const auto parsed = std::from_chars(fault.data() + 6, end, limit);
  check(parsed.ec == std::errc{} && parsed.ptr == end && limit > 0, "invalid output-file limit");
  const auto size = std::to_string(limit);
  argv.insert(argv.end() - 1, {"/usr/bin/env", "--ignore-signal=XFSZ",
                               "/usr/bin/prlimit", "--fsize=" + size + ":" + size, "--"});
}
J observe_removed_json_sink(const Path &bundle, const Path &out, const J &spec, const J &binding) {
  const auto emitted = plan(bundle, spec, out);
  const auto &p = emitted["providers"][0u];
  const auto &holes = p["typed_gaps"];
  check(emitted["providers"].size() == 1 &&
            emitted["interpretation_errors"].empty() && emitted["clarifications"].empty() &&
            p["status"] == "partial" && p["uncovered"].empty() && holes.size() == 1 &&
            holes[0u]["from"] == binding["from"] && holes[0u]["to"] == binding["to"],
        "JSON sink removal differs from the expected typed hole: " + dump(emitted));
  return object({{"bundle_sha256", digest(bundle / "SHA256SUMS")},
                 {"steps", p["plan"]["steps"]}, {"typed_gaps", holes}});
}
void verify_signed_json_records(const J &records) {
  check(records.isArray(), "Expected a signed 64-bit JSON sequence");
  for (const auto &value : records)
    check((value.type() == Json::intValue || value.type() == Json::uintValue) && value.isInt64(),
          "JSON sequence value is outside signed 64-bit integers");
}
J observe_json_file(const Path &exe, const Path &dir, const J &test,
                    JsonFileProbe probe, bool existing, const std::string &input) {
  const bool writes = probe != JsonFileProbe::direct_reader;
  const auto fault = test["fault"].asString();
  const std::string target = fault == "missing-parent" ? "missing/out" : "out";
  const bool watch_temp = test.get("temporary_directory", false).asBool();
  fs::create_directories(dir);
  check(!(test.isMember("input") && test.isMember("input_hex")), "Conflicting probe inputs");
  if (test.isMember("input"))
    save(dir / "in", test["input"].asString());
  if (test.isMember("input_hex")) {
    const auto hex = QByteArray::fromStdString(test["input_hex"].asString());
    const auto input_bytes = QByteArray::fromHex(hex);
    check(input_bytes.toHex() == hex, "Invalid probe input hex");
    save(dir / "in", input_bytes.toStdString());
  }
  if (watch_temp)
    fs::create_directory(dir / "tmp");
  if (fault == "directory")
    save(dir / "out/member", "untouched");
  else if (existing)
    save(dir / target, "sentinel");
  auto tree = tree_hashes(dir);
  auto argv = sandbox(exe, dir);
  if (watch_temp)
    argv.insert(argv.end() - 1, {"--setenv", "TMPDIR", "/case/tmp"});
  apply_probe_file_limit(argv, fault);
  argv.push_back("in");
  if (writes)
    argv.push_back(target);
  const auto result = execute(argv, {.input = input, .seconds = 8, .probe_limits = true});
  const auto name = test["name"].asString();
  const auto failed = test.isMember("error");
  check(result.status == (failed ? 1 : 0), "Unexpected JSON probe exit for " + name);
  if (test.isMember("expected_bytes")) {
    check(writes && test["expected_bytes"].isString() && (!failed || fault.starts_with("limit-")),
          "Unexpected byte oracle scope for " + name);
    const auto output = bytes(dir / target);
    check(output == test["expected_bytes"].asString(), "JSON probe bytes changed: " + name);
    tree[target] = sha(output);
  }
  J value, failure;
  if (!failed) {
    const auto raw = writes ? bytes(dir / target) : result.out;
    value = parse(raw);
    check(value == test["expected"], "JSON probe value changed: " + name);
    if (writes)
      tree[target] = sha(raw);
  } else if (probe != JsonFileProbe::emitted) {
    failure = parse(result.out);
    check(failure["type"] == test["error"] &&
              (!test.isMember("message") || failure["message"] == test["message"]),
          "Wrong JSON probe exception for " + name);
  }
  check(tree_hashes(dir) == tree, "Unexpected file effect: " + name);
  if (watch_temp)
    check(fs::is_empty(dir / "tmp"), "Temporary files survived " + name);
  check((fault != "missing-parent" || !fs::exists(dir / "missing")) &&
            (fault != "directory" || fs::is_directory(dir / target)),
        "Unexpected destination directory effect: " + name);
  const auto before = fault == "directory" ? "directory" : existing ? "existing" : "absent";
  auto observation = object({{"case", name}, {"input_sha256", tree["in"]},
                 {"exit", result.status}, {"value", value},
                 {"direct_exception", failure},
                 {"destination_before", writes ? J(before) : J()},
                 {"destination_after_sha256", tree[target]}});
  if (watch_temp)
    observation["temporary_directory_clean"] = true;
  return observation;
}

J run_planned_json_file_suite(const Path &dir, const Path &exe, const J &provider,
                              const J &chain, const J &tests) {
  build_emission(provider, dir, exe, "g++-15");
  auto cases = array();
  for (const auto &test : tests)
    for (const bool existing : {false, true})
      if (!existing || test.get("both_destinations", true).asBool())
        cases.append(observe_json_file(exe, dir / test["name"].asString() /
                                             (existing ? "existing" : "absent"),
                                      test, JsonFileProbe::emitted, existing));
  return object({{"chain", chain}, {"program_sha256", digest(exe)},
                 {"emission_sha256", digest(dir / "component.hpp")}, {"cases", cases}});
}

J emit_json_file_suite(const Path &work, const Path &catalog, const std::string &name,
                       const J &spec, const J &chain, const J &tests) {
  const auto dir = work / name, exe = work / ".test-programs" / name;
  const auto provider = complete_file_plan(catalog, dir, spec, chain);
  return run_planned_json_file_suite(dir, exe, provider, chain, tests);
}

void make_directory_case(const Path &dir, const J &fixture) {
  fs::create_directories(dir);
  for (const auto &p : fixture["dirs"])
    fs::create_directories(dir / p.asString());
  for (const auto &p : fixture["files"])
    save(dir / p.asString(), "fixture");
  for (const auto &p : fixture["hardlinks"].getMemberNames())
    fs::create_hard_link(dir / fixture["hardlinks"][p].asString(), dir / p);
  for (const auto &p : fixture["symlinks"].getMemberNames())
    fs::create_symlink(fixture["symlinks"][p].asString(), dir / p);
  for (const auto &p : fixture["fifos"])
    check(::mkfifo((dir / p.asString()).c_str(), 0600) == 0,
          "create fixture FIFO");
}

J observe_directory_cases(const Path &exe, const Path &work, const J &cases) {
  J tested = array();
  for (const auto &c : cases) {
    bool failure = c.isMember("error");
    for (bool existing : {false, true}) {
      auto dir =
          work / (existing ? "existing" : "absent") / c["name"].asString();
      make_directory_case(dir, c);
      if (existing)
        save(dir / "out", "sentinel");
      auto cmd = sandbox(exe, dir);
      append(cmd, {"input", "out"});
      auto p = execute(cmd, {.seconds = 8, .probe_limits = true});
      check(p.status == (failure ? 1 : 0),
            "unexpected ordinary exit " + c["name"].asString());
      bool present = fs::exists(dir / "out");
      check(present == (!failure || existing), "unexpected destination state");
      J out;
      if (present) {
        auto raw = bytes(dir / "out");
        out = failure ? J(raw) : parse(raw);
        check(out == (failure ? J("sentinel") : c["expected"]),
              "unexpected destination contents " + c["name"].asString());
      }
      tested.append(object({{"case", c["name"]},
                            {"destination_existed", existing},
                            {"exit", p.status},
                            {"destination_exists", present},
                            {"output", out}}));
    }
  }
  return tested;
}

void verify_scoped_json_records(const J &records, const J &writer) {
  const auto limit = writer["record_scope"]["all_of"][1u]["value"].asInt();
  check(records.isArray() && limit > 0, "Expected a scoped JSON string sequence");
  for (const auto &record : records) {
    const auto bytes = QByteArray::fromStdString(record.asString());
    check(record.isString() && bytes.size() <= limit && QString::fromUtf8(bytes).toUtf8() == bytes,
          "Observed record escaped the verified writer input scope");
  }
}

void save_file_registry(const Path &stage, const J &source,
                        const Path &registry, const std::string &pin) {
  auto data = bytes(registry);
  check(pin.empty() || sha(data) == pin, "source registry pin mismatch");
  auto rows = parse(data)["sources"];
  unsigned matches = 0;
  for (const auto &row : rows)
    if (row["id"] == source["id"]) {
      check(row == source, "recorded source differs from current approval");
      ++matches;
    }
  check(matches == 1, "source registry does not uniquely identify the source");
  save(stage / "sources.json", data);
}
J file_qualification_tools() {
  J pins = object();
  for (const auto *name : {"g++-15", "bwrap", "prlimit", "env", "pkg-config"}) {
    auto path = QStandardPaths::findExecutable(name).toStdString();
    pins["tool_sha256"][name] = digest(path);
  }
  for (const auto *name : {"brick-provider-plan", "brick-index-formats",
                           "unllm_logic_worker", "libunllm_native_logic.so"})
    pins["ordinary_tools"][name] = digest(main_repo / "build/native" / name);
  auto dir = main_repo / "experiments/boilerplate/integrated";
  for (const auto *name :
       {"provider-stage.sh", "effective-contracts.sh", "stage-headers.sh"})
    pins["ordinary_tools"][name] = digest(dir / name);
  pins["qt_version"] = run({"pkg-config", "--modversion", "Qt6Core"});
  pins["qt_flags"] = string_array(flags({"Qt6Core"}));
  return pins;
}
J path_client_environment(const Path &exe, J env) {
  env["compiler_version"] = run({"g++-15", "-dumpfullversion"});
  env["jsoncpp_version"] = run({"pkg-config", "--modversion", "jsoncpp"});
  std::istringstream linked(run({"ldd", exe}));
  for (std::string line; std::getline(linked, line);) {
    std::istringstream fields(line);
    std::string soname, arrow, path;
    if (fields >> soname >> arrow >> path && arrow == "=>" &&
        (soname == "libstdc++.so.6" || soname.starts_with("libjsoncpp.so.")))
      env["direct_libraries"][soname] = object(
          {{"path", fs::canonical(path).string()}, {"sha256", digest(path)}});
  }
  check(env["direct_libraries"].size() == 2 &&
            env["direct_libraries"].isMember("libstdc++.so.6"),
        "missing direct client libraries");
  return env;
}
J file_contract(const Path &stage, const Path &package, const J &record,
                const J &src, const Path &registry) {
  auto c = load(stage / "annotation.json"), claims = c["claims"];
  c["schema"] = "unllm.brick-contract/1";
  c["vocabulary"] = "unllm.brick-vocabulary/1";
  const auto &key = record["key"];
  c["capability_id"] =
      record["effect"].isNull() ? key["binding_id"] : record["effect"];
  c["provider_id"] = c["legacy_brick"] = key["component_id"];
  c["interface"]["callable"] = record["call"];
  c["interface"]["structural_input"] = key["from"];
  c["interface"]["structural_output"] = key["to"];
  const auto bundle = package / "bundle";
  c["source"] = object({{"id", src["id"]},
                        {"revision", src["revision"]},
                        {"archive_sha256", src["sha256"]},
                        {"implementation_sha256", record["header_sha256"]},
                        {"header", binding_header(bundle, record["header"].asString())
                                       .lexically_relative(bundle).generic_string()},
                        {"source_registry_sha256", digest(registry)}});
  c["facets"]["license"] =
      array({src["rights"]["upstream_files"], src["rights"]["redistribute"]});
  c["facets"]["qualification"] = array({"ordinary-emission-tested"});
  c["qualification"] = object(
      {{"level", "ordinary-emission-tested"},
       {"independent", "standalone.json"},
       {"integration", "integration.json"},
       {"scope", "Local byte and file-effect fixtures on Linux/ext4. Detached "
                 "candidate for review against the pinned parent."}});
  c["fingerprint"] =
      object({{"suite_sha256", digest(stage / "spec.json")},
              {"observations_sha256", digest(stage / "standalone.json")},
              {"scope", "Native direct calls against the frozen byte and "
                        "file-effect cases on the recorded environment."}});
  c["property_signature"] = array();
  for (const auto &name : claims.getMemberNames()) {
    if (claims[name]["status"] == "observed")
      c["property_signature"].append(name);
    for (const auto &e : claims[name]["evidence"])
      project_file(stage, e.asString());
  }
  validate(c, load(package / "contract.schema.json"));
  return c;
}
Path seal_file_qualification(const Path &work, const Path &package,
                             const std::string &pin, J bindings,
                             Json::ArrayIndex selected, const J &contract) {
  auto stage = work / ".stage";
  auto &record = bindings[selected];
  write(stage / "contract.json", contract);
  record["contract_sha256"] = digest(stage / "contract.json");
  record["qualification"] = contract["qualification"]["level"];
  write(stage / "payload.json",
        object({{"schema", "unllm.staged-binding-qualifications/1"},
                {"catalog_sha256", pin},
                {"bindings", bindings},
                {"contract_file", "contract.json"},
                {"qualified_logical_id", record["logical_id"]}}));
  project_binding_records(stage);
  return finish_file_stage(work, package, pin, record["logical_id"].asString(),
                           "unllm.binding-qualification-stage/1");
}
Path finish_file_stage(const Path &work, const Path &package,
                       const std::string &pin, const std::string &id,
                       const std::string &schema) {
  auto stage = work / ".stage", scratch = work / ".test-programs";
  auto programs = tree_hashes(scratch);
  write(stage / "tested-programs.json",
        object({{"programs_sha256", programs},
                {"standalone_sha256", digest(stage / "standalone.json")},
                {"integration_sha256", digest(stage / "integration.json")},
                {"environment_sha256", digest(stage / "environment.json")},
                {"spec_sha256", digest(stage / "spec.json")},
                {"verdict", "passed"}}));
  run({"sync", "-f", stage / "tested-programs.json"});
  fs::remove_all(scratch);
  // Keep the exact generated programs' build inputs and removal receipts
  // outside the portable stage.
  fs::remove_all(work / "control-bundle");
  check(digest(package / "manifest.json") == pin &&
            digest(verified_base() / "SHA256SUMS") == base_hash,
        "parent changed before sealing");
  write(stage / "manifest.json", object({{"schema", schema},
                                         {"catalog_sha256", pin},
                                         {"active_manifest_sha256", base_hash},
                                         {"binding_id", id},
                                         {"files", tree_hashes(stage)}}));
  run({"sync", "-f", stage / "manifest.json"});
  fs::rename(stage, work / "stage");
  return work / "stage/manifest.json";
}
} // namespace v5
