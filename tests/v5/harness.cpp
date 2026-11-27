#include "common.hpp"
#include <chrono>
#include <iostream>
#include <thread>

namespace {
using namespace miner;
const std::string clean_id = "miner.language.maintained_tree";
const std::string refusal_id = "miner.language.forbidden_cache";

J expect_case(const Result &process, const Path &out, const std::string &id,
              int exit, const J &native_exit, const std::string &status,
              const J &failure, bool invoked = true) {
  check(process.status == exit, "Incorrect harness exit: " + process.err + process.out);
  const auto receipt = load(out / "receipt.json");
  const auto &result = receipt["results"][0];
  check(parse(process.out) == receipt && receipt["schema"] == "unllm.test-receipt/1" &&
            receipt["registry_sha256"] == J(sha(bytes(out / "registry.json"))) &&
            receipt["exit_code"] == exit && receipt["passed"] == (exit == 0 ? 1 : 0) &&
            receipt["failed"] == (exit == 0 ? 0 : 1) &&
            receipt["results"].size() == 1 && !fs::exists(out / "receipt.pending"),
        "Invalid or incomplete sealed harness receipt");
  check(result["test"]["id"] == J(id) && result["exit_code"] == native_exit &&
            result["status"] == J(status) && result["failure_class"] == failure,
        "Incorrect language outcome: " + dump(result));
  if (!invoked) {
    check(!result.isMember("argv") && result["artifacts"].empty(),
          "A stale input reached the child process");
    return result;
  }
  for (const auto *file : {"stdout", "stderr"})
    check(result["artifacts"][file] == J(sha(bytes(out / id / file))),
          "Incorrect child artifact pin");
  return result;
}
} // namespace

int main(int argc, char **argv) try {
  if (argc == 2 && std::string_view(argv[1]) == "--deadline-control") {
    std::this_thread::sleep_for(std::chrono::seconds(3));
    return 0;
  }
  check(argc == 3, "Usage: v5-harness-check HARNESS REGISTRY");
  const Path harness = fs::canonical(argv[1]), registry = fs::canonical(argv[2]);
  const auto raw = bytes(registry), registry_sha = sha(raw);
  const auto specs = load(registry)["tests"];
  J refusal, clean;
  for (const auto &spec : specs) {
    if (spec["id"] == J(refusal_id)) refusal = spec;
    if (spec["id"] == J(clean_id)) clean = spec;
  }
  check(refusal.isObject() && clean.isObject(), "Missing registered language controls");
  const auto work = fresh_run("v5-miner-harness");
  auto invoke = [&](const Path &input, const std::string &pin, const Path &out,
                    const std::string &id) {
    return execute({harness, "run", input, pin, out, "--test", id});
  };
  auto altered = [&](const std::string &name, const J &spec, const std::string &id) {
    const auto input = work / (name + ".json");
    write(input, object({{"schema", "unllm.test-registry/1"}, {"tests", array({spec})}}));
    return invoke(input, sha(bytes(input)), work / name, id);
  };
  auto rejected = [&](const Result &process, const Path &out) {
    check(process.status == 2 && !fs::exists(out) && process.out.empty(),
          "An invalid registry or selection created a run");
  };

  const auto verified = expect_case(
      invoke(registry, registry_sha, work / "clean", clean_id),
      work / "clean", clean_id, 0, 0, "pass_verified", {});
  check(verified["observations"]["files"].asUInt64() > 0 &&
            verified["observations"]["violations"] == 0,
        "Clean pass lacked audit observations");
  const auto negative = expect_case(
      invoke(registry, registry_sha, work / "refused", refusal_id),
      work / "refused", refusal_id, 0, 1, "expected_refusal", {});
  check(negative["observations"]["disposition"] == "policy_violation" &&
            negative["observations"]["violations"] == 1,
        "Expected refusal lacked policy observation");

  auto spec = refusal;
  spec["inputs"]["fixture"] = "absent_root";
  spec["expected"] = "pass_verified";
  expect_case(altered("absent-root", spec, refusal_id), work / "absent-root",
              refusal_id, 2, 2, "infrastructure_error", "language_scan_unavailable");
  spec = refusal;
  spec["evidence"]["baseline"]["sha256"] = std::string(64, '0');
  expect_case(altered("stale-baseline", spec, refusal_id), work / "stale-baseline",
              refusal_id, 2, {}, "infrastructure_error", "pinned_input_unavailable", false);
  spec = refusal;
  spec["budget"]["max_output_bytes"] = 1;
  const auto budget = altered("output-budget", spec, refusal_id);
  const auto budget_result = load(work / "output-budget/receipt.json")["results"][0];
  expect_case(budget, work / "output-budget", refusal_id, 1, budget_result["exit_code"],
              "budget_exhausted", "read_or_output_budget");
  check(fs::file_size(work / "output-budget" / refusal_id / "stdout") +
                fs::file_size(work / "output-budget" / refusal_id / "stderr") == 1,
        "Capture exceeded the combined output budget");
  const auto deadline = execute({fs::canonical(argv[0]), "--deadline-control"},
                                {.wall_ms = 100, .max_output_bytes = 1024});
  check(deadline.timed_out && deadline.status == -1 && !deadline.output_exhausted,
        "The bounded supervisor did not enforce its deadline");

  rejected(invoke(registry, std::string(64, '0'), work / "wrong-pin", refusal_id),
           work / "wrong-pin");
  rejected(invoke(registry, registry_sha, work / "unsupported", "miner.cross_file"),
           work / "unsupported");
  spec = refusal;
  spec["inputs"]["executable"] = "/usr/bin/false";
  rejected(altered("executable-injection", spec, refusal_id), work / "executable-injection");
  spec = clean;
  spec["expected"] = "expected_refusal";
  rejected(altered("expectation-mismatch", spec, clean_id), work / "expectation-mismatch");
  const auto existing = bytes(work / "refused/receipt.json");
  check(invoke(registry, registry_sha, work / "refused", refusal_id).status == 2 &&
            bytes(work / "refused/receipt.json") == existing,
        "An existing receipt could be replaced");
  std::cout << work.string() << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
