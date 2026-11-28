#include "numeric_demand.hpp"
#include "category_discovery.hpp"
#include "database.hpp"
#include "migration_reports.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include <algorithm>
#include <chrono>
#include <iterator>

namespace v5 {
namespace {
constexpr auto approved_trial = "d957f036a1b8cff849a85b6b5818b70174fcf47a6ffef5045cc1fe34f174a272";
constexpr auto version = "unllm.numeric-demand-additive/1";
constexpr auto reader = "read_json_integer_array";
constexpr auto counter = "integer_sequence_count";
constexpr auto connector = "read_json_integer_array_input";
const std::set<std::string> additions{reader, counter};
using Rows = std::vector<Strings>;

bool seed_member(const std::string &path) {
  static const std::set<std::string> members{
      "bundle/SHA256SUMS", "bundle/catalog.json", "bundle/components.json",
      "bundle/headers/miner_integer_sequence_count.hpp",
      "bundle/headers/miner_read_json_integer_array.hpp",
      "bundle/providers/contracts.json", "bundle/reviews.json", "bundle/verification.json",
      "contracts.json", "semantic-ports.json", "evidence/numeric-demand-direct.json",
      "evidence/numeric-demand-ordinary.json"};
  return members.contains(path) || path.starts_with("evidence/numeric-demand/");
}

bool rebuilt_member(const std::string &path) {
  return path == "contracts.sqlite" || path == "coverage.json" || path == "cross-check.json" ||
         path.starts_with("packs/brickcontracts/") || path.starts_with("facts/") ||
         path.starts_with("deduced/") || category_discovery_member(path);
}

void require_views(const Path &package, const J &manifest) {
  const auto &view = manifest["interfaces"];
  const auto &files = manifest["files"];
  Strings missing;
  for (const auto *path : {qualified_records, "packs/qualified-bindings/tantivy/meta.json",
                          "packs/qualified-categories/tantivy/meta.json"})
    if (!files[path].isString() || !fs::is_regular_file(package / path))
      missing.emplace_back(path);
  check(missing.empty(), "Additive preflight missing inherited qualified views: " + join(missing, ", "));
  check(view["qualified_bindings"] == qualified_binding_interface() &&
            view["category_coverage"] == qualified_category_interface() &&
            view["category_discovery"] == category_discovery_interface(),
        "Additive preflight changed an inherited qualified view");
}

void match_prefix(const J &before, const J &after, unsigned extra, const char *label) {
  check(before.isArray() && after.isArray() && before.size() + extra == after.size() &&
            std::equal(before.begin(), before.end(), after.begin()),
        std::string("Changed inherited ") + label);
}

J read_seed(const Path &trial, const std::string &pin, const std::string &parent_pin) {
  check(pin == approved_trial, "Expected the approved H6 qualification trial");
  const auto proof = verify_numeric_demand(trial, pin);
  check(proof["parent_sha256"] == parent_pin && proof["isolated_distinct_capabilities"] == 2,
        "Qualification trial belongs to another parent");
  return load(trial / "manifest.json");
}

J expected_manifest(J parent, const J &seed, const std::string &parent_pin, const std::string &trial_pin) {
  parent.removeMember("files");
  parent["bundle_sha256"] = seed["bundle_sha256"];
  parent["status"] = "local additive staged review";
  parent["interfaces"]["numeric_demand"] = seed["interfaces"]["numeric_demand"];
  parent["interfaces"]["numeric_demand_additive"] =
      object({{"version", version}, {"parent_sha256", parent_pin}, {"qualification_trial_sha256", trial_pin}});
  return parent;
}

Rows read_rows(Database &db, const std::string &query) {
  auto rows = db.query(query);
  std::sort(rows.begin(), rows.end());
  return rows;
}

Rows additive_rows(Database &before, Database &after, const std::string &query, const char *name) {
  const auto old_rows = read_rows(before, query), new_rows = read_rows(after, query);
  check(std::includes(new_rows.begin(), new_rows.end(), old_rows.begin(), old_rows.end()),
        std::string("Additive preflight dropped or changed inherited ") + name);
  Rows delta;
  std::set_difference(new_rows.begin(), new_rows.end(), old_rows.begin(), old_rows.end(), std::back_inserter(delta));
  return delta;
}

J excluded(const Path &package, Database &db) {
  std::set<std::string> admitted;
  for (const auto &row : db.query("SELECT binding_sha256 FROM binding_category"))
    admitted.insert(row[0]);
  const auto raw = load(package / "bundle/providers/contracts.json")["providers"];
  auto ids = object();
  for (const auto &row : raw) {
    const auto pin = compact_hash(row);
    if (!admitted.contains(pin))
      ids[pin] = row["id"];
  }
  check(ids.size() + admitted.size() == raw.size(), "Excluded and qualified raw rows do not reconcile");
  return ids;
}

J memberships(const Path &parent, const Path &package) {
  Database before(parent / "contracts.sqlite", true), after(package / "contracts.sqlite", true);
  const auto difference = additive_rows(before, after,
      "SELECT capability,provider,contract_hash,family,level FROM provider", "compatibility providers");
  std::set<std::string> acquired;
  for (const auto &row : difference)
    acquired.insert(row[0]);
  check(difference.size() == additions.size() && acquired == additions &&
            additive_rows(before, after, "SELECT * FROM binding", "opt-in exact bindings").empty() &&
            additive_rows(before, after, "SELECT * FROM category_class_identity", "class identities").empty() &&
            additive_rows(before, after, "SELECT * FROM category_class_membership", "class memberships").empty(),
        "Unexpected additive binding or class delta");
  const std::string query = "SELECT m.category,m.view,b.binding_id,m.logical_id,m.binding_sha256,m.contract_sha256 "
                            "FROM category_membership m JOIN binding_category b USING(view,logical_id)";
  const auto added = additive_rows(before, after, query, "row memberships");
  const Rows expected{
      {"application/integer_records", "compatibility", counter},
      {"application/integer_records", "compatibility", reader},
      {"technical/algorithms", "compatibility", counter},
      {"technical/algorithms/collection_size", "compatibility", counter},
      {"technical/files_storage", "compatibility", reader},
      {"technical/files_storage/json_array_intake", "compatibility", reader}};
  Rows exact;
  J changes = array();
  for (const auto &row : added) {
    exact.emplace_back(row.begin(), row.begin() + 3);
    changes.append(object({{"category", row[0]}, {"view", row[1]}, {"binding", row[2]},
        {"logical_id", row[3]}, {"binding_sha256", row[4]}, {"contract_sha256", row[5]}}));
  }
  check(exact == expected, "Unexpected category membership for the numeric pair");

  const auto previous_exclusions = excluded(parent, before), exclusions = excluded(package, after);
  J new_exclusions = object();
  for (const auto &pin : previous_exclusions.getMemberNames())
    check(exclusions[pin] == previous_exclusions[pin], "Changed inherited exclusion");
  for (const auto &pin : exclusions.getMemberNames())
    if (!previous_exclusions.isMember(pin))
      new_exclusions[pin] = exclusions[pin];
  check(new_exclusions.size() == 1 && new_exclusions[new_exclusions.getMemberNames()[0]] == connector,
        "Unexpected exclusion delta: the reader connector is the only new uncounted alias");
  const auto measure = [](Database &db, const J &coverage, const J &exclusions) {
    auto counts = coverage["exact_binding_scope"];
    for (const auto *relation : {"category_membership", "category_class_membership"})
      counts[relation] = Json::UInt64(std::stoull(db.query(std::string("SELECT count(*) FROM ") + relation)[0][0]));
    counts["excluded_raw_rows"] = exclusions.size();
    return counts;
  };
  return object({{"before", measure(before, load(parent / "coverage.json"), previous_exclusions)},
                 {"after", measure(after, load(package / "coverage.json"), exclusions)},
                 {"row_memberships_added", changes}, {"inherited_exclusions", previous_exclusions},
                 {"new_uncounted_connector", new_exclusions}});
}
} // namespace

J verify_numeric_additive(const Path &package, const std::string &pin,
                          const Path &parent, const std::string &parent_pin,
                          const Path &trial, const std::string &trial_pin) {
  check(digest(package / "manifest.json") == pin, "Additive package manifest pin differs");
  auto manifest = load(package / "manifest.json");
  require_views(package, manifest);
  verify(parent, parent_pin);
  const auto baseline = load(parent / "manifest.json");
  const auto seed = read_seed(trial, trial_pin, parent_pin);
  const auto files = manifest["files"];
  manifest.removeMember("files");
  check(manifest == expected_manifest(baseline, seed, parent_pin, trial_pin),
        "Additive successor changed inherited release metadata");
  const auto demand = verify_numeric_demand(package, pin);
  for (const auto &member : baseline["files"].getMemberNames())
    if (!seed_member(member) && !rebuilt_member(member))
      check(files[member] == baseline["files"][member], "Changed inherited package member: " + member);
  for (const auto &member : seed["files"].getMemberNames())
    if (seed_member(member))
      check(files[member] == seed["files"][member], "Changed qualified seed member: " + member);
  for (const auto &member : files.getMemberNames())
    check(baseline["files"].isMember(member) || (seed_member(member) && seed["files"].isMember(member)) ||
              rebuilt_member(member), "Unrelated additive package member: " + member);
  match_prefix(load(parent / "contracts.json"), load(package / "contracts.json"), 2, "row contracts");
  match_prefix(load(parent / "semantic-ports.json"), load(package / "semantic-ports.json"), 4, "semantic ports");

  const auto records = load(package / qualified_records)["records"];
  auto exact = array();
  for (const auto &entry : records)
    exact.append(entry["binding"]);
  verify_exact_binding_table(package / "contracts.sqlite", exact);
  verify_qualified_categories(package, load(parent / qualified_parent), records, category_discovery_interface());
  return object({{"schema", version}, {"manifest_sha256", pin}, {"parent_sha256", parent_pin},
                 {"qualification_trial_sha256", trial_pin}, {"demand", demand},
                 {"memberships", memberships(parent, package)}});
}

Path stage_numeric_additive(const Path &parent, const std::string &parent_pin,
                            const Path &trial, const std::string &trial_pin) {
  verify(parent, parent_pin);
  const auto baseline = load(parent / "manifest.json"), seed = read_seed(trial, trial_pin, parent_pin);
  require_views(parent, baseline);
  const auto work = fresh_run("v5-numeric-additive"), package = work / ".package";
  const auto start = std::chrono::steady_clock::now();
  try {
    fs::copy(parent, package, fs::copy_options::recursive);
    for (const auto &member : seed["files"].getMemberNames())
      if (seed_member(member))
        save(package / member, bytes(project_file(trial, member)));
    rebuild_review_projections(package, work / "tantivy-query");
    const auto discovery = category_discovery_interface();
    for (const auto *field : {"lexical_pack", "facts", "rules"})
      fs::remove_all(package / discovery[field].asString());
    const auto records = load(package / qualified_records)["records"];
    auto exact = array();
    for (const auto &entry : records)
      exact.append(entry["binding"]);
    add_exact_binding_table(package / "contracts.sqlite", exact);
    build_qualified_categories(package, records);

    auto manifest = expected_manifest(baseline, seed, parent_pin, trial_pin);
    fs::remove(package / "manifest.json");
    manifest["files"] = tree_hashes(package);
    write(package / "manifest.json", manifest);
    const auto pin = digest(package / "manifest.json");
    auto receipt = verify_numeric_additive(package, pin, parent, parent_pin, trial, trial_pin);
    receipt["live_compatibility_review"] = review_projected_contracts(package, work);
    receipt["live_qualified_review"] = review_qualified_projections(package, work);
    receipt["provider_edits"] = 0;
    receipt["oracle_edits"] = 0;
    receipt["new_qualifications_this_run"] = 0;
    receipt["production_activation"] = false;
    receipt["local_stage_seconds"] =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    write(work / "receipt.json", receipt);
    run({"sync", "-f", work});
    fs::rename(package, work / "package");
    run({"sync", "-f", work});
    return work / "package";
  } catch (const std::exception &error) {
    write(work / "failure.json", object({{"reason", error.what()}, {"parent_sha256", parent_pin},
                                        {"qualification_trial_sha256", trial_pin}, {"sealed", false}}));
    run({"sync", "-f", work});
    throw;
  }
}
} // namespace v5
