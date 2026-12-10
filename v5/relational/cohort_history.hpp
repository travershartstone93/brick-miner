#pragma once

#include "common.hpp"
#include <cctype>

namespace miner::cohort {
inline constexpr auto schema = "unllm.relational-cohort-history/1";

inline J read(const J &pin, std::uintmax_t limit = 32 * 1024 * 1024) {
  const Path path = pin["path"].asString();
  check(path.is_absolute() && fs::is_regular_file(path) && fs::canonical(path) == path &&
            fs::file_size(path) <= limit,
        "Missing, noncanonical or oversized cohort receipt: " + path.string());
  const auto text = bytes(path);
  check(sha(text) == pin["sha256"].asString(), "Changed cohort receipt: " + path.string());
  return parse(text);
}

inline std::string factory_key(const J &source, const J &declaration) {
  return dump(array({source["package"], source["version"], source["signer"], source["archive"]["sha256"],
                     declaration["member"], declaration["member_sha256"], declaration["line"],
                     declaration["symbol"]}), false);
}

inline std::string contract_key(const J &candidate) {
  return dump(array({factory_key(candidate["source"], candidate["declaration"]),
                     candidate["source_claim"]["signature"], candidate["standard_program"]["effects"]}), false);
}

inline std::string standard_key(const J &program) {
  return dump(array({program["standard_anchor"], program["signature"], program["effects"]}), false);
}

inline std::string wire_key(const J &signature) {
  const auto typed = [](const J &value) {
    auto type = value["type"].asString();
    for (char &c : type)
      c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return array({value["role"], type});
  };
  auto args = array();
  for (const auto &arg : signature["arguments"]) args.append(typed(arg));
  return dump(array({signature["kind"],args,typed(signature["result"])}),false);
}

struct History {
  J inputs = array(), catalogs = array(), counts = object();
  std::map<std::string, J> exact, factories, families, qualified_contracts;

  bool enabled() const { return !inputs.empty(); }

  void add(const J &input, const J &policy) {
    const auto spec = read(input, 1024 * 1024);
    check(spec["schema"] == schema && spec["additional_preflights"].isArray() &&
              spec["additional_preflights"].size() <= 8 && spec["attempt_receipts"].isArray() &&
              spec["attempt_receipts"].size() <= 8, "Unsupported relational cohort history");
    const auto ledger = read(spec["novelty_ledger"]);
    check(ledger["schema"] == "unllm.enrolled-semantic-novelty-ledger/1" &&
              ledger["target_executions_in_reference_audit"] == 0 && ledger["rows"].isArray() &&
              ledger["rows"].size() <= 2500, "Invalid cohort novelty ledger");
    auto incoming = object();
    std::set<std::string> qualified;
    for (const auto &entry : ledger["input_pins"]) {
      const auto role = entry["role"].asString();
      const auto &pin = entry["input"];
      if (role == "incoming_enrolled_batch") {
        check(incoming.empty(), "Repeated incoming cohort in novelty ledger");
        incoming = pin;
      }
      if (role != "live_comparator" && role != "staged_baseline") continue;
      bool declared = pin == policy["qualification_baseline"];
      for (const auto &comparison : policy["comparison_catalogs"])
        declared |= role == "live_comparator" && dump(pin, false) == dump(comparison, false);
      check(declared, "Cohort novelty ledger crossed a reviewed catalog");
      const auto path = Path(pin["path"].asString());
      const auto manifest = read(object({{"path", (path / "manifest.json").string()}, {"sha256", pin["sha256"]}}));
      const auto bindings = read(object({{"path", (path / "qualified-bindings.json").string()},
                                        {"sha256", manifest["files"]["qualified-bindings.json"]}}));
      check(bindings["records"].isArray(), "Missing reviewed catalog binding identities");
      std::map<std::string,J> local;
      for (const auto &record : bindings["records"]) {
        const auto &binding = record["binding"];
        const auto id = binding["logical_id"].asString();
        check(!id.empty() && local.emplace(id,binding).second, "Repeated reviewed binding identity");
        qualified.insert(id);
      }
      const auto &projection = manifest["interfaces"]["standard_programs"];
      if (!projection.isNull()) {
        check(projection["version"] == "unllm.standard-program-bindings/1" &&
                  projection["records"] == "standard-programs.json", "Unknown reviewed program projection");
        const auto registry = read(object({{"path",(path/"standard-programs.json").string()},
            {"sha256",manifest["files"]["standard-programs.json"]}}));
        check(registry["schema"] == projection["version"] && registry["bindings"].isArray(),
              "Invalid reviewed program bindings");
        for (const auto &row : registry["bindings"]) {
          if (row["signature"]["schema"] != "unllm.relational-sql-signature/1") continue;
          const auto id = row["logical_id"].asString();
          const auto binding = local.find(id);
          check(binding != local.end() && binding->second["binding_sha256"] == row["binding_sha256"] &&
                    binding->second["contract_sha256"] == row["contract_sha256"] &&
                    row["standard_anchor"].isString(), "Reviewed SQL anchor crosses its qualified binding");
          qualified_contracts.try_emplace(standard_key(row),object({{"catalog",pin},{"logical_id",id}}));
        }
      }
      catalogs.append(object({{"catalog", pin}, {"role", role}, {"binding_records", bindings["records"].size()}}));
    }
    const auto roster = read(incoming["preflight"]);
    const auto launch = read(incoming["launch"], 1024 * 1024);
    const auto &jobs = roster["jobs"];
    check(roster["plan"] == launch["plan"] && roster["preflight_sha256"] == launch["preflight_sha256"] &&
              roster["parent"] == policy["qualification_baseline"] && jobs.isObject() &&
              jobs.size() == ledger["rows"].size(), "Cohort launch, roster or novelty ledger crossed");
    std::map<std::string, J> reviewed;
    for (const auto &row : ledger["rows"]) {
      const auto id = row["id"].asString();
      const auto &program = jobs[id]["standard_program"];
      check(jobs.isMember(id) && reviewed.emplace(id, row).second,
            "Novelty ledger has a missing or repeated roster identity");
      if (program["signature"]["schema"] == "unllm.relational-sql-signature/1")
        check(row["canonical_anchor"] == program["standard_anchor"] &&
                  row["goal"]["signature"] == program["signature"],
              "Novelty ledger crossed a roster contract");
    }
    for (const auto &inheritance : ledger["reviewed_inheritance"])
      check(qualified.contains(inheritance["inherited_logical_id"].asString()) &&
                reviewed.contains(inheritance["job"].asString()), "Unknown reviewed catalog identity");
    std::set<std::string> attempted, failed;
    for (const auto &ref : spec["attempt_receipts"]) {
      const auto receipt = read(ref);
      check(receipt["schema"] == "unllm.miner-runtime-mount-failure/1" &&
                receipt["proposal"] == roster["plan"] && receipt["ordinary_qualified"] == 0 &&
                receipt["staged"] == 0, "Attempt receipt crossed the frozen unqualified cohort");
      const auto batch = read(receipt["queue_batch"]);
      check(batch["proposal"] == roster["plan"]["path"] &&
                batch["proposal_sha256"] == roster["plan"]["sha256"] &&
                dump(batch["candidates"], false) == dump(jobs, false), "Attempt queue crossed its roster");
      for (const auto &attempt : receipt["attempts"]) {
        const auto job = attempt["job"].asString();
        check(jobs.isMember(job) && attempt["n"].asUInt() > 0, "Attempt receipt cites an unknown job");
        attempted.insert(job);
      }
      for (const auto &result : receipt["results"]) {
        const auto job = Path(result["path"].asString()).parent_path().filename().string();
        check(attempted.contains(job) && jobs[job]["operation"] == result["operation"] &&
                  result["candidate_executed"] == false, "Failure receipt crosses a candidate");
        failed.insert(job);
      }
    }
    index(roster, incoming["preflight"], reviewed, attempted, failed, "prior_scored_roster", policy);
    for (const auto &ref : spec["additional_preflights"])
      index(read(ref), ref, {}, {}, {}, "prior_development_roster", policy);
    inputs.append(object({{"policy",input}, {"ledger",spec["novelty_ledger"]},
                          {"roster",incoming["preflight"]},{"attempt_receipts",spec["attempt_receipts"]},
                          {"additional_preflights",spec["additional_preflights"]},
                          {"reviewed_inheritance",ledger["reviewed_inheritance"].size()}}));
  }

