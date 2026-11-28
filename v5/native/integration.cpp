#include "bundle.hpp"
#include "pilot.hpp"
#include <QByteArray>

namespace v5 {
namespace {
std::string unhex(const std::string &hex) {
  auto data = QByteArray::fromHex(QByteArray::fromStdString(hex));
  check(data.toHex().toStdString() == hex, "invalid byte fixture");
  return data.toStdString();
}
} // namespace
J ordinary_file_probes(const Path &exe, const Path &dest, const J &cases) {
  J observed = array();
  for (unsigned i = 0; i < cases.size(); ++i) {
    const auto &c = cases[i];
    auto path = dest / ("case-" + std::to_string(i));
    fs::create_directory(path);
    auto failure = c["failure"].asString();
    if (failure != "missing-input")
      save(path / "input", unhex(c.get("input", "61620a").asString()));
    if (failure == "destination-directory")
      fs::create_directory(path / "output");
    auto argv = sandbox(exe, path);
    append(argv, {"input", "output"});
    auto proc = execute(argv, {.seconds = 8, .probe_limits = true});
    check(proc.status == (failure.empty() ? 0 : 1),
          "unexpected program exit: " + std::to_string(i));
    if (!failure.empty()) {
      check(!fs::is_regular_file(path / "output"), "partial output");
      observed.append(failure);
    } else {
      auto raw = bytes(path / "output");
      check(c.isMember("json") ? parse(raw) == c["json"]
                               : raw == unhex(c["output"].asString()),
            "incorrect fixture output");
      observed.append(sha(raw));
    }
  }
  return observed;
}
namespace {
J ordinary_trial(const std::string &key, const J &row, const J &probe,
                 bool retained, bool numeric, const Files &stage, const Path &base,
                 const Path &draft, const Path &dest) {
  J report = object();
  auto spec =
      spec_for(probe["input_type"].asString(), probe["output_type"].asString(),
               object({{"outcome", key},
                       {"parameters", probe["parameters"]},
                       {"uncovered", array()}}));
  for (std::string label : {"baseline", "staged", "removed"}) {
    auto d = dest / label, control = d / "bundle";
    Path folder = label == "baseline" ? base : draft;
    if (label == "removed") {
      write_tree(control,
                 retained ? remove_binding(stage, row) : ablate(stage, key));
      folder = control;
    }
    auto emission = plan(folder, spec, d);
    if (label == "removed")
      fs::remove_all(control);
    auto plans = array();
    for (const auto &p : emission["providers"])
      if (p["status"] == "complete" && p["uncovered"].empty())
        plans.append(p);
    check(emission["interpretation_errors"].empty() &&
              emission["clarifications"].empty(),
          "fixed interpretation rejected");
    if (label == "removed" || (label == "baseline" && !retained)) {
      check(plans.empty(), "control unexpectedly passed");
      report[label] = object(
          {{"result", "no complete program"}, {"gaps", emission["gaps"]}});
      continue;
    }
    check(plans.size() == 1, "missing stage plan");
    auto p = plans[0];
    auto ids = strings(p["bricks"]);
    check(std::find(ids.begin(), ids.end(), row["brick"].asString()) !=
                  ids.end() &&
              p["source"].asString().find(row["call"].asString() + "(") !=
                  std::string::npos,
          "wrong provider");
    auto binary = probe_program(d / "program");
    build_emission(p, d, binary, "g++-15");
    std::set<std::string> packages;
    for (const auto &h : load(d / "components/helpers.json"))
      for (const auto &pkg : h["packages"])
        packages.insert(pkg.asString());
    report[label] = object(
        {{"result", "passed"},
         {"bricks", p["bricks"]},
         {"emitted_sha256", sha(p["source"].asString())},
         {"binary_sha256", digest(binary)},
         {"probes", ordinary_file_probes(binary, d, probe["cases"])},
         {"packages", string_array({packages.begin(), packages.end()})}});
    if (key == "prefixed_lines" || numeric) {
      auto chain = array();
      for (const auto &step : p["plan"]["steps"])
        chain.append(step["provider"]);
      check(chain == array({"read_lines", key, numeric ? "write_numbers" : "write_lines"}),
            "unexpected ordinary provider chain for " + key);
      report[label]["chain"] = chain;
    }
  }
  return report;
}
} // namespace
void integrate(const Path &extracted, const Path &dest) {
  auto base = verified_base();
  auto original = read_tree(base);
  original.erase("SHA256SUMS");
  auto registry = sources();
  auto anchors = load(v5_root() / "fixtures/annotations.json");
  J tasks = array(), meta = object();
  Files headers;
  auto baseline_rows =
      parse(original.at("providers/contracts.json"))["providers"];
  for (const auto &a : anchors) {
    auto key = a["id"].asString();
    auto src = a["source_id"].asString();
    const auto &source = registry[src];
    if (source["method"] == "reviewed-local-git-archive")
      continue;
    const auto &jobs = source["jobs"];
    auto selected = std::find_if(jobs.begin(), jobs.end(), [&](const J &job) {
      return job["selector"] == a["source_job"];
    });
    check(selected != jobs.end() && ((*selected)["route"] == "api" ||
                                     (*selected)["route"] == "direct"),
          "no matching reviewed executable route for " + key);
    bool is_api = (*selected)["route"] == "api";
    auto task =
        object({{"id", key},
                {"meaning", a["claims"]["postconditions"]["detail"]},
                {"from", a["binding"]["from"]},
                {"to", a["binding"]["to"]},
                {"packages", source.get("pkg_config", array())},
                {"origin", is_api ? "mined_api" : "mined_application"},
                {"call", (is_api ? "brick_miner::" : "brick_mined::") + key}});
    if (!is_api)
      task["args"] = object({{"column_1", "column"}});
    headers[key] = bytes(extracted / (key + ".hpp"));
    meta[key] = object({{"source_id", src},
                        {"revision", registry[src]["revision"]},
                        {"implementation_sha256", sha(headers[key])}});
    tasks.append(task);
  }
  auto stage = register_tasks(std::move(original), tasks, headers, meta, dest);
  seal(stage);
  auto draft = dest / ".bundle";
  write_tree(draft, stage);
  auto requirements = load(v5_root() / "fixtures/requirements.json");
  const auto standalone = load(extracted.parent_path() / "standalone/standalone.json");
  auto sequence_cases = load(v5_root() / "fixtures/sequence-probes.json");
  for (const auto &key : sequence_keys)
    requirements[key] = sequence_requirements(sequence_cases, key);
  J report = object();
  const auto staged_rows =
      parse(stage.at("providers/contracts.json"))["providers"];
  for (const auto &t : anchors) {
    auto key = t["id"].asString();
    auto selector = t["binding"];
    auto row =
        select_binding(staged_rows, key, selector["brick"].asString(),
                       selector["from"].asString(), selector["to"].asString());
    bool retained = std::find(baseline_rows.begin(), baseline_rows.end(),
                              row) != baseline_rows.end();
    const auto &source = registry[t["source_id"].asString()];
    const bool numeric = reviewed_numeric_pilot(source, row);
    auto trial = [&](const J &probe, const Path &dir) {
      return ordinary_trial(key, row, probe, retained, numeric, stage, base, draft, dir);
    };
    if (key == "prefixed_lines") {
      auto fixtures = load(v5_root() / "fixtures/prefix-probes.json");
      auto &result = report[key];
      J extra = object();
      for (const auto &c : fixtures) {
        auto name = c["name"].asString();
        auto arm = trial(prefix_requirement(c), dest / key / name);
        arm["prefix"] = c["prefix"];
        if (name == "comment") {
          check(result.isNull(), "duplicate primary prefix trial");
          result = arm;
        } else {
          check(!extra.isMember(name), "duplicate prefix trial");
          extra[name] = arm;
        }
      }
      check(result.isObject(), "missing primary prefix trial");
      result["parameter_trials"] = extra;
      result["argument_controls"] =
          prefix_argument_controls(draft, dest / key / "arguments");
    } else {
      const auto api_join = reviewed_pilot_api(source)
          ? pilot_api_join(draft, row, standalone[key]) : J{};
      const auto numeric_join = numeric ? numeric_direct_join(draft,
          extracted / "measure-source.json",
          v5_root() / "fixtures/numeric-sequence-client.cpp",
          v5_root() / "fixtures/measure-probes.json", row, standalone[key]) : J{};
      report[key] = trial(requirements[key], dest / key);
      if (!api_join.isNull())
        report[key]["shared_api"] = api_join;
      if (numeric)
        report[key]["numeric_direct"] = numeric_join;
      if (key == api)
        report[key]["sequence"] = integrate_pilot_api(dest, draft, row, standalone[key]);
    }
  }
  write(dest / "integration.json", report);
  emit_fifo(base, draft, dest / "fifo");
  run({"sha256sum", "--quiet", "--strict", "--check", "SHA256SUMS"},
      {.cwd = draft});
  fs::rename(draft, dest / "bundle");
}
} // namespace v5
