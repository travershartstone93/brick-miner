#include "bundle.hpp"
#include "migration_reports.hpp"
#include "queue.hpp"
#include <QByteArray>
#include <algorithm>
#include <climits>
#include <regex>

namespace v5 {
namespace {
constexpr auto schema = "unllm.binding-backfill/1";

J annotation(const std::string &meaning, const J &candidate, const J &profile) {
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
  auto result = object({{"description", meaning}, {"primary_family", "files_storage"},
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
  if (candidate["origin"] == "acquired") {
    const auto &rule = profile["acquired_rules"][candidate["binding"]["id"].asString()];
    result["primary_family"] = rule["primary_family"];
    result["interface"]["semantic_input"] = rule["semantic_input"];
    for (const auto &facet : rule["facets"].getMemberNames())
      result["facets"][facet] = rule["facets"][facet];
    for (const auto &name : rule["claims"].getMemberNames())
      result["claims"][name] = rule["claims"][name];
  }
  return result;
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
  check(!cases.empty(), "Empty family probe suite");
  if (gallery.isNull())
    return cases;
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

J acquired_source(const Path &stage, const Path &package, const J &candidate,
                  const J &profile, const J &src) {
  const auto &rule = profile["acquired_rules"][candidate["binding"]["id"].asString()];
  const auto &contract = candidate["acquired_contract"];
  const auto &header = contract["source"];
  const auto original_registry_pin = digest(package / "sources.json");
  const auto acquisition = load(package / "evidence/acquisition.json");
  const auto inputs = load(package / "evidence/inputs.json");
  const auto extraction = load(package / "evidence/api.json");
  const auto &source_id = src["id"].asString();
  auto matches_source = [&](const J &entry) { return entry["id"] == source_id; };
  const auto archived_sources = load(package / "sources.json")["sources"];
  check(std::count_if(archived_sources.begin(), archived_sources.end(), matches_source) == 1 &&
            *std::find_if(archived_sources.begin(), archived_sources.end(), matches_source) == src &&
            header["id"] == source_id && header["revision"] == src["revision"] &&
            header["archive_sha256"] == src["sha256"] &&
            header["source_registry_sha256"] == original_registry_pin &&
            acquisition["schema"] == "unllm.acquisition-evidence/1" &&
            acquisition["registry_sha256"] == original_registry_pin &&
            inputs["base_sha256"] == base_hash,
        "Acquired contract does not match the approved source and acquisition inputs");
  const auto &input = inputs["sources"][source_id];
  for (const auto *key : {"approval", "method", "revision", "sha256"})
    check(input[key] == src[key], "Acquisition inventory differs from approved source");
  check(src["method"] == "signed-local-package" &&
            !inputs["package_signers"][source_id].asString().empty(),
        "Missing signed acquisition inventory evidence");
  const auto &checkpoints = acquisition["checkpoints"];
  check(std::count_if(checkpoints.begin(), checkpoints.end(), [&](const J &entry) {
          return entry["schema"] == "unllm.acquisition-checkpoint/1" &&
                 entry["source"] == source_id && entry["route"] == "api" &&
                 entry["phase"] == rule["phase"];
        }) == 1 &&
            extraction["schema"] == "unllm.api-extraction/1" &&
            extraction["source"] == source_id && extraction["symbol"] == rule["symbol"] &&
            extraction["implementation_sha256"] == candidate["record"]["header_sha256"] &&
            header["implementation_sha256"] == extraction["implementation_sha256"],
        "Acquisition extraction receipt differs from the approved API binding");
  const auto symbols = strings(src["symbols"]);
  check(std::find(symbols.begin(), symbols.end(), rule["symbol"].asString()) != symbols.end(),
        "Acquisition symbol is outside source approval");
  const auto implementation = project_file(package / "bundle", header["header"].asString());
  fs::create_directories(stage / "original/headers");
  fs::copy_file(implementation, stage / "original/headers" / implementation.filename());
  check(rule["notices"].isArray() && !rule["notices"].empty(),
        "Acquisition has no approved notice list");
  fs::create_directory(stage / "notices");
  auto notices = object();
  for (const auto &name : strings(rule["notices"])) {
    check(Path(name).filename() == name, "Invalid acquired notice filename");
    const auto original = project_file(package / "notices", name);
    fs::copy_file(original, stage / "notices" / name);
    notices[name] = digest(original);
  }
  return object({{"original_contract_sha256", sha(dump(contract))},
                 {"acquisition_receipt_sha256", digest(package / "evidence/acquisition.json")},
                 {"inventory_sha256", digest(package / "evidence/inputs.json")},
                 {"extraction", extraction}, {"source", src}, {"notices", notices}});
}
} // namespace

J plan_backfill(const J &registry, const Path &package, const std::string &pin,
                const std::string &profile_id) {
  check_corpus(package);
  verify(package, pin);
  const auto profile = registry["qualification_batches"][profile_id];
  const bool acquired = profile["origin"] == "acquired";
  check(profile.isObject() && (!acquired || profile["acquired_rules"].isObject()) &&
            profile["probe_schema"].isString() &&
            profile["rules"].isArray() && !profile["rules"].empty(),
        "Missing reviewed qualification batch");
  const auto src = sources()[profile["source"].asString()];
  const auto member = profile["member"].asString();
  check(src["approval"] == "local-pilot" &&
            (acquired || (src["members"].isMember(member) && member == "headers/path_ops.hpp")),
        "Unapproved or incompatible batch source");
  J report, contracts;
  if (acquired) {
    contracts = load(package / "contracts.json");
  } else {
    const auto ref = profile["reconciliation"];
    const auto frozen = bytes(project_file(runs, ref["path"].asString()));
    check(sha(frozen) == ref["sha256"].asString(), "Backfill reconciliation changed");
    report = parse(frozen);
    check(report["catalog_sha256"] == pin && report["active_manifest_sha256"] == base_hash &&
              report["needs_evidence_with_saved_interpretation_use"].empty(),
          "Backfill parent differs from reviewed priority");
  }
  const auto bundle = package / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  auto inventory = array(), candidates = object();
  const auto rules = strings(profile["rules"]);
  const auto header = Path(member).filename().string();
  const auto control = profile["control"];
  for (const auto &row : rows) {
    J contract;
    if (acquired) {
      for (const auto &entry : contracts) {
        const auto &iface = entry["interface"];
        if (entry["source"]["id"] == src["id"] && entry["provider_id"] == row["brick"] &&
            entry["capability_id"] == row["effect"] && iface["structural_input"] == row["from"] &&
            iface["structural_output"] == row["to"] && iface["callable"] == row["call"]) {
          check(contract.isNull(), "Ambiguous acquired binding match");
          contract = entry;
        }
      }
    }
    if (acquired ? contract.isNull() : row["header"] != header)
      continue;
    const auto record = file_binding_identity(row, bundle);
    if (!acquired)
      check(record["header_sha256"] == src["members"][member][1u], "Path family header mismatch");
    const auto id = row["id"].asString();
    check(std::regex_match(id, std::regex("[a-z][a-z0-9_]*")), "Invalid batch binding ID");
    const auto active = report.get("active_bindings", array());
    const auto state = std::find_if(active.begin(), active.end(), [&](const J &entry) {
      return entry["binding"]["key"] == record["key"] &&
             entry["binding"]["binding_sha256"] == record["binding_sha256"];
    });
    std::string disposition = "pending", reason;
    if (!acquired && state == active.end())
      reason = "Binding has no reviewed legacy lineage";
    else if (!acquired && (*state)["disposition"] != "pending-qualification") {
      disposition = "existing";
      reason = "Binding already has reviewed evidence";
    } else if (std::find(rules.begin(), rules.end(), id) == rules.end() ||
               (acquired && !profile["acquired_rules"].isMember(id)))
      reason = "No approved probe rule for this binding";
    else if (row["from"] != "strings" || row["to"] != "strings" ||
             row["args"] != array() || row["effect"] != id ||
             !std::regex_match(row["call"].asString(),
                               std::regex("(bricks|brick_miner)::[a-z][a-z_0-9]*")))
      reason = "Binding differs from the approved sequence-call shape";
    else {
      auto job = object({{"binding", row}, {"record", record}, {"rule", id}, {"control", false}});
      job["origin"] = acquired ? "acquired" : "retained";
      if (acquired)
        job["acquired_contract"] = contract;
      check(!candidates.isMember("qualify-" + id), "Duplicate batch job ID " + id);
      candidates["qualify-" + id] = job;
      if (control["binding"] == id) {
        check(control["rule"].isString() && control["rule"] != id, "Invalid seeded oracle control");
        job["control"] = true;
        job["rule"] = control["rule"];
        candidates["qualify-control"] = job;
      }
      disposition = "scheduled";
      reason = "Reviewed source, ABI and evidence rule";
    }
    inventory.append(object({{"binding", record["key"]}, {"disposition", disposition},
                              {"origin", acquired ? "acquired" : "retained"},
                              {"reason", reason}}));
  }
  check(!inventory.empty(), "No catalog bindings match the reviewed batch source");
  return object({{"schema", schema}, {"parent", package.string()}, {"parent_sha256", pin},
                 {"profile", profile}, {"inventory", inventory}, {"candidates", candidates}});
}

std::vector<Job> backfill_jobs(const J &batch) {
  check(batch["schema"] == schema && batch["candidates"].isObject(), "Unknown backfill plan");
  std::vector<Job> jobs;
  for (const auto &name : batch["candidates"].getMemberNames()) {
    check(std::regex_match(name, std::regex("qualify-[a-z][a-z0-9_]*")), "Invalid backfill job name");
    const auto &candidate = batch["candidates"][name];
    jobs.push_back({name, batch["profile"]["source"].asString(),
                    candidate["origin"] == "acquired" ? "api" : "direct",
                    "foundational", candidate["control"].asBool() ? 1u : 0u, {}});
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
  const bool acquired = candidate["origin"] == "acquired";
  const auto src = sources()[source_id];
  const auto bundle = package / "bundle";
  const auto defs = load(bundle / "providers/contracts.json");
  const auto meaning = defs["outcomes"][id]["meaning"].asString();
  check(std::count(defs["providers"].begin(), defs["providers"].end(), row) == 1 &&
            file_binding_identity(row, bundle) == record,
        "Changed scheduled binding");
  J source, gallery;
  if (acquired) {
    check(candidate["acquired_contract"]["description"] == meaning,
          "Acquisition description differs from planner effect");
    source = acquired_source(stage, package, candidate, profile, src);
  } else {
    const auto doc = archive_member(src, src["documentation"].asString());
    const auto examples = archive_member(src, src["examples"].asString());
    check(sha(doc) == src["documentation_sha256"].asString() &&
              sha(examples) == src["examples_sha256"].asString(),
          "Changed path family upstream evidence");
    const auto declaration = id + "|strings|strings|" + row["call"].asString() + "||" + meaning;
    check(doc.find("\n" + declaration + "\n") != std::string::npos,
          "Changed scheduled path declaration");
    source = retained_source(stage, source_id, "project-LICENSE");
    source["declaration"] = declaration;
    gallery = parse(examples);
  }
  source["binding"] = row;
  source["probe_schema"] = profile["probe_schema"];
  write(stage / "source.json", source);
  save_file_registry(stage, src, v5_root() / "sources.json", "");
  fs::copy_file(project_file(v5_root(), profile["client"].asString()), stage / "client.cpp");
  const auto probes = load(project_file(v5_root(), profile["probes"].asString()));
  check(probes["schema"] == profile["probe_schema"], "Unknown sequence probe rules");
  const auto cases = cases_for(probes, candidate, gallery);
  write(stage / "spec.json", object({{"binding", record["key"]}, {"cases", cases},
                                      {"rule", candidate["rule"]}}));
  const auto tools = file_qualification_tools();
  const auto scratch = out / ".test-programs", exe = scratch / "direct";
  fs::create_directory(scratch);
  Strings compile{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I", stage / "original/headers",
                  "-DBRICK_HEADER=\"" + record["header"].asString() + "\"",
                  "-DBRICK_CALL=" + row["call"].asString(),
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
  auto result = object({{"binding", record["key"]}, {"origin", candidate["origin"]},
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
  check(call() == observed, "Direct sequence observations did not reproduce");
  write(stage / "standalone.json", object({{"observed", observed}, {"fresh_processes", 2}}));
  write(stage / "environment.json", path_client_environment(exe, tools));
  const auto spec = spec_for("text/plain", "application/json",
      object({{"outcome", id}, {"parameters", object()}, {"uncovered", array()}}));
  const auto chain = array({"read_lines", id, "write_texts"});
  auto ordinary_cases = array();
  for (const auto &fixture : cases) {
    std::string input;
    for (const auto &record : fixture["records"]) {
      if (acquired)
        check(record.asString().find_first_of("\r\n") == std::string::npos,
              "Acquired probe cannot round-trip through the line reader");
      input += record.asString() + "\n";
    }
    if (acquired)
      for (const auto &record : fixture["expected"]) {
        const auto value = record.asString();
        check(value.size() <= INT_MAX && std::all_of(value.begin(), value.end(),
                    [](unsigned char c) { return c < 0x80; }),
              "Acquired probe escaped the ASCII JSON writer test scope");
      }
    ordinary_cases.append(object({{"name", fixture["name"]}, {"input", input},
                                   {"expected", fixture["expected"]}}));
  }
  J baseline;
  if (acquired) {
    const auto prior = plan(verified_base(), spec, out / "baseline");
    check(prior["providers"].isArray() && prior["providers"].empty(),
          "Acquisition baseline already binds the candidate goal");
    baseline = object({{"gaps", prior["gaps"]},
                       {"interpretation_errors", prior["interpretation_errors"]}});
    ordinary_cases.append(object({{"name", "missing-input"}, {"error", "read failure"}}));
  } else {
    baseline = emit_json_file_suite(out, verified_base(), "baseline", spec, chain, ordinary_cases);
  }
  const auto staged = emit_json_file_suite(out, bundle, "staged", spec, chain, ordinary_cases);
  if (!acquired)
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
  write(stage / "annotation.json", annotation(meaning, candidate, profile));
  check(tools == file_qualification_tools(), "Changed batch qualification toolchain");
  const auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  const auto manifest = seal_file_qualification(out, package, pin, array({record}), 0, contract);
  result["disposition"] = "qualified";
  result["manifest_sha256"] = digest(manifest);
  result["manifest"] = "stage/manifest.json";
  write(out / "result.json", result);
}
} // namespace v5
