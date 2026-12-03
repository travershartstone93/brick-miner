#include "qualified_bindings.hpp"
#include "category_discovery.hpp"
#include "database.hpp"
#include "migration_reports.hpp"
#include <algorithm>

namespace v5 {
namespace {
constexpr auto category_table = "CREATE TABLE binding_category(view TEXT NOT NULL, logical_id TEXT NOT NULL, component_id TEXT NOT NULL, binding_id TEXT NOT NULL, input TEXT NOT NULL, output TEXT NOT NULL, binding_sha256 TEXT NOT NULL, contract_sha256 TEXT NOT NULL, capability TEXT NOT NULL, primary_family TEXT NOT NULL, PRIMARY KEY(view,logical_id))";
constexpr auto facet_table = "CREATE TABLE binding_facet(view TEXT NOT NULL, logical_id TEXT NOT NULL, name TEXT NOT NULL, value TEXT NOT NULL, PRIMARY KEY(view,logical_id,name,value), FOREIGN KEY(view,logical_id) REFERENCES binding_category(view,logical_id))";
using Rows = std::vector<Strings>;
struct CategoryProjection {
  J coverage, compatibility, classes;
  Rows bindings, facets;
};

CategoryProjection categories(const Path &package, const J &records) {
  auto coverage = load(package / qualified_coverage_parent);
  auto &families = coverage["families"];
  const auto vocabulary = load(package / "vocabulary.json");
  const auto &guide = vocabulary["primary_families"];
  check(families.isObject() && families.getMemberNames() == guide.getMemberNames(),
        "Category coverage has a different primary-family vocabulary");
  for (const auto &family : families.getMemberNames()) {
    check(families[family]["guidance"] == guide[family], "Changed primary-family guidance: " + family);
    families[family]["staged_capabilities"] = array();
    families[family]["retained_class_providers"] = array();
    families[family]["qualified_row_bindings"] = 0;
  }
  const auto bundle = package / "bundle";
  const auto raw_bindings = load(bundle / "providers/contracts.json")["providers"];
  std::map<std::string, std::string> primary_by_capability;
  std::map<std::string,Strings> exact_identities;
  std::set<std::pair<std::string,std::string>> view_identities;
  std::set<Strings> declared_facets;
  Rows rows;
  const auto add = [&](const std::string &view, const J &binding, const J &contract) {
    const auto &key = binding["key"], &iface = contract["interface"];
    const auto id = binding["logical_id"].asString(), capability = contract["capability_id"].asString(),
               family = contract["primary_family"].asString();
    const Strings material{binding["binding_sha256"].asString(),binding["contract_sha256"].asString(),
                           binding["header_sha256"].asString(),capability,family};
    const auto [exact,unique_row] = exact_identities.emplace(id,material);
    check(!capability.empty() && families.isMember(family) && !id.empty() &&
              view_identities.emplace(view,id).second && exact->second == material &&
              key["component_id"] == contract["provider_id"] && key["from"] == iface["structural_input"] &&
              key["to"] == iface["structural_output"] && binding["call"] == iface["callable"] &&
              binding["qualification"] == "ordinary-emission-tested",
          "Invalid exact category binding or family: " + id);
    const auto [position, inserted] = primary_by_capability.emplace(capability, family);
    check(position->second == family, "Conflicting canonical primary families for " + capability);
    if (inserted)
      families[family]["staged_capabilities"].append(capability);
    auto &count = families[family]["qualified_row_bindings"];
    if (unique_row)
      count = count.asUInt() + 1;
    rows.push_back({view, id, key["component_id"].asString(), key["binding_id"].asString(),
                    key["from"].asString(), key["to"].asString(), binding["binding_sha256"].asString(),
                    binding["contract_sha256"].asString(), capability, family});
    const auto &facets = contract["facets"];
    check(facets.isObject(), "Missing declared facets for " + id);
    for (const auto &name : facets.getMemberNames()) {
      check(facets[name].isArray(), "Expected a declared facet list for " + id + ": " + name);
      for (const auto &value : facets[name]) {
        check(value.isString(), "Invalid declared facet value for " + id + ": " + name);
        declared_facets.insert({view, id, name, value.asString()});
      }
    }
  };
  const auto contracts = load(package / "contracts.json");
  for (const auto &contract : contracts) {
    const auto &iface = contract["interface"];
    const auto raw = select_binding(raw_bindings, contract["capability_id"].asString(),
        contract["provider_id"].asString(), iface["structural_input"].asString(), iface["structural_output"].asString());
    auto binding = file_binding_identity(raw, bundle);
    binding["contract_sha256"] = sha(dump(contract));
    binding["qualification"] = contract["qualification"]["level"];
    add("compatibility", binding, contract);
  }
  auto classes = array();
  const auto class_file = package / "class-contracts.json";
  const auto class_contracts = fs::is_regular_file(class_file) ? load(class_file) : array();
  for (const auto &contract : class_contracts) {
    const auto family = contract["primary_family"].asString();
    check(families.isMember(family), "Library class category has no counting family");
    families[family]["retained_class_providers"].append(contract["provider_id"]);
    classes.append(contract["provider_id"]);
  }
  coverage["retained_class_providers"] = classes;
  auto compatibility = coverage;
  compatibility["scope"] = "Current compatibility family membership derived from admitted contracts. "
                           "Development evidence and test counts retain their historical scope.";
  for (const auto &entry : records) {
    const auto file = project_file(package, entry["contract"].asString());
    const auto &binding = entry["binding"];
    const auto content = bytes(file);
    check(binding["contract_sha256"] == sha(content), "Opt-in category contract digest differs");
    add("opt-in", binding, parse(content));
  }
  coverage["exact_binding_scope"] = object({
      {"schema", qualified_category_interface()["version"]}, {"distinct_row_capabilities", Json::UInt64(primary_by_capability.size())},
      {"compatibility_row_bindings", contracts.size()}, {"opt_in_row_bindings", records.size()},
      {"library_class_providers", classes.size()},
      {"counting", "Distinct canonical row capability IDs by declared primary family. Library classes are counted separately."},
      {"tested_typed_programs_scope", "Inherited compatibility-stage evidence."}});
  return {coverage, compatibility, class_contracts, rows, Rows(declared_facets.begin(), declared_facets.end())};
}
} // namespace

J qualified_category_interface(bool historical) {
  auto view = object({{"version", "unllm.qualified-category-coverage/1"}, {"coverage", "coverage.json"},
      {"compatibility_coverage", historical ? qualified_coverage_parent : qualified_compatibility_coverage},
      {"database", "contracts.sqlite"}, {"categories", "binding_category"}, {"facets", "binding_facet"}});
  if (!historical)
    view["historical_compatibility_coverage"] = qualified_coverage_parent;
  return view;
}

void build_qualified_categories(const Path &package, const J &records) {
  if (!fs::exists(package / qualified_coverage_parent))
    fs::copy_file(package / "coverage.json", package / qualified_coverage_parent);
  const auto projection = categories(package, records);
  {
    Database db(package / "contracts.sqlite");
    db.script("PRAGMA foreign_keys=ON; BEGIN; " + std::string(category_table) + "; " + facet_table + ";");
    for (const auto &row : projection.bindings)
      db.insert("INSERT INTO binding_category VALUES(?,?,?,?,?,?,?,?,?,?)", row);
    for (const auto &facet : projection.facets)
      db.insert("INSERT INTO binding_facet VALUES(?,?,?,?)", facet);
    db.script("COMMIT;");
  }
  write(package / "coverage.json", projection.coverage);
  write(package / qualified_compatibility_coverage, projection.compatibility);
  build_category_discovery(package, projection.bindings, projection.facets, projection.classes);
}

void verify_qualified_categories(const Path &package, const J &parent, const J &records,
                                 const J &category, const J &discovery) {
  const bool current = category == qualified_category_interface();
  check(current || category == qualified_category_interface(true), "Unknown qualified category coverage interface");
  check(parent["files"]["coverage.json"] == digest(package / qualified_coverage_parent),
        "Category projection differs from the pinned historical coverage");
  auto expected = categories(package, records);
  if (current)
    check(dump(load(package / qualified_compatibility_coverage)) == dump(expected.compatibility),
          "Compatibility family coverage differs from the admitted contracts");
  else
    check(!fs::exists(package / qualified_compatibility_coverage), "Undeclared current compatibility coverage");
  check(dump(load(package / "coverage.json")) == dump(expected.coverage),
        "Qualified family coverage differs from the admitted contracts");
  Database db(package / "contracts.sqlite", true);
  db.script("PRAGMA trusted_schema=OFF");
  std::sort(expected.bindings.begin(), expected.bindings.end());
  check(db.query("SELECT sql FROM sqlite_schema WHERE tbl_name IN ('binding_category','binding_facet') "
                 "AND sql IS NOT NULL ORDER BY name") ==
            Rows{{category_table}, {facet_table}} &&
            db.query("SELECT * FROM binding_category ORDER BY view,logical_id") == expected.bindings &&
            db.query("SELECT * FROM binding_facet ORDER BY view,logical_id,name,value") == expected.facets &&
            db.query("PRAGMA foreign_key_check(binding_facet)").empty(),
        "Exact category or facet projection differs from the admitted contracts");
  if (!discovery.isNull())
    verify_category_discovery(package, expected.bindings, expected.facets, expected.classes,
                              discovery == category_discovery_interface());
}

Path stage_qualified_categories(const Path &parent, const std::string &pin) {
  verify(parent, pin);
  auto manifest = load(parent / "manifest.json");
  const auto previous = manifest["interfaces"]["category_discovery"];
  const auto discovery_view = category_discovery_interface();
  check(manifest["interfaces"]["qualified_bindings"] == qualified_binding_interface() &&
            (previous.isNull() || previous == category_discovery_interface(false)),
        "Category backfill requires an exact qualified stage preceding class discovery");
  const auto work = fresh_run("v5-qualified-category-stage"), stage = work / "stage", package = stage / ".package";
  fs::create_directory(stage);
  fs::copy(parent, package, fs::copy_options::recursive);
  const auto document = load(package / qualified_records);
  for (const auto *field : {"lexical_pack", "facts", "rules"})
    fs::remove_all(package / discovery_view[field].asString());
  const auto database = package / "contracts.sqlite";
  fs::copy_file(package / qualified_prior_db, database, fs::copy_options::overwrite_existing);
  auto bindings = array();
  for (const auto &record : document["records"])
    bindings.append(record["binding"]);
  add_exact_binding_table(database, bindings);
  build_qualified_categories(package, document["records"]);
  manifest["interfaces"]["category_coverage"] = qualified_category_interface();
  manifest["interfaces"]["category_discovery"] = discovery_view;
  fs::remove(package / "manifest.json");
  manifest["files"] = tree_hashes(package);
  write(package / "manifest.json", manifest);
  const auto candidate_pin = digest(package / "manifest.json");
  verify(package, candidate_pin);
  const auto discovery = review_category_discovery(package, work);
  write(work / "receipt.json", object({{"schema", "unllm.qualified-category-stage/1"}, {"parent_sha256", pin},
      {"package_sha256", candidate_pin}, {"coverage_sha256", digest(package / "coverage.json")},
      {"contracts_sqlite_sha256", digest(package / "contracts.sqlite")},
      {"category_discovery", discovery},
      {"production_activation", false}}));
  run({"sync", "-f", work});
  fs::rename(package, stage / "package");
  return stage / "package/manifest.json";
}
} // namespace v5
