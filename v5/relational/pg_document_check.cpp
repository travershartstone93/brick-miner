#include "common.hpp"
#include "../program/evidence.hpp"
#include <cmath>
#include <iostream>
#include <map>
namespace {
using namespace miner;
J read_pin(const J &p, unsigned mb) { return load(program::verify_pin(p, mb)); }
J same_number(const J &j) {
  if (j.isArray()) {
    J a = array();
    for (const auto &t : j)
      a.append(same_number(t));
    return a;
  }
  if (j.isObject()) {
    J a = object();
    for (const auto &k : j.getMemberNames())
      a[k] = same_number(j[k]);
    return a;
  }
  // Preserve exact wide integers; canonicalize integral binary64 only in the
  // exact integer range.
  if (j.type() == Json::realValue && std::isfinite(j.asDouble()) &&
      std::abs(j.asDouble()) <= 9007199254740991. &&
      std::trunc(j.asDouble()) == j.asDouble())
    return J(Json::Int64(j.asDouble()));
  if (j.type() == Json::uintValue && j.isInt64())
    return J(j.asInt64());
  return j;
}
Strings isolate(const Path &runtime, const Path &input, const Path &product) {
  return {"/usr/bin/prlimit",
          "--cpu=8",
          "--as=536870912",
          "--fsize=1048576",
          "--",
          "/usr/bin/bwrap",
          "--unshare-all",
          "--die-with-parent",
          "--new-session",
          "--cap-drop",
          "ALL",
          "--ro-bind",
          "/usr",
          "/usr",
          "--symlink",
          "usr/lib",
          "/lib",
          "--symlink",
          "usr/lib",
          "/lib64",
          "--dev",
          "/dev",
          "--tmpfs",
          "/tmp",
          "--dir",
          "/inputs",
          "--ro-bind",
          input,
          "/inputs/job",
          "--ro-bind",
          runtime,
          "/runtime",
          "--bind",
          product,
          "/output",
          "--clearenv",
          "--setenv",
          "LC_ALL",
          "C",
          "--setenv",
          "TZ",
          "UTC",
          "--setenv",
          "LD_LIBRARY_PATH",
          "/runtime",
          "--",
          "/runtime/program",
          "/inputs/job",
          "/output/report"};
}
} // namespace
int main(int argc, char **argv) {
  using namespace miner;
  try {
    check(argc == 4, "v5-pg-document-check PLAN SHA NEW-OUTPUT");
    check(sha(bytes(argv[1])) == argv[2], "Changed development plan");
    auto p = load(argv[1]);
    auto grant = read_pin(p["authorization"], 1);
    check(grant["parts"] == p["parts"] && grant["budget"]["max_parts"] == 12 &&
              grant["budget"]["max_processes"] == 36 &&
              grant["scope"].asString().starts_with("local development"),
          "Wrong development scope");
    auto material = read_pin(p["parts"], 64),
         docs = read_pin(p["witnesses"], 24);
    check(docs["partition"] == "public" &&
              docs["materialization"] == p["parts"],
          "Crossed examples");
    std::map<std::string, J> grid;
    for (const auto &w : docs["witnesses"])
      grid[w["id"].asString()].append(w);
    const auto out = fs::absolute(argv[3]);
    check(fs::create_directory(out), "Fresh destination required");
    J results = array();
    unsigned matches = 0, refuses = 0, attempts = 0;
    std::map<std::string, J> ranked;
    for (const auto &part : material["parts"])
      if (grid.contains(part["id"].asString()))
        ranked.emplace(part["rank"].asString(), part);
    for (const auto &[rank, part] : ranked) {
      if (results.size() == 12)
        break;
      auto id = part["id"].asString();
      auto work = out / id;
      fs::create_directories(work / "output");
      auto driver = program::verify_pin(part["driver"], 4),
           service = program::verify_pin(part["service"], 8);
      check(driver.parent_path() == service.parent_path(),
            "Crossed service and driver");
      auto inputs = array(), expected = array();
      for (const auto &w : grid[id]) {
        auto rid = std::to_string(inputs.size());
        inputs.append(object({{"id", rid}, {"arguments", w["arguments"]}}));
        expected.append(
            object({{"id", rid}, {"values", array({w["expected"]})}}));
      }
      auto file = work / "input.json";
      write(file, object({{"schema", "unllm.standard-arguments/1"},
                          {"rows", inputs}}));
      auto report = work / "output/report";
      save(report, "retained previously\n");
      RunOptions opts;
      opts.wall_ms = 12000;
      opts.max_output_bytes = 65536;
      opts.own_process_group = true;
      auto pos =
          execute(isolate(driver.parent_path(), file, work / "output"), opts);
      ++attempts;
      bool ok = !pos.timed_out && pos.status == 0 &&
                same_number(load(report)) ==
                    same_number(object({{"schema", "unllm.standard-results/1"},
                                        {"rows", expected}}));
      if (ok)
        ++matches;
      J actual;
      if (pos.status == 0)
        actual = load(report);
      auto invalid = work / "wrong-input.json";
      write(invalid,
            object({{"schema", "unllm.standard-arguments/1"},
                    {"rows", array({object({{"id", "malformed"},
                                            {"arguments", array()}})})}}));
      save(report, "retained previously\n");
      auto neg = execute(
          isolate(driver.parent_path(), invalid, work / "output"), opts);
      ++attempts;
      bool reject = neg.status != 0 && !neg.timed_out &&
                    bytes(report) == "retained previously\n";
      if (reject)
        ++refuses;
      results.append(object({{"id", id},
                             {"oid", part["oid"]},
                             {"symbol", part["prosrc"]},
                             {"rows", inputs.size()},
                             {"positive", ok},
                             {"positive_status", pos.status},
                             {"positive_stderr", pos.err.substr(0, 500)},
                             {"expected", expected},
                             {"actual", actual},
                             {"wrong_arity_preserved", reject},
                             {"rank", rank}}));
    }
    write(out / "receipt.json",
          object({{"schema", "unllm.pg-document-development/1"},
                  {"plan_sha256", argv[2]},
                  {"results", results},
                  {"positive_agreement", matches},
                  {"refusal_preserved", refuses},
                  {"invocations", attempts},
                  {"qualified", 0}}));
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
