#include "exploratory.hpp"
#include "declaration_rank.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "upstream_documentation.hpp"
#include <algorithm>
#include <cctype>
#include <tuple>
#include <utility>

namespace v5 {
namespace {
constexpr auto schema = "brick-miner.exploratory-declarations/1";
constexpr auto dispatch_schema = "brick-miner.exploratory-api-replay/1";

J pinned(const Path &root, const std::string &member, const J &pin) {
  const auto file = project_file(root, member);
  check(pin.isString() && fs::is_regular_file(file) && fs::file_size(file) <= 16 * 1024 * 1024,
        "Invalid exploratory inventory reference: " + member);
  const auto raw = bytes(file);
  check(sha(raw) == pin.asString(), "Exploratory inventory pin mismatch: " + member);
  return parse(raw);
}

using ApiKey = std::tuple<std::string,std::string,std::string,std::string>;
struct Inventory {
  J comparison, live, detached, limits;
  std::map<ApiKey, J> known;
};

Inventory load_inventory(const Path &catalog, const std::string &pin, const J &ref, bool dispatch) {
  const auto manifest = pinned(catalog, "manifest.json", pin);
  const auto &pins = manifest["files"];
  constexpr auto raw = "bundle/providers/contracts.json", contracts_path = "contracts.json";
  const auto live = pinned(catalog, raw, pins[raw])["providers"];
  const auto contracts = pinned(catalog, contracts_path, pins[contracts_path]);
  const auto review = pinned(runs, ref["path"].asString(), ref["sha256"]);
  const auto &detached = review["active_bindings"];
  check(manifest["schema"] == "unllm.staged-acquisition/1" && live.isArray() && contracts.isArray() &&
            review["schema"] == "unllm.h1b-active-binding-reconciliation/1" && detached.isArray(),
        "Unknown exploratory comparison inventory");
  Inventory result{object({{"live_manifest_sha256",pin},{"live_raw_sha256",pins[raw]},
      {"live_contracts_sha256",pins[contracts_path]},{"live_rows_scanned",live.size()},
      {"detached_review",ref},{"detached_review_parent",review["catalog_sha256"]},
      {"detached_review_rows_scanned",detached.size()}}),live,array(),{},{}};
  if (dispatch) {
    result.limits = pinned(catalog, "sources.json", pins["sources.json"])["queue_policy"]["limits"];
    result.comparison["budget_registry_sha256"] = pins["sources.json"];
  }
  for (const auto &row : detached) {
    const auto &state = row["disposition"];
    if (state == "detached-current-parent" || state == "isolated-stage")
      result.detached.append(row["binding"]);
  }
  result.comparison["detached_with_stage_evidence"] = result.detached.size();
  for (const auto &contract : contracts) {
    const auto &source = contract["source"], &iface = contract["interface"];
    if (contract["qualification"]["level"] != "ordinary-emission-tested" ||
        !source["archive_sha256"].isString())
      continue;
    for (const auto &citation : contract["claims"]["upstream_usage"]["evidence"]) {
      const auto name = citation.asString();
      if (!name.ends_with(".json") || !pins[name].isString())
        continue;
      const auto proof = pinned(catalog, name, pins[name]);
      const auto &call = proof["discovery"];
      if (!call["symbol"].isString() || !call["signature"].isString() ||
          proof["source_id"] != source["id"] || proof["archive_sha256"] != source["archive_sha256"] ||
          !source["implementation_sha256"].isString() || proof["adapter_sha256"] != source["implementation_sha256"])
        continue;
      auto row = select_binding(live, contract["capability_id"].asString(), contract["provider_id"].asString(),
                               iface["structural_input"].asString(), iface["structural_output"].asString());
      const auto identity = file_binding_identity(row, catalog / "bundle");
      check(identity["header_sha256"] == source["implementation_sha256"] && row["call"] == iface["callable"],
            "Exploratory duplicate witness differs from the catalog implementation");
      const auto key = std::make_tuple(source["id"].asString(),source["archive_sha256"].asString(),
                                       call["symbol"].asString(), call["signature"].asString());
      if (!result.known.contains(key))
        result.known[key] = array();
      result.known[key].append(object({{"binding_id",row["id"]},{"logical_id",identity["logical_id"]},
          {"contract_sha256",sha(dump(contract))},{"upstream_witness",object({{"path",name},{"sha256",pins[name]}})}}));
    }
  }
  return result;
}

std::string spelling(std::string_view word) {
  std::string result;
  for (const unsigned char c : word)
    if (std::isalnum(c))
      result.push_back(static_cast<char>(std::tolower(c)));
  return result;
}

J lexical_comparison(const Inventory &inventory, const J &family, const J &samples) {
  std::set<std::string> names{spelling(Path(family["member"].asString()).stem().string())};
  if (!family["owner"].asString().empty())
    names.insert(spelling(family["owner"].asString()));
  for (const auto &row : samples) {
    const auto name = spelling(row["name"].asString());
    if (name.size() >= 4)
      names.insert(name);
  }
  auto matches = [&](const J &rows, bool detached) {
    auto hits = array();
    for (const auto &row : rows) {
      const auto &key = detached ? row["key"]["binding_id"] : row["id"];
      const auto call = row["call"].asString(), effect = row["effect"].asString();
      const auto sep = call.rfind("::");
      if (names.contains(spelling(key.asString())) || names.contains(spelling(effect)) ||
          names.contains(spelling(sep == call.npos ? call : call.substr(sep + 2))))
        hits.append(key);
    }
    return hits;
  };
  return object({{"scope","Normalized identifier equality only; no behavioral equivalence inferred."},
      {"live_identifiers",matches(inventory.live,false)},{"detached_identifiers",matches(inventory.detached,true)}});
}

ApiKey api_key(const J &packet, const J &row) {
  const auto &source = packet["source"];
  return {source["source_id"].asString(),source["package"]["sha256"].asString(),
          row["symbol"].asString(),row["signature"].asString()};
}

J reviewed_grant(const J &registry, const DiscoveryModule &module, const Inventory &inventory) {
  // Only the exact-header route has a local replay rule backed by the original pilot.
  if (module.registration["declaration_scope"] != "signed-public-header")
    return {};
  const J *approved = nullptr;
  for (const auto &source : registry["sources"])
    if (source["id"] == module.source["id"])
      approved = &source;
  if (!approved || !reviewed_pilot_api(*approved))
    return {};
  const auto &source = *approved;
  const auto &jobs = source["jobs"];
  check(jobs.isArray() && jobs.size() == 1 && jobs[0]["route"] == "api" &&
            source["symbols"].isArray() && source["symbols"].size() == 1 &&
            source["adapter_sha256"].isString() && source["method"] == "signed-local-package" &&
            !source["approval_reference"].asString().empty(), "Exploratory replay lacks one exact API approval");
  const auto limits = registry["queue_policy"]["limits"];
  check(limits.isObject() && limits == inventory.limits && limits["workers"] == 1 && limits["download_bytes"] == 0,
        "Exploratory replay budget differs from the pinned comparison catalog");

  const auto annotations = load(v5_root() / "fixtures/annotations.json");
  J annotation;
  for (const auto &row : annotations)
    if (row["source_id"] == source["id"] && row["source_job"] == jobs[0]["selector"]) {
      check(annotation.isNull(), "Exploratory replay matches more than one approved operation");
      annotation = row;
    }
  check(annotation["id"].isString() && annotation["binding"].isObject(), "Missing exploratory replay operation");
  const auto operation = annotation["id"].asString();
  const auto &tests = source["tests"];
  const auto original_inputs_path = project_file(root, "contracts/inputs.json");
  const auto original_inputs = load(original_inputs_path);
  check(tests["oracle_sha256"] == original_inputs["tasks_sha256"] &&
            tests["client_sha256"] == original_inputs["client_sha256"],
        "Exploratory replay oracle or client differs from the original pilot pins");
  const auto reference = tests["oracle"].asString();
  const auto fragment = reference.find('#');
  check(fragment != reference.npos && reference.substr(fragment + 1) == operation,
        "Exploratory replay oracle names a different operation");
  const auto oracle = pinned(root, reference.substr(0,fragment), tests["oracle_sha256"])[operation];
  const auto client = project_file(root, tests["client"].asString());
  check(tests["client_sha256"] == digest(client) && oracle["symbol"] == source["symbols"][0] &&
            oracle["to"] == annotation["binding"]["to"] && oracle["packages"] == source["pkg_config"] &&
            oracle["cases"].isArray() && !oracle["cases"].empty(), "Exploratory replay oracle or client differs from approval");

  const auto policy = pinned(runs, module.registration["policy"]["path"].asString(),
      module.registration["policy"]["sha256"]);
  const auto &header = policy["public_header"];
  const auto historical_path = project_file(root, "evidence/pilot/run-1.json");
  const auto historical = load(historical_path);
  const auto &proof = historical["provenance"][operation];
  check(historical["header_sha256"][operation] == source["adapter_sha256"] &&
            proof["archive_sha256"] == source["sha256"] && proof["symbol"] == oracle["symbol"] &&
            proof["signature"].isString() && !proof["signature"].asString().empty() &&
            proof["files"][Path(header["member"].asString()).filename().string()] == header["sha256"],
        "Exploratory replay scope differs from the original signed API pilot");

  return object({{"schema",dispatch_schema},{"source",source["id"]},{"source_sha256",compact_hash(source)},
      {"package_sha256",source["sha256"]},{"revision",source["revision"]},{"job",jobs[0]},
      {"operation",operation},{"binding",annotation["binding"]},{"adapter_sha256",source["adapter_sha256"]},
      {"symbol",proof["symbol"]},{"signature",proof["signature"]},{"member",header["member"]},
      {"member_sha256",header["sha256"]},{"signer",policy["signer"]},{"tests",tests},
      {"original_pilot_sha256",digest(historical_path)},{"original_inputs_sha256",digest(original_inputs_path)},
      {"budget",limits},{"budget_sha256",compact_hash(limits)}});
}

bool matches_grant(const J &row, const J &grant) {
  return !grant.isNull() && row["kind"] == "Function" && row["owner"] == "" &&
      row["symbol"] == grant["symbol"] && row["signature"] == grant["signature"] &&
      row["member"] == grant["member"] && row["member_sha256"] == grant["member_sha256"];
}

J replay_record(const Inventory &inventory, const J &packet, const J &row, const J &grant) {
  const auto line = row["source_line"].asString(), symbol = grant["symbol"].asString();
  const auto column = row["column"].asUInt();
  check(matches_grant(row,grant) && packet["source"]["package"]["sha256"] == grant["package_sha256"] &&
            packet["source"]["source_id"] == grant["source"] && !inventory.known.contains(api_key(packet,row)) &&
            column > 0 && column <= line.size() && line.compare(column - 1, symbol.size(), symbol) == 0,
        "Exploratory replay declaration is outside the pinned API scope");
  const bool collision = std::any_of(inventory.live.begin(), inventory.live.end(),
      [&](const J &binding) { return binding["id"] == grant["operation"]; });
  check(!collision, "Exploratory replay conflicts with an existing unverified binding identity");
  return object({{"declaration",row},{"approval",grant},{"state","ready"},
      {"comparison_manifest_sha256",inventory.comparison["live_manifest_sha256"]},
      {"scope","Previously approved standalone pilot replay"}});
}

J duplicate_evidence(const Inventory &inventory, const J &packet, const J &rows) {
  auto results = array();
  std::set<ApiKey> keys;
  for (const auto &row : rows) {
    const auto key = api_key(packet,row);
    const auto known = inventory.known.find(key);
    check(known != inventory.known.end() && keys.insert(key).second,
          "Exploratory duplicate lacks an exact live API witness");
    results.append(object({{"declaration",row},{"live_bindings",known->second},
        {"scope","Same source revision and upstream callable signature; no equivalence asserted for other family members."}}));
  }
  return results;
}

struct Family {
  std::string member, owner;
  std::map<std::string,J> names;
};

std::size_t cohort_end(std::size_t total, unsigned limit, unsigned number) {
  return std::min(total,std::size_t(limit) * number);
}

J shortlist(J packet, const Inventory &inventory, const J &policy, const J &grant, bool dispatch,
            unsigned cohort) {
  J calls;
  check(packet.removeMember("scanned_callables", &calls) && calls.isArray(), "Missing exploratory declaration inventory");
  std::set<ApiKey> unique;
  std::map<std::pair<std::string,std::string>, Family> groups;
  auto duplicate_rows = array(), replay_rows = array();
  bool reviewed_declaration = false;
  for (const auto &row : calls) {
    const auto key = api_key(packet,row);
    if (!unique.insert(key).second)
      continue;
    const bool approved = matches_grant(row,grant);
    reviewed_declaration |= approved;
    if (inventory.known.contains(key)) {
      duplicate_rows.append(row);
      continue;
    }
    if (approved) {
      if (cohort <= 1)
        replay_rows.append(row);
      continue;
    }
    const auto member = row["member"].asString(), owner = row["owner"].asString();
    auto &group = groups.try_emplace(std::make_pair(member,owner), Family{member,owner,{}}).first->second;
    group.names.try_emplace(row["symbol"].asString(),row);
  }
  check(grant.isNull() || reviewed_declaration, "Approved API declaration absent from full exploratory scan");
  std::vector<const Family *> ranked;
  for (const auto &[key, family] : groups)
    if (family.names.size() >= 2)
      ranked.push_back(&family);
  std::sort(ranked.begin(), ranked.end(), [](const auto *a, const auto *b) {
    return std::tuple(a->names.size(),a->member,a->owner) < std::tuple(b->names.size(),b->member,b->owner);
  });
  packet["counts"] = object({{"callable_sites",calls.size()},{"distinct_symbol_signatures",Json::UInt(unique.size())},
      {"redeclaration_sites",Json::UInt(calls.size() - unique.size())},{"discovered_families",Json::UInt(groups.size())},
      {"multi_callable_families",Json::UInt(ranked.size())},{"exact_live_api_duplicates",duplicate_rows.size()}});
  auto families = array(), samples = duplicate_rows;
  for (const auto &row : replay_rows)
    samples.append(row);
  const auto limit = policy["families_per_source"].asUInt();
  const auto start = cohort ? cohort_end(ranked.size(),limit,cohort - 1) : 0;
  const auto end = cohort_end(ranked.size(),limit,std::max(cohort,1u));
  for (auto i = start; i < end; ++i) {
    const auto &group = *ranked[i];
    auto selected = array();
    for (const auto &[name, row] : group.names) {
      if (selected.size() == policy["sites_per_family"].asUInt())
        break;
      selected.append(row);
      samples.append(row);
    }
    families.append(object({{"member",group.member},{"owner",group.owner},
        {"distinct_callable_names",Json::UInt(group.names.size())},{"samples",selected}}));
  }
  const auto witnesses = declaration_sites(packet,samples);
  Json::ArrayIndex index = 0;
  for (auto &row : duplicate_rows)
    row = witnesses[index++];
  if (dispatch) {
    auto replays = array();
    for (auto &row : replay_rows)
      replays.append(replay_record(inventory,packet,witnesses[index++],grant));
    packet["approved_replays"] = std::move(replays);
  }
  for (auto &family : families)
    for (auto &row : family["samples"])
      row = witnesses[index++];
  packet["families"] = std::move(families);
  packet["duplicates"] = duplicate_evidence(inventory,packet,duplicate_rows);
  if (cohort)
    packet["cohort_range"] = object({{"first",Json::UInt64(start)},{"past_last",Json::UInt64(end)},
        {"remaining",Json::UInt64(ranked.size() - end)}});
  return packet;
}

J enrich_family(const Inventory &inventory, const J &packet, const J &family) {
  const auto &rows = family["samples"], &source = packet["source"];
  auto result = family;
  result["id"] = compact_hash(array({source["source_id"], source["package"]["sha256"],family["member"],family["owner"]}));
  result["state"] = "pending_review";
  result["comparison"] = lexical_comparison(inventory,family,rows);
  result["qualification"] = object({{"authorized",false},{"oracle","unverified"},
      {"reason","No family-scoped adapter, independent oracle and execution grant are pinned to these declarations."}});
  return result;
}

J source_result(const DiscoveryModule &module, const Inventory &inventory, const J &policy,
                const J &grant, bool dispatch, const J &frozen, const J &snapshot, unsigned cohort) {
  auto packet = frozen.isNull()
      ? shortlist(snapshot.isNull() ? scan_public_callables(module) : snapshot,inventory,policy,grant,dispatch,cohort)
      : frozen;
  if (!frozen.isNull())
    verify_public_callable_source(module,packet);
  const auto &counts = std::as_const(packet)["counts"];
  const auto total = counts["multi_callable_families"].asUInt(), limit = policy["families_per_source"].asUInt();
  const auto start = cohort ? cohort_end(total,limit,cohort - 1) : 0;
  const auto end = cohort_end(total,limit,std::max(cohort,1u));
  check(counts["multi_callable_families"].isUInt() && counts["callable_sites"].isUInt() &&
            counts["discovered_families"].isUInt() && counts["distinct_symbol_signatures"].isUInt() &&
            counts["redeclaration_sites"].isUInt() && counts["exact_live_api_duplicates"].isUInt() &&
            counts["callable_sites"].asUInt() <= packet["coverage"]["ranked_declaration_inventory"].asUInt() &&
            counts["redeclaration_sites"].asUInt() + counts["distinct_symbol_signatures"].asUInt() == counts["callable_sites"].asUInt() &&
            counts["multi_callable_families"].asUInt() <= counts["discovered_families"].asUInt() &&
            packet["duplicates"].isArray() && packet["duplicates"].size() == counts["exact_live_api_duplicates"].asUInt() &&
            packet["families"].isArray() && packet["families"].size() == end - start,
        "Exploratory source inventory or family budget differs");
  auto sites = array(), duplicates = array(), families = array(), docs = array();
  for (const auto &duplicate : packet["duplicates"]) {
    duplicates.append(duplicate["declaration"]);
    sites.append(duplicate["declaration"]);
  }
  if (dispatch) {
    const auto &replays = std::as_const(packet)["approved_replays"];
    const bool already_covered = std::any_of(duplicates.begin(), duplicates.end(),
        [&](const J &row) { return matches_grant(row, grant); });
    check(replays.isArray() && replays.size() == (cohort <= 1 && !grant.isNull() && !already_covered ? 1u : 0u),
          "Exploratory replay list differs from matched declaration scope");
    for (const auto &replay : replays) {
      check(dump(replay) == dump(replay_record(inventory,packet,replay["declaration"],grant)),
            "Exploratory replay approval, oracle or budget changed");
      sites.append(replay["declaration"]);
    }
  }
  std::set<std::pair<std::string,std::string>> scopes;
  for (const auto &family : packet["families"]) {
    auto group = object({{"member",family["member"]},{"owner",family["owner"]},
        {"distinct_callable_names",family["distinct_callable_names"]},{"samples",family["samples"]}});
    check(scopes.emplace(family["member"].asString(),family["owner"].asString()).second &&
              family["distinct_callable_names"].isUInt() && family["distinct_callable_names"].asUInt() >= 2 &&
              group["samples"].isArray() && group["samples"].size() ==
                 std::min(family["distinct_callable_names"].asUInt(),policy["sites_per_family"].asUInt()),
          "Exploratory callable family differs from its group or sample budget");
    std::set<std::string> names;
    for (const auto &row : group["samples"]) {
      check(row["member"] == group["member"] && row["owner"] == group["owner"] &&
                names.insert(row["symbol"].asString()).second && !inventory.known.contains(api_key(packet,row)),
            "Exploratory callable crossed its family or is already known");
      sites.append(row);
      docs.append(row);
    }
    families.append(enrich_family(inventory,packet,group));
  }
  if (!frozen.isNull())
    check(dump(declaration_sites(packet,sites)) == dump(sites) &&
              dump(duplicate_evidence(inventory,packet,duplicates)) == dump(packet["duplicates"]),
          "Exploratory evidence differs from its package or comparison inventory");
  packet["families"] = std::move(families);
  if (packet["source"].isMember("public_headers") && !docs.empty())
    packet["upstream_documentation"] = packaged_callable_documentation(packet["source"]["package"]["path"].asString(),
        packet["source"]["package"]["sha256"],docs);
  return packet;
}
} // namespace

J exploratory_batch(const J &registry, const Path &catalog, const std::string &pin, const J &frozen,
                    const J &cohort) {
  check_corpus(catalog);
  const auto &policy = registry["exploratory_policy"], &modules = registry["discovery_modules"];
  const auto &ref = policy["detached_review"];
  check(policy.isObject() && policy.size() == 5 && policy["schema"] == schema &&
            policy["max_sources"].isUInt() && policy["max_sources"].asUInt() <= 3 &&
            modules.isObject() && !modules.empty() && modules.size() <= policy["max_sources"].asUInt() &&
            policy["families_per_source"].isUInt() && policy["families_per_source"].asUInt() >= 1 &&
            policy["families_per_source"].asUInt() <= 4 && policy["sites_per_family"].isUInt() &&
            policy["sites_per_family"].asUInt() >= 2 && policy["sites_per_family"].asUInt() <= 4 &&
            ref.isObject() && ref.size() == 2 && ref["path"].isString() && ref["sha256"].isString(),
        "Invalid exploratory budget or registry");
  if (!frozen.isNull())
    check(frozen["policy_sha256"] == compact_hash(policy) && frozen["sources"].isArray() &&
              frozen["sources"].size() == modules.size(), "Frozen exploratory policy or source set changed");
  const bool dispatch = frozen.isNull() || frozen.isMember("dispatch_schema");
  const auto &window = frozen.isNull() ? cohort : frozen["cohort"];
  const auto number = window.isNull() ? 0u : window["number"].asUInt();
  check(window.isNull() || (number > 0 && window["source_checkpoints"].isArray() &&
                            window["source_checkpoints"].size() == modules.size()),
        "Invalid exploratory cohort checkpoint set");
  const auto inventory = load_inventory(catalog,pin,ref,dispatch);
  std::vector<std::pair<DiscoveryModule, J>> sources;
  for (const auto &name : modules.getMemberNames()) {
    auto entry = registered_module(registry,name);
    auto grant = dispatch ? reviewed_grant(registry,entry,inventory) : J();
    sources.emplace_back(std::move(entry),std::move(grant));
  }
  auto reports = array();
  unsigned leads = 0, exact = 0, sites = 0, discovered = 0, eligible = 0, seen = 0, remaining = 0;
  for (const auto &[entry, grant] : sources) {
    const auto previous = frozen.isNull() ? J() : frozen["sources"][reports.size()];
    check(frozen.isNull() || previous.isObject(), "Missing frozen exploratory source evidence");
    J snapshot;
    if (number) {
      const auto &checkpoint = window["source_checkpoints"][reports.size()];
      const auto saved = pinned(runs,checkpoint["path"].asString(),checkpoint["sha256"]);
      check(saved["schema"] == "brick-miner.exploratory-source-checkpoint/1" &&
            saved["scope_sha256"] == window["scope_sha256"] &&
            saved["packet_sha256"] == sha(dump(saved["packet"],false)),
            "Exploratory source checkpoint crossed its survey scope");
      snapshot = saved["packet"];
      verify_public_callable_source(entry,snapshot);
    }
    auto packet = source_result(entry,inventory,policy,grant,dispatch,number ? J() : previous,snapshot,number);
    if (number) {
      seen += packet["cohort_range"]["past_last"].asUInt();
      remaining += packet["cohort_range"]["remaining"].asUInt();
    }
    if (dispatch)
      eligible += packet["approved_replays"].size();
    leads += packet["families"].size();
    exact += packet["duplicates"].size();
    sites += packet["coverage"]["ranked_declaration_inventory"].asUInt();
    discovered += packet["counts"]["discovered_families"].asUInt();
    reports.append(std::move(packet));
  }
  auto result = object({{"schema",schema},{"stream","exploratory"},{"policy",policy},
      {"policy_sha256",compact_hash(policy)},{"comparison",inventory.comparison},{"sources",reports},
      {"selection_rule","Group public callables by packaged header and class owner. Skip identical witnessed live APIs. "
                        "Sample smallest groups with two or more names, then sort by header and owner."},
      {"counts",object({{"source_scans",reports.size()},{"declaration_sites",sites},{"discovered_families",discovered},
          {"exact_live_api_duplicates",exact},{"family_leads",leads},{"eligible_for_qualification",eligible},
          {"staged",0},{"new_distinct_capabilities",0}})},
      {"inputs",object({{"gap",false},{"user_search_terms",0},{"user_symbols",0},
          {"per_candidate_registry_edits",0},{"preselected_inputs",array({"registered declaration scopes",
              "live catalog","detached review","shared budgets"})}})},
      {"candidate_executions",0}});
  if (dispatch)
    result["dispatch_schema"] = dispatch_schema;
  if (number) {
    result["cohort"] = object({{"number",number},{"scope_sha256",window["scope_sha256"]},
        {"source_checkpoints",window["source_checkpoints"]},{"seen_families",seen},{"remaining_families",remaining},
        {"state",remaining ? "ready_for_next" : "exhausted"}});
    result["counts"]["source_scans"] = number == 1 ? reports.size() : 0;
  }
  check(eligible <= 1, "Exploratory replay exceeds the one-operation pilot budget");
  check(frozen.isNull() || dump(frozen) == dump(result), "Frozen exploratory nomination differs from reviewed evidence");
  return result;
}

J exploratory_replay(const J &batch) {
  const auto &exploration = batch["nomination"]["exploratory"];
  if (!exploration.isMember("dispatch_schema"))
    return {};
  J selected;
  for (const auto &source : exploration["sources"])
    for (const auto &replay : source["approved_replays"]) {
      check(selected.isNull(), "More than one exploratory replay in scope");
      selected = replay;
    }
  return selected;
}
} // namespace v5
