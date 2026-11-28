#include "migration_reports.hpp"
#include "pilot.hpp"
#include <algorithm>

namespace v5 {
namespace {
const J &direct_record(const J &standalone) {
  return standalone.isMember("shared_direct") ? standalone["shared_direct"] : standalone;
}

bool sha256_field(const J &field) {
  if (!field.isString())
    return false;
  const auto value = field.asString();
  return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == value.npos;
}

void check_program_receipts(const Path &evidence, const std::string &id,
                            const J &standalone, const J &ordinary, const J &direct,
                            const std::string &test_phase, const std::string &program) {
  const auto tested = load(evidence / (test_phase + "-programs.json"));
  const auto emitted = load(evidence / "integration-programs.json");
  const auto parents = tested["input_checkpoints"].getMemberNames();
  const auto extraction_phase = "extract-" + test_phase.substr(5);
  check(tested["schema"] == "unllm.tested-programs/1" && tested["phase"] == test_phase &&
            emitted["schema"] == "unllm.tested-programs/1" && emitted["phase"] == "integration" &&
            parents == Strings{extraction_phase, "inventory"} &&
            sha256_field(tested["config_sha256"]) && tested["config_sha256"] == emitted["config_sha256"] &&
            tested["checked_outputs"]["standalone.json"] == sha(dump(object({{id, standalone}}))) &&
            tested["program_sha256"][program] == direct["binary_sha256"] &&
            emitted["checked_outputs"]["integration.json"] == digest(evidence / "integration.json") &&
            sha256_field(ordinary["staged"]["binary_sha256"]) &&
            emitted["program_sha256"][id + "/staged/program"] == ordinary["staged"]["binary_sha256"],
        "Shared API compiled program evidence differs: " + id);
  const auto checkpoints = load(evidence / "acquisition.json")["checkpoints"];
  for (const auto &parent : parents) {
    const auto found = std::find_if(checkpoints.begin(), checkpoints.end(),
        [&](const J &entry) { return entry["phase"] == parent; });
    check(found != checkpoints.end() && tested["input_checkpoints"][parent] == sha(dump(*found)),
          "Shared API test input checkpoint differs: " + parent);
  }
}
} // namespace

bool reviewed_pilot_api(const J &source) {
  const auto &jobs = source["jobs"];
  return source["approval"] == "local-pilot" &&
         std::any_of(jobs.begin(), jobs.end(), [](const J &job) { return job["route"] == "api"; });
}

J pilot_api_join(const Path &bundle, const J &row, const J &standalone) {
  const auto id = row["id"].asString();
  const auto &direct = direct_record(standalone);
  const auto binding = file_binding_identity(row, bundle);
  check(row["effect"] == id && row["from"] == "strings" && row["args"] == array() &&
            (direct["schema"] == "unllm.sequence-direct/1" || direct["schema"] == "unllm.pilot-api-direct/1") &&
            direct["observed"].isArray() && !direct["observed"].empty() &&
            direct["observed"] == direct["expected"] && direct["fresh_processes"] == 2 &&
            direct["callable"] == row["call"] && direct["implementation_sha256"] == binding["header_sha256"] &&
            sha256_field(direct["probe_sha256"]) && sha256_field(direct["client_sha256"]) &&
            sha256_field(direct["binary_sha256"]),
        "Missing or inconsistent shared API direct evidence: " + id);
  return object({{"schema", shared_pilot_api}, {"binding", binding["key"]},
                 {"binding_sha256", binding["binding_sha256"]}, {"header_sha256", binding["header_sha256"]},
                 {"standalone_sha256", sha(dump(standalone))}});
}

J apply_pilot_api_evidence(J contract, const Path &package, const J &row) {
  const auto evidence = package / "evidence";
  const auto id = row["id"].asString();
  const auto standalone = load(evidence / "standalone.json")[id];
  const auto ordinary = load(evidence / "integration.json")[id];
  const auto &direct = direct_record(standalone);
  const auto joined = pilot_api_join(package / "bundle", row, standalone);
  const auto registry = load(package / "sources.json");
  const auto &source_id = contract["source"]["id"];
  const auto source = std::find_if(registry["sources"].begin(), registry["sources"].end(),
      [&](const J &entry) { return entry["id"] == source_id; });
  const auto &bricks = ordinary["staged"]["bricks"];
  check(source != registry["sources"].end() && reviewed_pilot_api(*source) &&
            contract["source"]["revision"] == (*source)["revision"] &&
            contract["source"]["archive_sha256"] == (*source)["sha256"] &&
            contract["source"]["implementation_sha256"] == joined["header_sha256"] &&
            contract["interface"]["callable"] == row["call"] &&
            contract["interface"]["structural_input"] == row["from"] &&
            contract["interface"]["structural_output"] == row["to"] &&
            direct["inventory_sha256"] == digest(evidence / "inputs.json") &&
            joined == ordinary["shared_api"] &&
            ordinary["baseline"]["result"] == "no complete program" &&
            ordinary["removed"]["result"] == "no complete program" &&
            ordinary["removed"]["gaps"]["r"].asString().find(id) != std::string::npos &&
            ordinary["staged"]["result"] == "passed" &&
            ordinary["staged"]["probes"].isArray() && !ordinary["staged"]["probes"].empty() &&
            std::find(bricks.begin(), bricks.end(), row["brick"]) != bricks.end(),
        "Missing or inconsistent shared API qualification: " + id);

  if (id == api) {
    contract = apply_legacy_pilot_api_evidence(contract, package, row);
    check_program_receipts(evidence, id, standalone, ordinary, direct, "test-api", id + "/direct");
  } else {
    check(id == "line_xxh32", "Missing reviewed pilot API probe profile: " + id);
    check_xxhash_pilot_evidence(package, *source, direct, standalone, ordinary);
    check_program_receipts(evidence, id, standalone, ordinary, direct, "test-xxhash", "client");
    contract["qualification"]["scope"] =
        "Frozen XXH32 direct client, seed and embedded-NUL mutation controls, and ordinary file trials with exact removal.";
  }
  contract["fingerprint"] = object({
      {"suite_sha256", direct["probe_sha256"]},
      {"observations_sha256", sha(dump(object({{"direct", direct["observed"]},
          {"ordinary", ordinary["staged"]["probes"]}, {"additional_sequence", ordinary["sequence"]}})))},
      {"scope", "Shared direct and ordinary pilot observations on the recorded Linux toolchain"}});
  return contract;
}
} // namespace v5