  J summary() const { return object({{"inputs", inputs}, {"catalogs", catalogs}, {"counts", counts}}); }

private:
  void index(const J &report, const J &pin, const std::map<std::string, J> &reviews,
             const std::set<std::string> &attempted, const std::set<std::string> &failed,
             const char *cohort, const J &policy) {
    const auto &jobs = report["jobs"];
    check(report["schema"] == "unllm.corpus-mining-preflight/1" && report["candidate_attempts"] == 0 &&
              report["parent"] == policy["qualification_baseline"] && jobs.isObject() &&
              jobs.size() == report["counts"]["eligible"].asUInt() && jobs.size() <= 2500,
          "Invalid reserved cohort preflight");
    for (const auto &job : jobs.getMemberNames()) {
      const auto &candidate = jobs[job];
      const auto &signature = candidate["source_claim"]["signature"];
      if (signature["schema"] != "unllm.relational-sql-signature/1") continue;
      const auto review = reviews.find(job);
      const auto record = object({{"job",job}, {"roster",pin}, {"cohort",cohort},
          {"signature",signature}, {"attempted",attempted.contains(job)},
          {"failed_before_candidate",failed.contains(job)},
          {"review",review == reviews.end() ? J() : review->second["finite_review"]}});
      exact.try_emplace(contract_key(candidate), record);
      const auto key = factory_key(candidate["source"], candidate["declaration"]);
      if (!factories.contains(key)) factories.emplace(key, array());
      factories.at(key).append(record);
      const auto family = candidate["semantics"]["relational_family"].asString();
      if (!families.contains(family)) families.emplace(family, array());
      families.at(family).append(record);
    }
    counts[cohort] = counts.get(cohort,0).asUInt() + jobs.size();
    counts["frozen_attempted"] = counts.get("frozen_attempted",0).asUInt() + attempted.size();
    counts["frozen_failed_before_candidate"] = counts.get("frozen_failed_before_candidate",0).asUInt() + failed.size();
  }
};

} // namespace miner::cohort
