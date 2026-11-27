#include "common.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <regex>
#include <sstream>
#include <sys/stat.h>
#include <sys/utsname.h>

namespace {
using namespace miner;
using Clock = std::chrono::steady_clock;
const Path bwrap = "/usr/bin/bwrap";
constexpr int config_limit = 1024 * 1024;
const std::map<std::string, std::string> detached_families{
    {"first_matching_field", "windows"},
    {"conditional_field", "branches"},
    {"graph_witnesses", "witnesses"},
    {"match_intervals", "pairs"},
    {"interval_endpoints", "events"},
    {"reachable_nodes", "nodes"},
    {"field_text_length", "lengths"}};

bool pin(const std::string &value) {
  return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == value.npos;
}

void fields_only(const J &value, const std::set<std::string> &allowed) {
  check(value.isObject(), "Expected a registry object");
  for (const auto &name : value.getMemberNames())
    check(allowed.contains(name), "Unknown registry field: " + name);
}

std::string text_field(const J &value, const char *name) {
  check(value[name].isString() && !value[name].asString().empty(),
        "Expected nonempty text field: " + std::string(name));
  return value[name].asString();
}

int positive(const J &value, const char *name, int limit) {
  check(value[name].isInt() && value[name].asInt() > 0 && value[name].asInt() <= limit,
        "Invalid bounded integer: " + std::string(name));
  return value[name].asInt();
}

std::string bounded_file(const Path &path, std::uintmax_t limit) {
  check(fs::is_regular_file(path) && fs::file_size(path) <= limit,
        "Expected a readable bounded file: " + path.string());
  auto content = bytes(path);
  check(content.size() <= limit, "File exceeds its read limit: " + path.string());
  return content;
}

enum class Runner { maintained, forbidden_cache, absent, cross_file, detached_row, uri_reader };

struct TestCase {
  J spec;
  Runner runner;
  int wall_ms, output_bytes;
};

void validate_reference(const J &reference) {
  fields_only(reference, {"path", "sha256"});
  check(!Path(text_field(reference, "path")).is_absolute() &&
            pin(text_field(reference, "sha256")),
        "Invalid corpus evidence reference");
}

TestCase selected_test(const std::string &data, const std::string &test_id) {
  Json::CharReaderBuilder parser;
  Json::CharReaderBuilder::strictMode(&parser.settings_);
  std::istringstream stream(data);
  J document;
  std::string error;
  const bool parsed = Json::parseFromStream(parser, stream, &document, &error);
  check(parsed, "Invalid registry JSON: " + error);
  fields_only(document, {"schema", "tests"});
  check(document["schema"] == "unllm.test-registry/1", "Unknown test registry schema");
  const auto &tests = document["tests"];
  check(tests.isArray() && !tests.empty(), "Expected a registered test");
  std::set<std::string> ids;
  J spec;
  for (const auto &test : tests) {
    fields_only(test, {"id", "revision", "owner", "runner", "suite", "milestones",
                       "obligations", "inputs", "oracle", "budget", "expected",
                       "environment", "evidence", "availability"});
    const auto id = text_field(test, "id");
    check(id.starts_with("miner.") && id.size() <= 80 &&
              id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.-") == id.npos &&
              id.find("..") == id.npos && ids.insert(id).second,
          "Invalid or duplicate miner test ID");
    if (id == test_id)
      spec = test;
  }
  check(spec.isObject(), "Unknown selected test: " + test_id);
  check(spec["owner"] == "brick-miner" &&
            spec["environment"] == "miner_linux_corpus" &&
            (spec["suite"] == "development" || spec["suite"] == "negative_control") &&
            (!spec.isMember("availability") || spec["availability"] == "available"),
        "Selected test is outside the supported miner development scope");
  (void)positive(spec, "revision", 1000000);
  for (const auto *field : {"milestones", "obligations"}) {
    check(spec[field].isArray(), "Expected registry string array");
    for (const auto &value : spec[field])
      check(value.isString() && !value.asString().empty(), "Invalid registry string array");
  }
  fields_only(spec["oracle"], {"id", "scope"});
  check(spec["oracle"]["scope"] == "public_development", "Unsupported miner oracle scope");
  fields_only(spec["evidence"], {"baseline"});
  validate_reference(spec["evidence"]["baseline"]);
  const auto &inputs = spec["inputs"];
  Runner runner;
  if (spec["runner"] == "miner.cross_file") {
    check(spec["oracle"]["id"] == "miner.cross_file.fixture_observations",
          "Unsupported cross-file oracle");
    fields_only(inputs, {"fixture", "fixture_tree_sha256"});
    check(inputs["fixture"] == "tests/project/fixture" &&
              pin(text_field(inputs, "fixture_tree_sha256")),
          "Invalid pinned cross-file fixture");
    runner = Runner::cross_file;
  } else if (spec["runner"] == "miner.detached_row" || spec["runner"] == "miner.uri_reader") {
    const bool uri = spec["runner"] == "miner.uri_reader";
    check(spec["oracle"]["id"] == (uri ? "miner.uri_reader.frozen_observations"
                                       : "miner.detached_row.frozen_observations"),
          "Unsupported qualification oracle");
    fields_only(inputs, {"qualification", "parent", "source_registry", "fixtures"});
    const auto key = text_field(inputs, "qualification");
    check(uri ? key == "gir_g_uri_list_extract_uris" : detached_families.contains(key),
          "Unsupported registered qualification worker");
    validate_reference(inputs["parent"]);
    validate_reference(inputs["source_registry"]);
    const auto &fixtures = inputs["fixtures"];
    fields_only(fixtures, {"spec.json", "client.cpp", "annotation.json"});
    for (const auto *file : {"spec.json", "client.cpp", "annotation.json"})
      check(pin(text_field(fixtures, file)), "Invalid detached fixture pin");
    runner = uri ? Runner::uri_reader : Runner::detached_row;
  } else {
    check(spec["runner"] == "miner.language", "Unsupported miner runner");
    check(spec["oracle"]["id"] == "miner.language.audit_policy",
          "Unsupported miner language oracle");
    if (inputs == object({{"root", "miner_worktree"}})) {
      runner = Runner::maintained;
    } else {
      fields_only(inputs, {"root", "fixture"});
      check(inputs["root"] == "fixture", "Unsupported language scan root");
      const auto fixture = text_field(inputs, "fixture");
      check(fixture == "empty_forbidden_cache_directory" || fixture == "absent_root",
            "Unknown language fixture");
      runner = fixture == "absent_root" ? Runner::absent : Runner::forbidden_cache;
    }
  }
  check(spec["expected"] == (runner == Runner::forbidden_cache ? "expected_refusal"
                                                               : "pass_verified"),
        "Expected disposition differs from the registered case");
  const auto &budget = spec["budget"];
  fields_only(budget, {"wall_ms", "max_output_bytes"});
  const bool lengthy = runner == Runner::cross_file || runner == Runner::detached_row ||
                       runner == Runner::uri_reader;
  return {spec, runner, positive(budget, "wall_ms", lengthy ? 600000 : 180000),
          positive(budget, "max_output_bytes", 2 * 1024 * 1024)};
}

void observe_language(const TestCase &test, const Result &process,
                      J &observations, std::string &status, std::string &failure) {
  if (process.status == 2) {
    failure = "language_scan_unavailable";
    return;
  }
  static const std::regex summary("Inspected ([0-9]+) files, ([0-9]+) language violations\n");
  std::smatch match;
  if (!std::regex_match(process.out, match, summary)) {
    failure = "invalid_runner_receipt";
    return;
  }
  const auto files = std::stoull(match[1].str());
  const auto violations = std::stoull(match[2].str());
  observations = object({{"files", Json::UInt64(files)},
                         {"violations", Json::UInt64(violations)}});
  if (process.status == 0 && violations == 0 && process.err.empty()) {
    if (test.runner == Runner::maintained && files > 0) {
      status = "pass_verified";
      failure.clear();
    } else {
      status = "verification_failure";
      failure = "unexpected_clean_scan";
    }
  } else if (process.status == 1 && violations > 0) {
    observations["disposition"] = "policy_violation";
    if (test.runner == Runner::forbidden_cache && files == 0 &&
        violations == 1 && process.err == "\"__pycache__\" violates the project language rule\n") {
      status = "expected_refusal";
      failure.clear();
    } else {
      status = "policy_violation";
      failure = "language_policy";
    }
  } else {
    failure = "invalid_runner_receipt";
  }
}

std::string fixture_hash(const Path &fixture) {
  std::map<std::string, std::string> files;
  for (const auto &entry : fs::recursive_directory_iterator(fixture)) {
    const auto path = entry.path();
    check(!entry.is_symlink() && (entry.is_regular_file() || entry.is_directory()),
          "Unexpected cross-file fixture member");
    if (entry.is_regular_file())
      files.emplace(path.lexically_relative(root).generic_string(), sha(bytes(path)));
  }
  std::string manifest;
  for (const auto &[name, digest] : files)
    manifest += digest + "  " + name + '\n';
  return sha(manifest);
}

Strings cross_file_command(const TestCase &test, const Path &tool,
                           const Path &work, J &resolved, std::string &failure) {
  const auto fixture = root / "tests/project/fixture";
  const auto actual = fixture_hash(fixture);
  resolved["fixture_tree_sha256"] = actual;
  check(actual == test.spec["inputs"]["fixture_tree_sha256"].asString(),
        "Cross-file fixture tree digest mismatch");

  failure = "runner_unavailable";
  fs::create_directory(work / "scratch");
  auto command = sandbox(tool, work / "scratch");
  command.insert(command.end() - 1, {"--setenv", "PATH", "/usr/bin",
                                     "--setenv", "HOME", "/tmp",
                                     "--setenv", "TMPDIR", "/case",
                                     "--symlink", "usr/bin", "/bin", "--proc", "/proc"});
  const auto probe = root / "src/project_probe.hpp";
  const auto miner_tool = root / ".build/project-miner", scan = root / ".build/brick-scan";
  resolved["project_probe_sha256"] = sha(bytes(probe));
  resolved["project_miner_sha256"] = sha(bytes(miner_tool));
  resolved["brick_scan_sha256"] = sha(bytes(scan));
  for (const auto *name : {"clang++", "cmake", "ninja"})
    resolved[std::string(name) + "_sha256"] = sha(bytes(Path("/usr/bin") / name));
  for (const auto &path : {fixture, root / "src/host/common.cpp", probe, miner_tool, scan})
    command.insert(command.end() - 1, {"--ro-bind", path.string(), path.string()});
  command.push_back("--observations");
  return command;
}

void observe_cross_file(const Result &process, const Path &work, J &observations,
                        std::string &status, std::string &failure) {
  if (process.status != 0) {
    failure = "runner_failure_unlocalized";
    return;
  }
  failure = "invalid_runner_receipt";
  const auto result = parse(process.out);
  check(result["callables"] == 7 && result["inputs_per_callable"] == 9 &&
            result["fixture_variants"] == 3 &&
            result["relocation_and_reordering_matched"] == true &&
            result["renamed_ids_distinct"] == true &&
            pin(text_field(result, "original_inventory_sha256")) &&
            pin(text_field(result, "renamed_inventory_sha256")) &&
            result["original_inventory_sha256"] != result["renamed_inventory_sha256"] &&
            fs::is_empty(work / "scratch"),
        "Incomplete cross-file observations or remaining scratch files");
  observations = result;
  status = "pass_verified";
  failure.clear();
}

Path pinned_corpus_input(const J &reference, J &resolved, const std::string &key) {
  const auto file = project_file(runs, reference["path"].asString());
  const auto actual = sha(bounded_file(file, config_limit));
  resolved[key] = actual;
  check(actual == reference["sha256"].asString(), "Corpus input pin mismatch: " + key);
  return file;
}

Strings qualification_command(const TestCase &test, const Path &tool, const Path &work,
                              J &resolved) {
  const auto &inputs = test.spec["inputs"];
  const auto key = inputs["qualification"].asString();
  const auto parent = pinned_corpus_input(inputs["parent"], resolved, "parent_catalog_sha256");
  check(parent.filename() == "manifest.json", "Invalid detached-row parent manifest");
  const auto registry = pinned_corpus_input(inputs["source_registry"], resolved, "source_registry_sha256");
  const bool uri = test.runner == Runner::uri_reader;
  const auto fixture = root / "v5/fixtures" / (uri ? "uri-reader" : replace(key, "_", "-"));
  const std::map<std::string, Path> named{
      {"spec.json", fixture.string() + ".json"},
      {"client.cpp", fixture.string() + "-client.cpp"},
      {"annotation.json", fixture.string() + "-annotation.json"}};
  for (const auto &[name, path] : named) {
    const auto actual = sha(bounded_file(path, config_limit));
    resolved["fixtures"][name] = actual;
    check(actual == inputs["fixtures"][name].asString(), "Detached fixture pin mismatch: " + name);
  }
  resolved["active_catalog_sha256"] = sha(bytes(volume / "unllm/boilerplate/active/SHA256SUMS"));
  fs::create_directory(work / "scratch");
  if (uri)
    return {tool, "--qualify-uri-reader", parent.parent_path(),
            inputs["parent"]["sha256"].asString(), "--source-registry", registry,
            inputs["source_registry"]["sha256"].asString(), "--work-dir", work / "qualification"};
  return {tool, "--qualify-detached-row", key, parent.parent_path(),
          inputs["parent"]["sha256"].asString(), "--source-registry", registry,
          inputs["source_registry"]["sha256"].asString(), work / "qualification"};
}

J verify_uri_observations(const Path &stage, const J &manifest, const J &spec,
                          const J &direct, const J &integrated) {
  const auto payload = load(stage / "payload.json");
  const auto &bindings = payload["bindings"];
  check(bindings.isArray() && bindings.size() == 1, "Missing exact URI-reader binding");
  const auto &binding = bindings[0];
  const auto source = load(stage / "source.json");
  const auto &raw = source["binding"];
  const auto &key = spec["binding"];
  check(binding["key"] == key && binding["logical_id"] == manifest["binding_id"] &&
            payload["qualified_logical_id"] == manifest["binding_id"] &&
            payload["catalog_sha256"] == manifest["catalog_sha256"] &&
            raw["id"] == key["binding_id"] && raw["from"] == key["from"] &&
            raw["to"] == key["to"] && raw["call"] == binding["call"] &&
            raw["brick"] == key["component_id"] && raw["effect"].isNull() &&
            binding["effect"].isNull() && binding["binding_sha256"] == direct["raw_binding_sha256"] &&
            source["generated"]["per-line"]["header_sha256"] == binding["header_sha256"],
        "Sealed URI-reader identity differs from the verified binding");
  const auto count = spec["cases"].size();
  const auto &wrong = direct["whole_file_mismatches"];
  const auto &runs = integrated["staged"]["cases"];
  const auto &holes = integrated["removed"]["typed_gaps"];
  const auto passed = [](const J &item) { return item["passed"] == true; };
  check(count > 0 && direct["cases"].size() == count && direct["archived_client"] == "passed" &&
            std::all_of(direct["cases"].begin(), direct["cases"].end(), passed) &&
            std::any_of(wrong.begin(), wrong.end(), [](const J &item) {
              return item["case"] == "comment-after-blank" && item["exit"] == 0;
            }) &&
            integrated["baseline"] == integrated["staged"] && runs.size() == count &&
            std::all_of(runs.begin(), runs.end(), passed) &&
            integrated["staged"]["bindings"] ==
                array({key["binding_id"], "reverse_order", "write_texts"}) &&
            holes.size() == 1 && holes[0]["from"] == key["from"],
        "Incomplete URI-reader checks or ablation");
  return object({{"binding_id", key["binding_id"]},
                 {"verified_stage_files", manifest["files"].size()},
                 {"direct_cases", count},
                 {"whole_file_mismatches", wrong.size()},
                 {"ordinary_executions_per_arm", runs.size()},
                 {"removals", 1}, {"application_delivered", false}});
}

void observe_qualification(const TestCase &test, const Result &process, const Path &work,
                           const J &resolved, J &artifacts, J &observations,
                           std::string &status, std::string &failure) {
  if (process.status != 0) {
    failure = "runner_failure_unlocalized";
    return;
  }
  failure = "invalid_runner_receipt";
  const auto path = project_file(work, "qualification/stage/manifest.json");
  const auto stage = path.parent_path();
  const auto raw = bounded_file(path, config_limit);
  const auto manifest_sha = sha(raw);
  check(process.out == path.string() + "\n" + manifest_sha + "\n",
        "Worker did not report the freshly sealed stage");
  const auto manifest = parse(raw);
  auto files = manifest["files"];
  const bool uri = test.runner == Runner::uri_reader;
  check(manifest["schema"] == (uri ? "unllm.binding-qualification-stage/1"
                                   : "unllm.scoped-row-evidence/1") && files.isObject() &&
            !files.empty() && manifest["catalog_sha256"] == resolved["parent_catalog_sha256"] &&
            manifest["active_manifest_sha256"] == resolved["active_catalog_sha256"] &&
            files["sources.json"] == resolved["source_registry_sha256"],
        "Detached manifest differs from the admitted context");
  for (const auto &name : files.getMemberNames())
    check(sha(bytes(project_file(stage, name))) == files[name].asString(),
          "Detached stage file pin mismatch: " + name);
  for (const auto &name : resolved["fixtures"].getMemberNames())
    check(files[name] == resolved["fixtures"][name], "Sealed fixture differs: " + name);
  for (const auto *name : {"spec.json", "standalone.json",
                          "integration.json", "tested-programs.json", "environment.json"})
    check(files.isMember(name), "Missing detached stage record: " + std::string(name));

  const auto spec = load(stage / "spec.json");
  const auto tested = load(stage / "tested-programs.json");
  const auto direct = load(stage / "standalone.json");
  const auto integrated = load(stage / "integration.json");
  check(tested["verdict"] == "passed" && !tested["programs_sha256"].empty() &&
            !fs::exists(work / "qualification/.test-programs") && fs::is_empty(work / "scratch"),
        "Detached receipt lacks the qualified binding or retired programs");
  for (const std::string name : {"standalone", "integration", "environment", "spec"})
    check(tested[name + "_sha256"] == files[name + ".json"],
          "Detached worker verdict does not pin " + name);
  if (uri) {
    for (const auto *name : {"payload.json", "source.json", "bindings.sqlite"})
      check(files.isMember(name), "Missing URI-reader binding record: " + std::string(name));
    observations = verify_uri_observations(stage, manifest, spec, direct, integrated);
    check(observations["binding_id"] == test.spec["inputs"]["qualification"],
          "URI qualification names a different binding");
    artifacts["qualification/stage/manifest.json"] = manifest_sha;
    status = "pass_verified";
    failure.clear();
    return;
  }
  const auto key = test.spec["inputs"]["qualification"];
  check(files.isMember("domain.json") && files.isMember("selection.json"),
        "Missing detached ranking or domain record");
  const auto domain = load(stage / "domain.json");
  check(domain["logical_id"] == manifest["binding_id"] &&
            domain["binding_key"] == spec["binding"] &&
            domain["binding_key"]["binding_id"] == key &&
            load(stage / "selection.json")["selected"]["binding_id"] == key,
        "Detached receipt lacks the qualified binding");
  const auto &trials = integrated["trials"];
  const auto &removals = integrated["removed"]["gaps"];
  const bool explicit_tsv = key == "field_text_length";
  const auto &tsv_removals = integrated["removed_tsv"]["gaps"];
  const auto &family = detached_families.at(key.asString());
  const auto &observed = direct["observations"];
  check(direct["fresh_processes"] == 2 && !spec["direct"].empty() &&
            observed[family].size() == spec["direct"].size() &&
            observed["errors"].size() == spec["errors"].size() &&
            observed["controls"].size() == spec["controls"].size() &&
            trials.isArray() && !trials.empty() && trials.size() == spec["ordinary"].size() &&
            removals.size() == trials.size() &&
            (!explicit_tsv || tsv_removals.size() == trials.size()),
        "Incomplete detached test coverage");
  unsigned executions = 0;
  for (Json::ArrayIndex i = 0; i < trials.size(); ++i) {
    const auto &trial = trials[i];
    const auto count = trial["staged"]["observations"].size();
    check(trial["name"] == spec["ordinary"][i]["name"] &&
              trial["baseline"] == trial["staged"] && count == 2 * spec["ordinary"][i]["cases"].size() &&
              removals[i]["r"].asString().find(key.asString()) != std::string::npos,
          "Detached trial or exact-removal control differs");
    if (explicit_tsv) {
      const auto &tsv_chain = trial["tsv_chain"];
      check(trial["tsv"]["observations"] == trial["staged"]["observations"] &&
                tsv_chain.isArray() && !tsv_chain.empty() &&
                tsv_chain[tsv_chain.size() - 1] == "write_tsv_lines" &&
                tsv_removals[i]["r"].asString().find(key.asString()) != std::string::npos,
            "Detached title-length TSV trial or removal differs");
    }
    executions += count;
  }
  artifacts["qualification/stage/manifest.json"] = manifest_sha;
  observations = object({{"binding_id", key},
                         {"verified_stage_files", files.size()},
                         {"direct_cases", observed[family].size()},
                         {"direct_errors", observed["errors"].size()},
                         {"direct_controls", observed["controls"].size()},
                         {"ordinary_executions_per_arm", executions},
                         {"removals", removals.size()},
                         {"application_delivered", false}});
  if (explicit_tsv) {
    observations["ordinary_tsv_executions"] = executions;
    observations["tsv_removals"] = tsv_removals.size();
  }
  status = "pass_verified";
  failure.clear();
}

J run_test(const TestCase &test, const Path &bin, const Path &work) {
  const auto start = Clock::now();
  J row = object({{"test", test.spec}}), resolved = object(), artifacts = object();
  J exit, observations;
  std::string status = "infrastructure_error", failure = "runner_unavailable";
  try {
    const auto &baseline = test.spec["evidence"]["baseline"];
    failure = "pinned_input_unavailable";
    (void)pinned_corpus_input(baseline, resolved, "baseline_sha256");

    Strings argv;
    Path tool;
    const bool worker = test.runner == Runner::detached_row || test.runner == Runner::uri_reader;
    if (worker) {
      tool = bin / "v5-inventory";
      argv = qualification_command(test, tool, work, resolved);
    } else if (test.runner == Runner::cross_file) {
      tool = bin / "project-regression";
      argv = cross_file_command(test, tool, work, resolved, failure);
    } else {
      tool = bin / "language-check";
      Path scan_root = root;
      std::string scan = "/scan";
      if (test.runner == Runner::maintained) {
        resolved["language_policy_sha256"] = sha(bytes(root / "AGENTS.md"));
      } else {
        scan_root = work / "fixture";
        fs::create_directory(scan_root);
        if (test.runner == Runner::forbidden_cache)
          fs::create_directory(scan_root / "__pycache__");
        else
          scan += "/nonexistent";
        resolved["fixture_spec_sha256"] = sha(dump(test.spec["inputs"]));
      }
      argv = sandbox(tool);
      argv.insert(argv.end() - 1, {"--ro-bind", scan_root.string(), "/scan"});
      argv.push_back(scan);
    }
    failure = "runner_unavailable";
    resolved["runner_binary_sha256"] = sha(bytes(tool));
    if (!worker)
      argv.front() = bwrap.string();
    row["argv"] = string_array(argv);
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now() - start).count();
    if (elapsed >= test.wall_ms) {
      status = "timeout";
      failure = "wall_budget";
    } else {
      RunOptions options{.wall_ms = test.wall_ms - static_cast<int>(elapsed),
                         .max_output_bytes = static_cast<std::size_t>(test.output_bytes),
                         .own_process_group = worker};
      if (worker)
        options.environment = {{"PATH", "/usr/bin"}, {"LC_ALL", "C"}, {"TMPDIR", work / "scratch"}};
      const auto process = execute(argv, options);
      if (process.status >= 0)
        exit = process.status;
      save(work / "stdout", process.out);
      save(work / "stderr", process.err);
      artifacts["stdout"] = sha(process.out);
      artifacts["stderr"] = sha(process.err);
      if (process.output_exhausted) {
        status = "budget_exhausted";
        failure = "read_or_output_budget";
      } else if (process.timed_out) {
        status = "timeout";
        failure = "wall_budget";
      } else if (test.runner == Runner::cross_file) {
        observe_cross_file(process, work, observations, status, failure);
      } else if (worker) {
        observe_qualification(test, process, work, resolved, artifacts, observations, status, failure);
      } else {
        observe_language(test, process, observations, status, failure);
      }
    }
  } catch (const std::exception &error) {
    row["diagnostic"] = error.what();
  }
  row["resolved_inputs"] = resolved;
  row["artifacts"] = artifacts;
  row["exit_code"] = exit;
  row["status"] = status;
  row["failure_class"] = failure.empty() ? J{} : J(failure);
  if (!observations.isNull())
    row["observations"] = observations;
  row["elapsed_ms"] = Json::Int64(std::chrono::duration_cast<std::chrono::milliseconds>(
      Clock::now() - start).count());
  return row;
}
} // namespace

