#include "reviewed_batch.hpp"
#include "bundle.hpp"
#include "category_discovery.hpp"
#include "database.hpp"
#include "migration_reports.hpp"
#include "numeric_demand.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include <algorithm>
#include <chrono>
#include <iterator>

namespace v5 {
namespace {
constexpr auto version = "unllm.reviewed-local-batch/1";
constexpr auto selection_version = "unllm.reviewed-local-selection/1";
constexpr auto selection_member = "evidence/reviewed-local-selection.json";
constexpr auto approval_member = "evidence/reviewed-local-approval.json";
constexpr auto definitions = "bundle/providers/contracts.json";
using Rows = std::vector<Strings>;

Path registry_file() { return v5_root() / "reviewed-local-batches.json"; }

struct Batch {
  J baseline, trial, selection, approval, identities, connectors;
  std::string selection_pin, registry_pin;
  Files overlay;
};

bool rebuilt(const std::string &path) {
  return path == "contracts.sqlite" || path == "coverage.json" || path == "cross-check.json" ||
         path == qualified_compatibility_coverage ||
         path == "bundle/SHA256SUMS" || path == "bundle/verification.json" ||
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
            (view["category_coverage"] == qualified_category_interface() ||
             view["category_coverage"] == qualified_category_interface(true)) &&
            view["category_discovery"] == category_discovery_interface(),
        "Additive preflight changed an inherited qualified view");
}

J by_id(const J &rows, const char *key, const J &id) {
  J found;
  for (const auto &row : rows) {
    if (row[key] != id)
      continue;
    check(found.isNull(), "Ambiguous reviewed identifier: " + id.asString());
    found = row;
  }
  return found;
}

void append_row(J &rows, const J &row, const char *key) {
  check(row[key].isString() && by_id(rows, key, row[key]).isNull(),
        "Reviewed member collides with inherited identity: " + row[key].asString());
  rows.append(row);
}

void preserve_evidence(Batch &batch, const Path &trial, const J &paths) {
  check(paths.isArray(), "Invalid reviewed evidence list");
  for (const auto &entry : paths) {
    const auto name = entry.asString();
    check(name.starts_with("evidence/") && batch.trial["files"][name].isString(),
          "Approved evidence is absent from the qualification: " + name);
    check(!batch.baseline["files"].isMember(name) ||
              batch.baseline["files"][name] == batch.trial["files"][name],
          "Approved evidence would replace inherited evidence: " + name);
    batch.overlay[name] = bytes(project_file(trial, name));
  }
}

void preserve_citation(const Batch &batch, const Path &trial, const J &reference,
                       std::map<std::string, J> &fragments) {
  const auto value = reference.asString();
  const auto pos = value.find('#');
  const auto path = value.substr(0, pos);
  check(Path(path).parent_path() == "evidence" && pos != value.npos &&
            batch.trial["files"][path].isString() && !batch.baseline["files"].isMember(path),
        "Invalid reviewed evidence citation: " + value);
  const auto id = value.substr(pos + 1);
  const auto original = load(project_file(trial, path));
  check(original.isMember(id), "Reviewed evidence fragment is absent: " + value);
  fragments[path][id] = original[id];
}

void select_overlay(Batch &batch, const Path &parent, const Path &trial, const J &proved) {
  const auto &wanted = batch.selection["members"];
  const auto &approved = batch.approval["members"];
  auto cards = load(parent / "bundle/catalog.json"), components = load(parent / "bundle/components.json"),
       ops = load(parent / definitions), contracts = load(parent / "contracts.json"),
       ports = load(parent / "semantic-ports.json");
  const auto seed_cards = load(trial / "bundle/catalog.json"), seed_components = load(trial / "bundle/components.json"),
             seed_ops = load(trial / definitions), seed_contracts = load(trial / "contracts.json"),
             seed_ports = load(trial / "semantic-ports.json");
  std::map<std::string, J> fragments;
  J conversions = array();
  std::set<std::string> providers;
  preserve_evidence(batch, trial, batch.approval["common_evidence"]);
  for (const auto &contract : seed_contracts) {
    const auto id = contract["capability_id"].asString();
    if (!wanted.isMember(id))
      continue;
    const auto &rule = approved[id], &source = contract["source"];
    const auto component = contract["provider_id"];
    const auto raw = by_id(seed_ops["providers"], "id", J(id));
    const auto binding = file_binding_identity(raw, trial / "bundle");
    auto identity = binding;
    identity["contract_sha256"] = sha(dump(contract));
    identity["qualification"] = contract["qualification"]["level"];
    check(raw["effect"] == id && raw["brick"] == component &&
              identity["contract_sha256"] == rule["contract_sha256"] &&
              identity["binding_sha256"] == rule["binding_sha256"] &&
              identity["qualification"] == "ordinary-emission-tested" &&
              std::count(proved.begin(), proved.end(), identity) == 1 &&
              source["id"] == rule["source_id"] && source["revision"] == rule["source_revision"] &&
              source["archive_sha256"] == rule["source_archive_sha256"] &&
              source["implementation_sha256"] == identity["header_sha256"],
          "Reviewed source or qualification pins differ: " + id);
    check(providers.insert(component.asString()).second && !ops["outcomes"].isMember(id) &&
              seed_ops["outcomes"][id].isObject(), "Invalid reviewed outcome: " + id);
    append_row(contracts, contract, "provider_id");
    append_row(cards, by_id(seed_cards, "id", component), "id");
    append_row(components, by_id(seed_components, "id", component), "id");
    append_row(ops["providers"], raw, "id");
    ops["outcomes"][id] = seed_ops["outcomes"][id];
    const auto header = "bundle/" + source["header"].asString();
    check(!batch.baseline["files"].isMember(header) &&
              batch.trial["files"][header] == identity["header_sha256"], "Reviewed header differs: " + id);
    batch.overlay[header] = bytes(project_file(trial, header));
    batch.identities.append(identity);
    preserve_evidence(batch, trial, rule["evidence"]);
    preserve_citation(batch, trial, contract["qualification"]["independent"], fragments);
    preserve_citation(batch, trial, contract["qualification"]["integration"], fragments);
    for (const auto &alias : rule["connectors"].getMemberNames()) {
      const auto conversion = by_id(seed_ops["providers"], "id", J(alias));
      auto expected = raw;
      expected["id"] = alias;
      expected.removeMember("effect");
      const auto hash = compact_hash(conversion);
      check(conversion == expected && rule["connectors"][alias] == hash &&
                !batch.connectors.isMember(hash), "Unapproved connector: " + alias);
      batch.connectors[hash] = alias;
      append_row(conversions, conversion, "id");
    }
  }
  check(batch.identities.size() == wanted.size(), "Approved selection is incomplete");
  for (const auto &port : seed_ports) {
    if (!providers.contains(port["provider"].asString()))
      continue;
    ports.append(port);
    for (const auto &reference : port["evidence"])
      preserve_citation(batch, trial, reference, fragments);
  }
  for (const auto &row : conversions)
    append_row(ops["providers"], row, "id");
  auto reviews = load(parent / "bundle/reviews.json");
  reviews["catalog"] = cards;
  for (const auto &[path, value] : std::map<std::string, J>{{"bundle/catalog.json", cards},
           {"bundle/components.json", components}, {definitions, ops}, {"bundle/reviews.json", reviews},
           {"contracts.json", contracts}, {"semantic-ports.json", ports}})
    batch.overlay[path] = dump(value);
  for (const auto &[path, value] : fragments)
    batch.overlay[path] = dump(value);
}

Batch prepare(const Path &parent, const Path &trial, const std::string &selection_bytes) {
  Batch batch;
  batch.selection_pin = sha(selection_bytes);
  batch.selection = parse(selection_bytes);
  const auto registry_bytes = bytes(registry_file());
  batch.registry_pin = sha(registry_bytes);
  const auto registry = parse(registry_bytes);
  const auto &selection = batch.selection;
  check(registry["schema"] == "unllm.reviewed-local-batches/1" &&
            selection.isObject() && selection.size() == 3 && selection["schema"] == selection_version &&
            selection["batch"].isString() && selection["members"].isObject() && !selection["members"].empty(),
        "Invalid reviewed local selection");
  batch.approval = registry["batches"][selection["batch"].asString()];
  check(batch.approval.isObject(), "Unapproved local batch: " + selection["batch"].asString());
  const auto &wanted = selection["members"], &approved = batch.approval["members"];
  for (const auto &id : wanted.getMemberNames()) {
    check(approved.isMember(id), "Unapproved selected member: " + id);
    check(wanted[id].isString() && wanted[id] == approved[id]["contract_sha256"],
          "Selected qualification pin differs from approval: " + id);
    for (const auto &prerequisite : approved[id]["requires"])
      check(wanted.isMember(prerequisite.asString()), "Selected member lacks an approved prerequisite: " + id);
  }
  const auto parent_pin = batch.approval["parent_sha256"].asString();
  const auto trial_pin = batch.approval["qualification_sha256"].asString();
  verify(parent, parent_pin);
  batch.baseline = load(parent / "manifest.json");
  require_views(parent, batch.baseline);
  check(batch.approval["verifier"] == "unllm.numeric-demand-stage/1", "Unsupported reviewed qualification proof");
  const auto proof = verify_numeric_demand(trial, trial_pin);
  check(proof["parent_sha256"] == parent_pin, "Reviewed qualification belongs to another parent");
  batch.trial = load(trial / "manifest.json");
  batch.identities = array();
  batch.connectors = object();
  check(!batch.baseline["files"].isMember(selection_member) && !batch.baseline["files"].isMember(approval_member),
        "Reviewed batch metadata would replace inherited evidence");
  select_overlay(batch, parent, trial, proof["qualified_bindings"]);
  batch.overlay[selection_member] = selection_bytes;
  batch.overlay[approval_member] = dump(batch.approval);
  return batch;
}

J expected_manifest(const Batch &batch, const std::string &bundle_pin, bool historical,
                    bool historical_coverage = false) {
  auto manifest = batch.baseline;
  manifest.removeMember("files");
  manifest["bundle_sha256"] = bundle_pin;
  manifest["status"] = "local additive staged review";
  auto &views = manifest["interfaces"];
  views["category_coverage"] = qualified_category_interface(historical_coverage);
  if (historical) {
    views["numeric_demand"] = batch.trial["interfaces"]["numeric_demand"];
    views["numeric_demand_additive"] = object({{"version", "unllm.numeric-demand-additive/1"},
        {"parent_sha256", batch.approval["parent_sha256"]},
        {"qualification_trial_sha256", batch.approval["qualification_sha256"]}});
  } else {
    views["reviewed_local_batch"] = object({{"version", version},
        {"approval_registry_sha256", batch.registry_pin}, {"selection_sha256", batch.selection_pin},
        {"parent_sha256", batch.approval["parent_sha256"]}, {"qualification_sha256", batch.approval["qualification_sha256"]}});
  }
  return manifest;
}

// These metadata fields are generated by the native format indexer from the
// actual types, outcomes and binding rows, which are compared separately.
J registration(J value) {
  for (const auto *field : {"base_outcomes", "entry_outcomes", "format_terms"})
    value.removeMember(field);
  return value;
}

Rows additive_rows(Database &before, Database &after, const std::string &query) {
  auto old_rows = before.query(query), new_rows = after.query(query);
  std::sort(old_rows.begin(), old_rows.end());
  std::sort(new_rows.begin(), new_rows.end());
  check(std::includes(new_rows.begin(), new_rows.end(), old_rows.begin(), old_rows.end()),
        "Reviewed batch dropped or changed inherited rows: " + query);
  Rows delta;
  std::set_difference(new_rows.begin(), new_rows.end(), old_rows.begin(), old_rows.end(), std::back_inserter(delta));
  return delta;
}

J excluded(const Path &package, Database &db) {
  std::set<std::string> admitted;
  for (const auto &row : db.query("SELECT binding_sha256 FROM binding_category"))
    admitted.insert(row[0]);
  const auto raw = load(package / definitions)["providers"];
  auto ids = object();
  for (const auto &row : raw) {
    const auto pin = compact_hash(row);
    if (!admitted.contains(pin))
      ids[pin] = row["id"];
  }
  check(ids.size() + admitted.size() == raw.size(), "Excluded and qualified raw rows do not reconcile");
  return ids;
}

J memberships(const Path &parent, const Path &package, const Batch &batch) {
  Database before(parent / "contracts.sqlite", true), after(package / "contracts.sqlite", true);
  Rows expected;
  for (const auto &row : batch.identities)
    expected.push_back({row["effect"].asString(), row["key"]["component_id"].asString(), row["contract_sha256"].asString()});
  std::sort(expected.begin(), expected.end());
  check(additive_rows(before, after, "SELECT capability,provider,contract_hash FROM provider") == expected &&
            additive_rows(before, after, "SELECT * FROM binding").empty() &&
            additive_rows(before, after, "SELECT * FROM category_class_identity").empty() &&
            additive_rows(before, after, "SELECT * FROM category_class_membership").empty(),
        "Unexpected reviewed binding or class delta");
  const auto additions = additive_rows(before, after,
      "SELECT m.category,m.view,b.binding_id,m.logical_id,m.binding_sha256,m.contract_sha256 "
      "FROM category_membership m JOIN binding_category b USING(view,logical_id)");
  J changes = array();
  for (const auto &row : additions) {
    check(row[1] == "compatibility" && batch.selection["members"][row[2]] == row[5],
          "Membership exposes an unselected binding");
    changes.append(object({{"category", row[0]}, {"view", row[1]}, {"binding", row[2]},
        {"logical_id", row[3]}, {"binding_sha256", row[4]}, {"contract_sha256", row[5]}}));
  }
  const auto previous = excluded(parent, before), current = excluded(package, after);
  auto expected_exclusions = previous;
  for (const auto &pin : batch.connectors.getMemberNames())
    expected_exclusions[pin] = batch.connectors[pin];
  check(current == expected_exclusions, "Reviewed batch changed inherited exclusions");
  const auto measure = [](Database &db, const J &coverage, const J &exclusions) {
    auto counts = coverage["exact_binding_scope"];
    for (const auto *relation : {"category_membership", "category_class_membership"})
      counts[relation] = Json::UInt64(std::stoull(db.query(std::string("SELECT count(*) FROM ") + relation)[0][0]));
    counts["excluded_raw_rows"] = exclusions.size();
    return counts;
  };
  return object({{"before", measure(before, load(parent / "coverage.json"), previous)},
      {"after", measure(after, load(package / "coverage.json"), current)},
      {"row_memberships_added", changes}, {"inherited_exclusions", previous},
      {"new_uncounted_connectors", batch.connectors}});
}

J readback(const Path &parent, const Path &package, const std::string &pin, Batch batch, bool historical = false) {
  check(digest(package / "manifest.json") == pin, "Reviewed batch manifest pin differs");
  auto manifest = load(package / "manifest.json");
  require_views(package, manifest);
  const auto category = manifest["interfaces"]["category_coverage"];
  const bool historical_coverage = historical && category == qualified_category_interface(true);
  check(historical_coverage || category == qualified_category_interface(),
        "Reviewed batch requires current compatibility coverage");
  const auto files = manifest["files"];
  manifest.removeMember("files");
  auto actual = tree_hashes(package);
  actual.removeMember("manifest.json");
  const auto bundle_pin = digest(package / "bundle/SHA256SUMS");
  check(actual == files && manifest == expected_manifest(batch, bundle_pin, historical, historical_coverage),
        "Reviewed batch inventory or inherited release metadata differs");
  if (historical) {
    batch.overlay.erase(selection_member);
    batch.overlay.erase(approval_member);
  }
  const auto &inherited = batch.baseline["files"];
  for (const auto &path : inherited.getMemberNames())
    if (!batch.overlay.contains(path) && !rebuilt(path))
      check(files[path] == inherited[path], "Changed inherited package member: " + path);
  for (const auto &[path, data] : batch.overlay)
    if (path == definitions)
      check(registration(load(package / path)) == registration(parse(data)), "Unselected or changed raw registration");
    else
      check(files[path] == sha(data), "Reviewed batch member differs: " + path);
  for (const auto &path : files.getMemberNames())
    check(inherited.isMember(path) || batch.overlay.contains(path) || rebuilt(path), "Unrelated package member: " + path);
  run({"sha256sum", "--quiet", "--strict", "--check", "SHA256SUMS"}, {.cwd = package / "bundle"});

  const auto entries = load(package / qualified_records)["records"];
  auto exact = array();
  for (const auto &entry : entries)
    exact.append(entry["binding"]);
  verify_exact_binding_table(package / "contracts.sqlite", exact);
  Database db(package / "contracts.sqlite", true);
  verify_semantic_index(db, load(package / "semantic-ports.json"));
  verify_qualified_categories(package, load(parent / qualified_parent), entries,
                              category, category_discovery_interface());
  auto membership_proof = memberships(parent, package, batch);
  if (historical) {
    membership_proof["new_uncounted_connector"] = membership_proof["new_uncounted_connectors"];
    membership_proof.removeMember("new_uncounted_connectors");
    return object({{"schema", "unllm.numeric-demand-additive/1"}, {"manifest_sha256", pin},
        {"parent_sha256", batch.approval["parent_sha256"]},
        {"qualification_trial_sha256", batch.approval["qualification_sha256"]},
        {"demand", verify_numeric_demand(package, pin)}, {"memberships", membership_proof}});
  }
  return object({{"schema", version}, {"manifest_sha256", pin}, {"selection_sha256", batch.selection_pin},
      {"parent_sha256", batch.approval["parent_sha256"]}, {"qualification_sha256", batch.approval["qualification_sha256"]},
      {"members", batch.identities}, {"memberships", membership_proof}});
}

std::string selection_input(const Path &file, const std::string &pin) {
  const auto input = bytes(file);
  check(sha(input) == pin, "Reviewed selection pin differs");
  return input;
}

Path stage(const Path &parent, const Batch &batch, bool historical = false) {
  const auto work = fresh_run("v5-reviewed-local-batch"), package = work / ".package";
  const auto start = std::chrono::steady_clock::now();
  try {
    fs::copy(parent, package, fs::copy_options::recursive);
    for (const auto &[path, data] : batch.overlay)
      if (!historical || (path != selection_member && path != approval_member))
        save(package / path, data);
    run({main_repo / "build/native/brick-index-formats", package / definitions});
    write(package / definitions, load(package / definitions));
    auto bundle = read_tree(package / "bundle");
    const auto bundle_pin = seal(bundle);
    for (const auto *path : {"SHA256SUMS", "verification.json"})
      save(package / "bundle" / path, bundle.at(path));
    rebuild_review_projections(package, work / "tantivy-query");
    const auto discovery = category_discovery_interface();
    for (const auto *field : {"lexical_pack", "facts", "rules"})
      fs::remove_all(package / discovery[field].asString());
    const auto records = load(package / qualified_records)["records"];
    auto exact = array();
    for (const auto &record : records)
      exact.append(record["binding"]);
    add_exact_binding_table(package / "contracts.sqlite", exact);
    build_qualified_categories(package, records);

    auto manifest = expected_manifest(batch, bundle_pin, historical);
    fs::remove(package / "manifest.json");
    manifest["files"] = tree_hashes(package);
    write(package / "manifest.json", manifest);
    const auto pin = digest(package / "manifest.json");
    auto receipt = readback(parent, package, pin, batch, historical);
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
    write(work / "failure.json", object({{"reason", error.what()}, {"selection_sha256", batch.selection_pin},
                                        {"sealed", false}}));
    run({"sync", "-f", work});
    throw;
  }
}

Batch legacy_batch(const Path &parent, const std::string &parent_pin,
                   const Path &trial, const std::string &trial_pin) {
  const auto registry = load(registry_file());
  const auto id = registry["legacy_numeric_batch"].asString();
  const auto &rule = registry["batches"][id];
  check(rule["parent_sha256"] == parent_pin && rule["qualification_sha256"] == trial_pin,
        "Legacy numeric inputs differ from approval");
  J members = object();
  for (const auto &member : rule["members"].getMemberNames())
    members[member] = rule["members"][member]["contract_sha256"];
  return prepare(parent, trial, dump(object({{"schema", selection_version}, {"batch", id}, {"members", members}})));
}
} // namespace

Path stage_reviewed_local_batch(const Path &parent, const Path &trial,
                                const Path &selection, const std::string &selection_pin) {
  return stage(parent, prepare(parent, trial, selection_input(selection, selection_pin)));
}

J verify_reviewed_local_batch(const Path &package, const std::string &pin,
                              const Path &parent, const Path &trial,
                              const Path &selection, const std::string &selection_pin) {
  return readback(parent, package, pin, prepare(parent, trial, selection_input(selection, selection_pin)));
}

Path stage_numeric_additive(const Path &parent, const std::string &parent_pin,
                            const Path &trial, const std::string &trial_pin) {
  return stage(parent, legacy_batch(parent, parent_pin, trial, trial_pin), true);
}

J verify_numeric_additive(const Path &package, const std::string &pin,
                          const Path &parent, const std::string &parent_pin,
                          const Path &trial, const std::string &trial_pin) {
  return readback(parent, package, pin, legacy_batch(parent, parent_pin, trial, trial_pin), true);
}
} // namespace v5
