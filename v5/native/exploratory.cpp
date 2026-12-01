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
  J comparison, live, detached;
  std::map<ApiKey, J> known;
};

Inventory load_inventory(const Path &catalog, const std::string &pin, const J &ref) {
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
      {"detached_review_rows_scanned",detached.size()}}),live,array(),{}};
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

J shortlist(J packet, const Inventory &inventory, const J &policy) {
  J calls;
  check(packet.removeMember("scanned_callables", &calls) && calls.isArray(), "Missing exploratory declaration inventory");
  std::set<ApiKey> unique;
  std::map<std::pair<std::string,std::string>, Family> groups;
  auto duplicate_rows = array();
  for (const auto &row : calls) {
    const auto key = api_key(packet,row);
    if (!unique.insert(key).second)
      continue;
    if (inventory.known.contains(key)) {
      duplicate_rows.append(row);
      continue;
    }
    const auto member = row["member"].asString(), owner = row["owner"].asString();
    auto &group = groups.try_emplace(std::make_pair(member,owner), Family{member,owner,{}}).first->second;
    group.names.try_emplace(row["symbol"].asString(),row);
  }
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
  const auto lead_limit = std::min<std::size_t>(ranked.size(),policy["families_per_source"].asUInt());
  for (std::size_t i = 0; i < lead_limit; ++i) {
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
  for (auto &family : families)
    for (auto &row : family["samples"])
      row = witnesses[index++];
  packet["families"] = std::move(families);
  packet["duplicates"] = duplicate_evidence(inventory,packet,duplicate_rows);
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

J source_result(const DiscoveryModule &module, const Inventory &inventory, const J &policy, const J &frozen) {
  auto packet = frozen.isNull() ? shortlist(scan_public_callables(module),inventory,policy) : frozen;
  if (!frozen.isNull())
    verify_public_callable_source(module,packet);
  const auto &counts = std::as_const(packet)["counts"];
  check(counts["multi_callable_families"].isUInt() && counts["callable_sites"].isUInt() &&
            counts["discovered_families"].isUInt() && counts["distinct_symbol_signatures"].isUInt() &&
            counts["redeclaration_sites"].isUInt() && counts["exact_live_api_duplicates"].isUInt() &&
            counts["callable_sites"].asUInt() <= packet["coverage"]["ranked_declaration_inventory"].asUInt() &&
            counts["redeclaration_sites"].asUInt() + counts["distinct_symbol_signatures"].asUInt() == counts["callable_sites"].asUInt() &&
            counts["multi_callable_families"].asUInt() <= counts["discovered_families"].asUInt() &&
            packet["duplicates"].isArray() && packet["duplicates"].size() == counts["exact_live_api_duplicates"].asUInt() &&
            packet["families"].isArray() && packet["families"].size() ==
                std::min(counts["multi_callable_families"].asUInt(),policy["families_per_source"].asUInt()),
        "Exploratory source inventory or family budget differs");
  auto sites = array(), duplicates = array(), families = array(), docs = array();
  for (const auto &duplicate : packet["duplicates"]) {
    duplicates.append(duplicate["declaration"]);
    sites.append(duplicate["declaration"]);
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

J exploratory_batch(const J &registry, const Path &catalog, const std::string &pin, const J &frozen) {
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
  const auto inventory = load_inventory(catalog,pin,ref);
  auto reports = array();
  unsigned leads = 0, exact = 0, sites = 0, discovered = 0;
  for (const auto &name : modules.getMemberNames()) {
    const auto entry = registered_module(registry,name);
    const auto previous = frozen.isNull() ? J() : frozen["sources"][reports.size()];
    check(frozen.isNull() || previous.isObject(), "Missing frozen exploratory source evidence");
    auto packet = source_result(entry,inventory,policy,previous);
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
          {"exact_live_api_duplicates",exact},{"family_leads",leads},{"eligible_for_qualification",0},
          {"staged",0},{"new_distinct_capabilities",0}})},
      {"inputs",object({{"gap",false},{"user_search_terms",0},{"user_symbols",0},
          {"per_candidate_registry_edits",0},{"preselected_inputs",array({"registered declaration scopes",
              "live catalog","detached review","shared budgets"})}})},
      {"candidate_executions",0}});
  check(frozen.isNull() || dump(frozen) == dump(result), "Frozen exploratory nomination differs from reviewed evidence");
  return result;
}
} // namespace v5