int main(int argc, char **argv) try {
  check(argc == 7 && std::string_view(argv[1]) == "run" &&
            std::string_view(argv[5]) == "--test",
        "Usage: v5-harness run REGISTRY REGISTRY_SHA256 NEW_DIR --test ID");
  const auto data = bounded_file(argv[2], config_limit);
  const auto registry_sha = sha(data);
  check(registry_sha == argv[3], "Test registry digest mismatch");
  const std::string id = argv[6];
  const auto test = selected_test(data, id);
  const auto self = fs::canonical("/proc/self/exe");
  const auto requested = fs::absolute(argv[4]).lexically_normal();
  const auto work = fs::canonical(requested.parent_path()) / requested.filename();
  check_corpus(work);
  check(::mkdir(work.c_str(), S_IRWXU) == 0, "Use a fresh corpus run directory");
  fs::create_directory(work / id);
  save(work / "registry.json", data);
  utsname host{};
  check(uname(&host) == 0, "Cannot identify current runtime");
  auto environment = object({{"kernel", host.release}, {"machine", host.machine}});
  if (fs::is_regular_file(bwrap))
    environment["bwrap_sha256"] = sha(bytes(bwrap));

  const auto result = run_test(test, self.parent_path(), work / id);
  const auto status = result["status"].asString();
  const bool passed = status == "pass_verified" || status == "expected_refusal";
  const int code = status == "infrastructure_error" ? 2 : passed ? 0 : 1;
  const auto receipt = object({{"schema", "unllm.test-receipt/1"},
                               {"registry_sha256", registry_sha},
                               {"harness_sha256", sha(bytes(self))},
                               {"environment", environment},
                               {"results", array({result})},
                               {"passed", passed ? 1 : 0},
                               {"failed", passed ? 0 : 1},
                               {"exit_code", code}});
  write(work / "receipt.pending", receipt);
  fs::rename(work / "receipt.pending", work / "receipt.json");
  std::cout << dump(receipt);
  return code;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 2;
}
