#include "common.hpp"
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

enum class ScanRoot { maintained, forbidden_cache, absent };

struct LanguageCase {
  J spec;
  ScanRoot root_kind;
  int wall_ms, output_bytes;
};

LanguageCase language_case(const std::string &data, const std::string &test_id) {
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
  check(spec["owner"] == "brick-miner" && spec["runner"] == "miner.language" &&
            spec["environment"] == "miner_linux_corpus" &&
            (spec["suite"] == "development" || spec["suite"] == "negative_control") &&
            (!spec.isMember("availability") || spec["availability"] == "available"),
        "Selected test is outside the supported miner language adapter");
  (void)positive(spec, "revision", 1000000);
  for (const auto *field : {"milestones", "obligations"}) {
    check(spec[field].isArray(), "Expected registry string array");
    for (const auto &value : spec[field])
      check(value.isString() && !value.asString().empty(), "Invalid registry string array");
  }
  fields_only(spec["oracle"], {"id", "scope"});
  check(spec["oracle"]["id"] == "miner.language.audit_policy" &&
            spec["oracle"]["scope"] == "public_development",
        "Unsupported miner language oracle");
  fields_only(spec["evidence"], {"baseline"});
  const auto &baseline = spec["evidence"]["baseline"];
  fields_only(baseline, {"path", "sha256"});
  check(!Path(text_field(baseline, "path")).is_absolute() &&
            pin(text_field(baseline, "sha256")),
        "Invalid baseline evidence reference");
  const auto &inputs = spec["inputs"];
  ScanRoot kind;
  if (inputs == object({{"root", "miner_worktree"}})) {
    kind = ScanRoot::maintained;
  } else {
    fields_only(inputs, {"root", "fixture"});
    check(inputs["root"] == "fixture", "Unsupported language scan root");
    const auto fixture = text_field(inputs, "fixture");
    check(fixture == "empty_forbidden_cache_directory" || fixture == "absent_root",
          "Unknown language fixture");
    kind = fixture == "absent_root" ? ScanRoot::absent : ScanRoot::forbidden_cache;
  }
  check(spec["expected"] == (kind == ScanRoot::forbidden_cache ? "expected_refusal"
                                                             : "pass_verified"),
        "Expected disposition differs from the language case");
  const auto &budget = spec["budget"];
  fields_only(budget, {"wall_ms", "max_output_bytes"});
  return {spec, kind, positive(budget, "wall_ms", 180000),
          positive(budget, "max_output_bytes", 2 * 1024 * 1024)};
}

void observe_language(const LanguageCase &test, const Result &process,
                      J &observations, std::string &status, std::string &failure) {
  if (process.output_exhausted) {
    status = "budget_exhausted";
    failure = "read_or_output_budget";
    return;
  }
  if (process.timed_out) {
    status = "timeout";
    failure = "wall_budget";
    return;
  }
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
    if (test.root_kind == ScanRoot::maintained && files > 0) {
      status = "pass_verified";
      failure.clear();
    } else {
      status = "verification_failure";
      failure = "unexpected_clean_scan";
    }
  } else if (process.status == 1 && violations > 0) {
    observations["disposition"] = "policy_violation";
    if (test.root_kind == ScanRoot::forbidden_cache && files == 0 &&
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

J run_language(const LanguageCase &test, const Path &tool, const Path &work) {
  const auto start = Clock::now();
  J row = object({{"test", test.spec}}), resolved = object(), artifacts = object();
  J exit, observations;
  std::string status = "infrastructure_error", failure = "runner_unavailable";
  try {
    const auto &baseline = test.spec["evidence"]["baseline"];
    failure = "pinned_input_unavailable";
    const auto evidence = project_file(runs, baseline["path"].asString());
    const auto baseline_pin = sha(bounded_file(evidence, config_limit));
    resolved["baseline_sha256"] = baseline_pin;
    check(baseline_pin == baseline["sha256"].asString(), "Baseline evidence pin mismatch");

    Path scan_root = root;
    std::string scan = "/scan";
    if (test.root_kind == ScanRoot::maintained) {
      resolved["language_policy_sha256"] = sha(bytes(root / "AGENTS.md"));
    } else {
      scan_root = work / "fixture";
      fs::create_directory(scan_root);
      if (test.root_kind == ScanRoot::forbidden_cache)
        fs::create_directory(scan_root / "__pycache__");
      else
        scan += "/nonexistent";
      resolved["fixture_spec_sha256"] = sha(dump(test.spec["inputs"]));
    }
    failure = "runner_unavailable";
    resolved["runner_binary_sha256"] = sha(bytes(tool));
    auto argv = sandbox(tool);
    argv.front() = bwrap.string();
    argv.insert(argv.end() - 1, {"--ro-bind", scan_root.string(), "/scan"});
    argv.push_back(scan);
    row["argv"] = string_array(argv);
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now() - start).count();
    if (elapsed >= test.wall_ms) {
      status = "timeout";
      failure = "wall_budget";
    } else {
      const auto process = execute(argv, {.wall_ms = test.wall_ms - static_cast<int>(elapsed),
                                          .max_output_bytes = static_cast<std::size_t>(test.output_bytes)});
      if (process.status >= 0)
        exit = process.status;
      save(work / "stdout", process.out);
      save(work / "stderr", process.err);
      artifacts["stdout"] = sha(process.out);
      artifacts["stderr"] = sha(process.err);
      observe_language(test, process, observations, status, failure);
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
  const auto test = language_case(data, id);
  const auto self = fs::canonical("/proc/self/exe");
  const auto tool = self.parent_path() / "language-check";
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

  const auto result = run_language(test, tool, work / id);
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
