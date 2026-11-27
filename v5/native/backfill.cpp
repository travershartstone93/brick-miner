#include "bundle.hpp"
#include "migration_reports.hpp"
#include "queue.hpp"
#include <QByteArray>
#include <algorithm>
#include <regex>

namespace v5 {
namespace {
constexpr auto profile_id = "path-parts";
constexpr auto schema = "unllm.binding-backfill/1";

J annotation(const std::string &meaning) {
  auto claim = [](const char *status, const char *detail, J evidence = array()) {
    return object({{"status", status}, {"detail", detail}, {"evidence", evidence}});
  };
  auto claims = object();
  for (const auto *name : {"mathematical_properties", "formal_predicates", "concurrency",
                           "thread_affinity"})
    claims[name] = claim("unknown", "Unmeasured in this batch.");
  claims["preconditions"] = claim("declared", "An ordered sequence of POSIX path strings.",
                                    array({"source.json"}));
  claims["postconditions"] = claim("observed", "Matched the reviewed family oracle on the frozen inputs.",
                                     array({"standalone.json", "integration.json"}));
  claims["refinements"] = claim("observed", "The suite checked empty components, dot names, spelling and repeated values.",
                                  array({"spec.json", "standalone.json"}));
  claims["effects"] = claim("declared", "The callable projects path strings. File effects belong to the surrounding reader and writer.",
                               array({"source.json"}));
  claims["invariants"] = claim("observed", "The fixtures preserved sequence order and cardinality.",
                                  array({"standalone.json"}));
  claims["state_protocol"] = claim("not-applicable", "Each projection is one call returning a value.",
                                      array({"source.json"}));
  claims["ownership"] = claim("declared", "The qualified signature borrows a const sequence and returns an owned value.",
                                 array({"client.cpp"}));
  claims["upstream_usage"] = claim("declared", "Verified the archived operation and example.",
                                      array({"source.json", "spec.json"}));
  claims["specification_question"] = claim("declared", "Which component of each path should the program return?",
                                             array({"spec.json"}));
  return object({{"description", meaning}, {"primary_family", "files_storage"},
                 {"interface", object({{"semantic_input", "Ordered filesystem path strings"},
                                       {"semantic_output", meaning}, {"parameters", object()}})},
                 {"claims", claims}, {"facets", object({
                   {"technical_hierarchy", array({"files_storage", "lexical path operations"})},
                   {"application", array({"file inventory"})},
                   {"construction_role", array({"sequence transform"})},
                   {"abstraction", array({"lexical path projection"})},
                   {"implementation_form", array({"retained C++"})},
                   {"platform", array({"tested Linux x86_64"})},
                   {"dependencies", array({"C++17 standard library"})},
                   {"resources", array({"Resource scaling unmeasured"})}})}});
}

J cases_for(const J &probes, const J &candidate, const J &gallery) {
  auto cases = array();
  const auto rule = candidate["rule"].asString();
  for (const auto &row : probes["cases"]) {
    const auto &expected = row[rule];
    check(expected.isArray() && expected.size() == row["records"].size(),
          "Incomplete family probe oracle");
    cases.append(object({{"name", row["name"]}, {"records", row["records"]},
                         {"expected", expected}}));
  }
  const auto &example = gallery["cases"][rule];
  std::string input;
  for (const auto &record : cases[0u]["records"])
    input += record.asString() + "\n";
  check(cases[0u]["expected"] == example["expected"] &&
            QByteArray::fromStdString(input).toHex().toStdString() ==
                gallery["files_hex"][example["source"].asString()].asString(),
        "Family archive example differs from the frozen oracle");
  return cases;
}
} // namespace

J plan_backfill(const J &registry, const Path &package, const std::string &pin) {
  check_corpus(package);
  verify(package, pin);
  const auto profile = registry["qualification_batches"][profile_id];
  check(profile["probe_schema"] == "unllm.path-part-probes/1" &&
            profile["rules"].isArray() && !profile["rules"].empty(),
        "Missing reviewed path-part batch");
  const auto src = sources()[profile["source"].asString()];
  const auto member = profile["member"].asString();
  check(src["approval"] == "local-pilot" && src["members"].isMember(member) &&
            member == "headers/path_ops.hpp",
        "Unapproved or incompatible path-part source member");
  const auto ref = profile["reconciliation"];
  const auto frozen = bytes(project_file(runs, ref["path"].asString()));
  check(sha(frozen) == ref["sha256"].asString(), "Backfill reconciliation changed");
  const auto report = parse(frozen);
  check(report["catalog_sha256"] == pin && report["active_manifest_sha256"] == base_hash &&
            report["needs_evidence_with_saved_interpretation_use"].empty(),
        "Backfill parent differs from reviewed priority");
  const auto bundle = package / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  auto inventory = array(), candidates = object();
  const auto rules = strings(profile["rules"]);
  const auto header = Path(member).filename().string();
  const auto control = profile["control"];
  for (const auto &row : rows) {
    if (row["header"] != header)
      continue;
    const auto record = file_binding_identity(row, bundle);
    check(record["header_sha256"] == src["members"][member][1u], "Path family header mismatch");
    const auto id = row["id"].asString();
    check(std::regex_match(id, std::regex("[a-z][a-z0-9_]*")), "Invalid batch binding ID");
    const auto &active = report["active_bindings"];
    const auto state = std::find_if(active.begin(), active.end(), [&](const J &entry) {
      return entry["binding"]["key"] == record["key"] &&
             entry["binding"]["binding_sha256"] == record["binding_sha256"];
    });
    std::string disposition = "pending", reason;
    if (state == active.end())
      reason = "Binding has no reviewed legacy lineage";
    else if ((*state)["disposition"] != "pending-qualification") {
      disposition = "existing";
      reason = "Binding already has reviewed evidence";
    } else if (std::find(rules.begin(), rules.end(), id) == rules.end())
      reason = "No approved probe rule for this binding";
    else if (row["from"] != "strings" || row["to"] != "strings" ||
             row["args"] != array() || row["effect"] != id ||
             !std::regex_match(row["call"].asString(), std::regex("bricks::[a-z][a-z_0-9]*")))
      reason = "Binding differs from the approved sequence-call shape";
    else {
      auto job = object({{"binding", row}, {"record", record}, {"rule", id}, {"control", false}});
      candidates["qualify-" + id] = job;
      if (control["binding"] == id) {
        check(control["rule"] != id &&
                  std::find(rules.begin(), rules.end(), control["rule"].asString()) != rules.end(),
              "Invalid seeded oracle control");
        job["control"] = true;
        job["rule"] = control["rule"];
        candidates["qualify-control"] = job;
      }
      disposition = "scheduled";
      reason = "Reviewed source, ABI and evidence rule";
    }
    inventory.append(object({{"binding", record["key"]}, {"disposition", disposition},
                              {"reason", reason}}));
  }
  return object({{"schema", schema}, {"parent", package.string()}, {"parent_sha256", pin},
                 {"profile", profile}, {"inventory", inventory}, {"candidates", candidates}});
}

std::vector<Job> backfill_jobs(const J &batch) {
  check(batch["schema"] == schema && batch["candidates"].isObject(), "Unknown backfill plan");
  std::vector<Job> jobs;
  for (const auto &name : batch["candidates"].getMemberNames()) {
    check(std::regex_match(name, std::regex("qualify-[a-z][a-z0-9_]*")), "Invalid backfill job name");
    jobs.push_back({name, batch["profile"]["source"].asString(), "direct", "foundational",
                    batch["candidates"][name]["control"].asBool() ? 1u : 0u, {}});
  }
  return jobs;
}

void qualify_batch_member(const J &batch, const std::string &name, const Path &out) {
  check(batch["schema"] == schema && batch["candidates"].isMember(name), "Unscheduled backfill worker");
  const Path package = batch["parent"].asString(), stage = out / ".stage";
  const auto pin = batch["parent_sha256"].asString();
  verify(package, pin);
  const auto &profile = batch["profile"], &candidate = batch["candidates"][name];
  const auto &row = candidate["binding"], &record = candidate["record"];
  const auto source_id = profile["source"].asString(), id = row["id"].asString();
  const auto src = sources()[source_id];
  const auto doc = archive_member(src, src["documentation"].asString());
  const auto examples = archive_member(src, src["examples"].asString());
  check(sha(doc) == src["documentation_sha256"].asString() &&
            sha(examples) == src["examples_sha256"].asString(),
        "Changed path family upstream evidence");
  const auto bundle = package / "bundle";
  const auto defs = load(bundle / "providers/contracts.json");
  const auto meaning = defs["outcomes"][id]["meaning"].asString();
  const auto declaration = id + "|strings|strings|" + row["call"].asString() + "||" + meaning;
  check(doc.find("\n" + declaration + "\n") != std::string::npos &&
            std::count(defs["providers"].begin(), defs["providers"].end(), row) == 1 &&
            file_binding_identity(row, bundle) == record,
        "Changed scheduled path call");
  auto source = retained_source(stage, source_id, "project-LICENSE");
  source["binding"] = row;
  source["declaration"] = declaration;
  source["probe_schema"] = profile["probe_schema"];
  write(stage / "source.json", source);
  save_file_registry(stage, src, v5_root() / "sources.json", "");
  fs::copy_file(project_file(v5_root(), profile["client"].asString()), stage / "client.cpp");
  const auto probes = load(project_file(v5_root(), profile["probes"].asString()));
  check(probes["schema"] == profile["probe_schema"], "Unknown path probe rules");
  const auto cases = cases_for(probes, candidate, parse(examples));
  write(stage / "spec.json", object({{"binding", record["key"]}, {"cases", cases},
                                      {"rule", candidate["rule"]}}));
  const auto tools = file_qualification_tools();
  const auto scratch = out / ".test-programs", exe = scratch / "direct";
  fs::create_directory(scratch);
  Strings compile{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I", stage / "original/headers",
                  "-DBRICK_HEADER=\"path_ops.hpp\"", "-DBRICK_CALL=" + row["call"].asString(),
                  stage / "client.cpp", "-o", exe};
  append(compile, flags({"jsoncpp"}));
  run(compile);
  auto inputs = array(), expected = array();
  for (const auto &test : cases) {
    inputs.append(test["records"]);
    expected.append(test["expected"]);
  }
  const auto call = [&] {
    return parse(run(sandbox(exe), {.input = dump(inputs), .seconds = 10, .probe_limits = true}));
  };
  const auto observed = call();
  const bool matches = observed == expected;
  auto result = object({{"binding", record["key"]}, {"origin", "retained"},
                        {"control", candidate["control"]}});
  if (!matches || candidate["control"].asBool()) {
    check(!matches, "Seeded qualification control unexpectedly passed");
    result["disposition"] = "rejected";
    result["reason"] = "Direct executable disagrees with the reviewed probe oracle";
    result["binary_sha256"] = digest(exe);
    result["expected"] = expected;
    result["observed"] = observed;
    fs::remove_all(scratch);
    write(out / "result.json", result);
    return;
  }
  check(call() == observed, "Path-part direct observations did not reproduce");
  write(stage / "standalone.json", object({{"observed", observed}, {"fresh_processes", 2}}));
  write(stage / "environment.json", path_client_environment(exe, tools));
  const auto spec = spec_for("text/plain", "application/json",
      object({{"outcome", id}, {"parameters", object()}, {"uncovered", array()}}));
  const auto chain = array({"read_lines", id, "write_texts"});
  auto ordinary_cases = array();
  for (const auto &fixture : cases) {
    std::string input;
    for (const auto &record : fixture["records"])
      input += record.asString() + "\n";
    ordinary_cases.append(object({{"name", fixture["name"]}, {"input", input},
                                   {"expected", fixture["expected"]}}));
  }
  const auto baseline = emit_json_file_suite(out, verified_base(), "baseline", spec, chain, ordinary_cases);
  const auto staged = emit_json_file_suite(out, bundle, "staged", spec, chain, ordinary_cases);
  check(baseline == staged, "Ordinary path differs between catalog arms");
  const auto cut = out / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), row));
  const auto removed = plan(cut, spec, out / "removed");
  check(removed["providers"].isArray() && removed["providers"].empty() &&
            removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
            removed["gaps"]["r"].asString().find(id) != std::string::npos,
        "Exact batch removal did not block the candidate goal");
  write(stage / "integration.json", object({{"baseline", baseline}, {"staged", staged},
                                              {"removed_gaps", removed["gaps"]}}));
  write(stage / "annotation.json", annotation(meaning));
  check(tools == file_qualification_tools(), "Changed batch qualification toolchain");
  const auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  const auto manifest = seal_file_qualification(out, package, pin, array({record}), 0, contract);
  result["disposition"] = "qualified";
  result["manifest_sha256"] = digest(manifest);
  result["manifest"] = "stage/manifest.json";
  write(out / "result.json", result);
}
} // namespace v5
