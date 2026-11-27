#include "common.hpp"
#include <chrono>
#include <fcntl.h>
#include <iostream>
#include <sys/file.h>
#include <thread>
#include <unistd.h>

namespace {
using namespace miner;
const std::string clean_id = "miner.language.maintained_tree";
const std::string refusal_id = "miner.language.forbidden_cache";
const std::string cross_id = "miner.cross_file";
const std::string conditional_id = "miner.detached_row.conditional_field";

int cleanup_probe(std::string_view reason, const Path &folder, bool detached) {
  int ready[2];
  check(::pipe(ready) == 0, "Cannot open the descendant readiness pipe");
  const auto descendant = ::fork();
  check(descendant >= 0, "Cannot launch the controlled descendant");
  if (descendant == 0) {
    ::close(ready[0]);
    const int held = ::open((folder / "descendant.lock").c_str(), O_CREAT | O_RDWR, 0600);
    if ((detached && ::setsid() < 0) || held < 0 || ::flock(held, LOCK_EX) != 0 ||
        ::write(ready[1], "1", 1) != 1)
      _exit(3);
    ::close(ready[1]);
    for (;;)
      ::pause();
  }
  ::close(ready[1]);
  char signal;
  check(::read(ready[0], &signal, 1) == 1 && signal == '1',
        "Descendant did not signal readiness");
  ::close(ready[0]);
  const int witness = ::open((folder / "descendant.lock").c_str(), O_RDWR);
  check(witness >= 0, "Cannot inspect the descendant lock");
  const bool held = ::flock(witness, LOCK_EX | LOCK_NB) != 0 &&
                    (errno == EWOULDBLOCK || errno == EAGAIN);
  ::close(witness);
  check(held, "Descendant lock was not held");
  save(folder / "ready", detached ? "detached descendant held the lock\n"
                                    : "owned process group descendant held the lock\n");
  if (reason == "normal")
    return 0;
  if (reason == "output")
    std::cout << std::string(2048, 'x') << std::flush;
  for (;;)
    ::pause();
}

J verify_cleanup(const Path &self, const Path &work, bool isolated) {
  J observations = object();
  for (const std::string reason : {"normal", "deadline", "output"}) {
    if (!isolated && reason == "normal")
      continue;
    const auto dest = work / ((isolated ? "cleanup-" : "group-cleanup-") + reason);
    fs::create_directory(dest);
    Strings argv{self, "--group-cleanup-probe", reason, dest};
    if (isolated) {
      argv = sandbox(self, dest);
      const auto anchor = (root / "src/host/common.cpp").string();
      argv.insert(argv.end() - 1, {"--ro-bind", anchor, anchor});
      append(argv, {"--cleanup-probe", reason});
    }
    const auto result = execute(argv, {.wall_ms = reason == "deadline" ? 1500 : 5000,
                                       .max_output_bytes = 128,
                                       .own_process_group = !isolated});
    const auto marker = bytes(dest / "ready");
    check(marker == (isolated ? "detached descendant held the lock\n"
                               : "owned process group descendant held the lock\n") &&
              result.timed_out == (reason == "deadline") &&
              result.output_exhausted == (reason == "output") &&
              ((result.status == 0) == (reason == "normal")),
          "Unexpected sandbox cleanup control outcome: " + reason);
    const int lock = ::open((dest / "descendant.lock").c_str(), O_RDWR);
    check(lock >= 0, "Cannot reopen the controlled descendant lock");
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    bool released = false;
    do {
      released = ::flock(lock, LOCK_EX | LOCK_NB) == 0;
      if (!released)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    } while (!released && std::chrono::steady_clock::now() < until);
    ::close(lock);
    check(released, "Sandbox left a descendant running after " + reason);
    observations[reason] = object({{isolated ? "detached_descendant_lock_released"
                                             : "owned_descendant_lock_released", released},
                                   {"exit_code", result.status},
                                   {"timed_out", result.timed_out},
                                   {"output_exhausted", result.output_exhausted},
                                   {"ready_sha256", sha(marker)}});
  }
  return observations;
}

J expect_case(const Result &process, const Path &out, const std::string &id,
              int exit, const J &native_exit, const std::string &status,
              const J &failure, bool invoked = true) {
  check(process.status == exit,
        "Incorrect harness exit " + std::to_string(process.status) +
            (process.timed_out ? " (test driver deadline): " : ": ") +
            process.err + process.out);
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
  if (argc == 3 && std::string_view(argv[1]) == "--cleanup-probe")
    return cleanup_probe(argv[2], "/case", true);
  if (argc == 4 && std::string_view(argv[1]) == "--group-cleanup-probe")
    return cleanup_probe(argv[2], argv[3], false);
  if (argc == 2 && std::string_view(argv[1]) == "--deadline-control") {
    std::this_thread::sleep_for(std::chrono::seconds(3));
    return 0;
  }
  check(argc == 3, "Usage: v5-harness-check HARNESS REGISTRY");
  const Path harness = fs::canonical(argv[1]), registry = fs::canonical(argv[2]);
  const auto raw = bytes(registry), registry_sha = sha(raw);
  const auto specs = load(registry)["tests"];
  J refusal, clean, cross, conditional;
  for (const auto &spec : specs) {
    if (spec["id"] == J(refusal_id)) refusal = spec;
    if (spec["id"] == J(clean_id)) clean = spec;
    if (spec["id"] == J(cross_id)) cross = spec;
    if (spec["id"] == J(conditional_id)) conditional = spec;
  }
  check(refusal.isObject() && clean.isObject() && cross.isObject() && conditional.isObject(),
        "Missing registered harness controls");
  const auto work = fresh_run("v5-miner-harness");
  const auto self = fs::canonical(argv[0]);
  write(work / "cleanup.json", verify_cleanup(self, work, true));
  write(work / "group-cleanup.json", verify_cleanup(self, work, false));
  auto invoke = [&](const Path &input, const std::string &pin, const Path &out,
                    const std::string &id) {
    const auto &registered = id == cross_id ? cross : clean;
    const int runner_ms = registered["budget"]["wall_ms"].asInt();
    return execute({harness, "run", input, pin, out, "--test", id},
                   {.seconds = (runner_ms + 999) / 1000 + 30});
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
  rejected(invoke(registry, registry_sha, work / "unsupported", "miner.capability_gap"),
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
  spec = cross;
  spec["inputs"]["fixture_tree_sha256"] = std::string(64, '0');
  expect_case(altered("stale-cross-fixture", spec, cross_id), work / "stale-cross-fixture",
              cross_id, 2, {}, "infrastructure_error", "pinned_input_unavailable", false);
  spec = conditional;
  spec["inputs"]["fixtures"]["spec.json"] = std::string(64, '0');
  expect_case(altered("stale-detached-fixture", spec, conditional_id),
              work / "stale-detached-fixture", conditional_id, 2, {},
              "infrastructure_error", "pinned_input_unavailable", false);
  const auto cross_verified = expect_case(
      invoke(registry, registry_sha, work / "cross", cross_id),
      work / "cross", cross_id, 0, 0, "pass_verified", {});
  check(cross_verified["observations"]["fixture_variants"] == 3 &&
            cross_verified["observations"]["callables"] == 7 &&
            fs::is_empty(work / "cross" / cross_id / "scratch"),
        "Cross-file run did not verify the frozen invariants and retire its scratch files");
  std::cout << work.string() << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
