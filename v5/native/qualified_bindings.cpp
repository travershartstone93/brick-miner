#include "qualified_bindings.hpp"
#include "category_discovery.hpp"
#include "database.hpp"
#include "migration_reports.hpp"
#include "retained_import.hpp"
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
const std::string version = "unllm.qualified-row-bindings/1";
const Path lexical = "packs/qualified-bindings";
const Path facts = "binding-facts", rules = "binding-rules.dl";
const Path database = "contracts.sqlite", shard = "shard-000.sqlite";
const std::string archive_source = "retained-zip-member-names";
const std::string rules_pin = "1f7de272ea65f51a90e70b140f9c5f7400c5568ed626367ee80b056b50ef2b23";

J binding_rows(const J &records) {
  auto rows = array();
  for (const auto &entry : records)
    rows.append(entry["binding"]);
  return rows;
}

std::string lexical_target(const J &row) {
  return "unllm:binding:" + join({row["logical_id"].asString(), row["binding_sha256"].asString(),
                                row["contract_sha256"].asString(), row["effect"].asString()}, "/");
}

using Relations = std::map<std::string, Strings>;
Relations relations(const J &records) {
  Relations result;
  for (const auto &entry : records) {
    const auto &row = entry["binding"], &key = row["key"];
    const auto id = row["logical_id"].asString(), component = key["component_id"].asString(),
               name = key["binding_id"].asString(), input = key["from"].asString(),
               output = key["to"].asString(), effect = row["effect"].asString(),
               raw = row["binding_sha256"].asString(), contract = row["contract_sha256"].asString();
    result["Binding.facts"].push_back(join({id, component, name}, "\t"));
    result["Ports.facts"].push_back(join({id, input, output}, "\t"));
    result["Qualification.facts"].push_back(join({id, raw, contract, row["qualification"].asString()}, "\t"));
    result["NamedEffect.facts"].push_back(join({id, effect}, "\t"));
    result["EffectRequest.facts"].push_back(join({effect, input, output}, "\t"));
    result["Qualified.csv"].push_back(join({id, component, name, input, output, raw, contract}, "\t"));
    result["ResolvedEffect.csv"].push_back(join({effect, input, output, id, raw, contract}, "\t"));
  }
  for (auto &[name, lines] : result)
    std::sort(lines.begin(), lines.end());
  return result;
}

Strings lines_of(const Path &file) {
  std::istringstream input(bytes(file));
  Strings lines;
  for (std::string line; std::getline(input, line);)
    lines.push_back(line);
  std::sort(lines.begin(), lines.end());
  return lines;
}

bool qualified_member(const std::string &path) {
  return path == qualified_records || path == qualified_registry || path == qualified_parent ||
         path == qualified_prior_db || path == rules.generic_string() ||
         path.starts_with("binding-facts/") || path.starts_with("packs/qualified-bindings/");
}

std::string sql_identifier(const std::string &name) {
  check(!name.empty() && name.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789") == name.npos,
        "Unsupported compatibility projection identifier");
  return "\"" + name + "\"";
}

void check_compatibility_db(const Path &package, const J &parent, bool categories, bool discovery) {
  const auto prior_file = package / qualified_prior_db;
  check(digest(prior_file) == parent["files"][database.generic_string()].asString(),
        "Compatibility database does not match the pinned parent");
  Database prior(prior_file, true), current(package / database, true);
  prior.script("PRAGMA trusted_schema=OFF");
  current.script("PRAGMA trusted_schema=OFF");
  std::string schema = "SELECT type,name,sql FROM sqlite_schema WHERE tbl_name!='binding'";
  if (categories)
    schema += " AND tbl_name NOT IN ('binding_category','binding_facet')";
  if (discovery)
    schema += " AND tbl_name NOT GLOB 'category_*'";
  schema += " ORDER BY 1,2,3";
  check(prior.query(schema) == current.query(schema), "Qualified view changed compatibility SQL schema");
  for (const auto &row : prior.query("SELECT name FROM sqlite_schema WHERE type='table' ORDER BY name")) {
    const auto table = sql_identifier(row[0]);
    Strings cells, order;
    for (const auto &col : prior.query("PRAGMA table_info(" + table + ")")) {
      const auto identifier = sql_identifier(col[1]);
      cells.push_back("typeof(" + identifier + ")||':'||quote(" + identifier + ")");
      order.push_back(std::to_string(cells.size()));
    }
    const auto query = "SELECT " + join(cells, ",") + " FROM " + table + " ORDER BY " + join(order, ",");
    check(prior.query(query) == current.query(query),
          "Qualified view changed compatibility SQL table: " + row[0]);
  }
}

void check_lexical_shard(const Path &package, const J &records) {
  Database db(package / lexical / shard, true);
  std::vector<Strings> docs, passages;
  for (const auto &entry : records) {
    const auto &row = entry["binding"];
    const auto contract = load(project_file(package, entry["contract"].asString()));
    const auto id = std::to_string(docs.size() + 1);
    docs.push_back({id, row["key"]["binding_id"].asString(), lexical_target(row)});
    passages.push_back({id, id, "contract", contract["description"].asString()});
  }
  check(db.query("SELECT doc_id,title,url FROM docs ORDER BY doc_id") == docs &&
            db.query("SELECT pid,doc_id,role,text FROM passages ORDER BY pid") == passages,
        "Qualified binding lexical identity differs from its contract");
  Json::UInt64 document_count = 0;
  const auto meta = load(package / lexical / "tantivy/meta.json");
  for (const auto &segment : meta["segments"]) {
    const auto total = segment["max_doc"].asUInt64();
    const auto deleted = segment["deletes"].get("num_deleted_docs", 0).asUInt64();
    check(deleted <= total, "Invalid qualified index segment count");
    document_count += total - deleted;
  }
  check(document_count == records.size(), "Qualified index document count differs from binding count");
}

J check_lexical_hits(const Path &package, const Path &reader, const Path &reference,
                     const J &records) {
  const auto &cross = load(package / "cross-check.json");
  const auto library = reference / "libunllm_search.a";
  check(digest(library) == cross["query_library"].asString(),
        "Qualified view requires the parent Tantivy reader library");
  run({"c++", "-std=c++17", v5_root() / "fixtures/tantivy-query.cpp",
       library, "-ldl", "-lpthread", "-lm", "-o", reader});
  auto hits = array();
  for (const auto &entry : records) {
    const auto id = std::to_string(hits.size() + 1);
    const auto name = entry["binding"]["key"]["binding_id"].asString();
    check(run({reader, package / lexical / "tantivy", name, id}) == id + "\n",
          "Qualified Tantivy document was not retrievable: " + name);
    hits.append(object({{"binding", name}, {"pid", id}}));
  }
  const auto proof = object({{"lexical_hits", hits}, {"tantivy_reader_sha256", digest(reader)}});
  fs::remove(reader);
  return proof;
}
} // namespace

J qualified_binding_interface() {
  return object({{"version", version}, {"records", qualified_records}, {"review_registry", qualified_registry},
                 {"database", database.generic_string()}, {"table", "binding"},
                 {"lexical_pack", lexical.generic_string()}, {"facts", facts.generic_string()},
                 {"rules", rules.generic_string()}});
}

J reviewed_import_members(const J &batches, const std::string &selection) {
  std::vector<J> levels;
  std::set<std::string> visited;
  for (auto name = selection; !name.empty();) {
    check(visited.insert(name).second, "Cyclic reviewed import batch: " + name);
    const auto &entry = batches[name];
    const auto rules = entry.isArray() ? entry : entry["members"];
    check(rules.isArray() && !rules.empty(), "Unknown or empty reviewed import batch: " + name);
    levels.push_back(rules);
    name = entry.isObject() ? entry["extends"].asString() : "";
  }
  auto members = array();
  for (auto level = levels.rbegin(); level != levels.rend(); ++level)
    for (const auto &member : *level)
      members.append(member);
  return members;
}

namespace {
void check_archive_scope(const Path &archive, const J &binding, const J &raw,
                         const J &approval, const J &files, const J &source) {
  const auto &key = binding["key"];
  const auto name = key["binding_id"].asString();
  const bool zip = name.ends_with("_zip");
  const bool regular_files = name.starts_with("archive_files");
  check(key["component_id"] == (regular_files ? "x42" : "x41") &&
            raw["effect"] == (regular_files ? "archive_files" : "archive_members") &&
            raw["call"] == (regular_files ? "bricks::archives::names<AE_IFREG>" : "bricks::archives::names<>") &&
            raw["header"] == "archive_ops.hpp" && raw["args"] == array() &&
            key["from"] == (zip ? "in:application/zip" : "in:application/x-tar") && key["to"] == "strings",
        "Archive qualification differs from its exact MIME binding");
  const auto runtime = load(archive / "environment.json")["linked_libarchive_sha256"];
  const auto &runtime_files = approval["runtime"]["files"];
  const auto expected_runtime = runtime_files["usr/lib/libarchive.so.13.8.11"];
  check(source["id"] == archive_source && source["header"] == "headers/archive_ops.hpp" &&
            files["notices/BSD-2-Clause.txt"] == runtime_files["usr/share/licenses/libarchive/BSD-2-Clause.txt"] &&
            files["notices/BSD-4-Clause-UC.txt"] == runtime_files["usr/share/licenses/libarchive/BSD-4-Clause-UC.txt"] &&
            expected_runtime.isString() && runtime == expected_runtime,
        "Archive source or runtime approval differs from the pinned qualification");
}

void check_direct_scope(const Path &package, const Path &archive, const Path &registry,
                        const J &binding, const J &proof, const J &files, const J &source, const J &tested) {
  const auto name = binding["key"]["binding_id"].asString();
  const auto job = retained_binding_job(registry, name);
  check(job["route"] == "direct" && job["source"] == source["id"] && job["callable"] == binding["call"],
        "Qualified binding lacks an approved direct job: " + name);
  for (const auto *field : {"target", "route", "source", "callable", "tests"})
    check(proof["job"][field] == job[field], "Qualified source job differs in " + std::string(field) + ": " + name);
  const auto &closure = proof["unchanged_members"];
  const auto &header = source["header"].asString();
  check(closure.isMember(header) && proof["revision"] == source["revision"] &&
            proof["archive_sha256"] == source["archive_sha256"],
        "Qualified source proof omits the pinned implementation: " + name);
  const auto bundle = package / "bundle";
  for (const auto &member : closure.getMemberNames()) {
    const auto hash = closure[member][1];
    check(hash.isString() && files["original/" + member] == hash &&
              digest(project_file(bundle, member)) == hash.asString(),
          "Qualified source closure changed: " + member);
  }
  // The emitter stages headers/ even when the provenance names providers/.
  const auto effective = project_file(bundle, "headers/" + binding["header"].asString());
  check(digest(effective) == binding["header_sha256"].asString(),
        "Compiled header differs from the qualified source: " + name);
  const auto ordinary = load(archive / "integration.json")["staged"];
  const auto &chain = ordinary["chain"];
  check(chain.isArray() && std::count(chain.begin(), chain.end(), J(name)) == 1 &&
            ordinary["cases"].isArray() && !ordinary["cases"].empty() &&
            ordinary["program_sha256"].isString() &&
            ordinary["program_sha256"] == tested["programs_sha256"]["staged"],
        "Qualified binding lacks sealed ordinary replay evidence: " + name);
}
} // namespace

J verify_qualified_binding_evidence(const Path &package, const Path &archive, const Path &registry,
                                    const J &reviewed, const std::string &regular_pin) {
  const auto &key = reviewed["key"];
  const auto name = key["binding_id"].asString();
  const bool listing = std::find(qualified_archives.begin(), qualified_archives.end(), name) != qualified_archives.end();
  const auto path = retained_import_path(reviewed);
  const auto manifest_pin = digest(archive / "manifest.json");
  const auto manifest = load(archive / "manifest.json"), pins = manifest["files"];
  auto files = tree_hashes(archive);
  files.removeMember("manifest.json");
  check(files == pins && manifest["schema"] == "unllm.binding-qualification-stage/1" &&
            manifest["catalog_sha256"].asString() == regular_pin &&
            manifest["active_manifest_sha256"] == base_hash && !files.isMember("domain.json"),
        "Qualification manifest differs from the pinned regular catalog: " + name);
  const auto proof = load(archive / "source.json");
  const auto &raw = proof[listing && proof.isMember("zip_binding") ? "zip_binding" : "binding"];
  const auto bundle = package / "bundle";
  const auto legacy = load(bundle / "providers/contracts.json")["providers"];
  auto binding = file_binding_identity(raw, bundle);
  binding["contract_sha256"] = pins["contract.json"];
  binding["qualification"] = "ordinary-emission-tested";
  check(binding["key"] == key && binding["logical_id"] == reviewed["logical_id"] &&
            binding["binding_sha256"] == reviewed["binding_sha256"] &&
            manifest["binding_id"] == binding["logical_id"] &&
            std::count(legacy.begin(), legacy.end(), raw) == 1 &&
            raw["effect"].isString() && !raw.isMember("when") &&
            (raw["args"].isNull() || raw["args"] == array()),
        "Qualification differs from its exact parameter-free binding: " + name);
  const auto payload = load(archive / "payload.json");
  check(payload == object({{"schema", "unllm.staged-binding-qualifications/1"},
                           {"catalog_sha256", regular_pin}, {"contract_file", "contract.json"},
                           {"qualified_logical_id", binding["logical_id"]},
                           {"bindings", array({binding})}}),
        "Qualification payload differs from its exact binding: " + name);
  verify_binding_records(archive, payload["bindings"]);

  const auto contract = load(archive / "contract.json");
  validate(contract, load(package / "contract.schema.json"));
  const auto &source = contract["source"], &iface = contract["interface"], &source_id = source["id"];
  const auto approval = approved_source_entry(load(registry), source_id);
  const auto original = approved_source_entry(load(archive / "sources.json"), source_id);
  const auto header = source["header"].asString();
  check(approval == original && proof["source_id"] == source_id &&
            source["source_registry_sha256"] == files["sources.json"] &&
            source["archive_sha256"] == approval["sha256"] && source["revision"] == approval["revision"] &&
            source["implementation_sha256"] == binding["header_sha256"] &&
            files["original/" + header] == binding["header_sha256"] &&
            approval["rights"]["notice_sha256"].isString() &&
            files["notices/project-LICENSE"] == approval["rights"]["notice_sha256"],
        "Source approval differs from the pinned qualification: " + name);
  check(contract["provider_id"] == key["component_id"] && contract["capability_id"] == binding["effect"] &&
            iface["callable"] == binding["call"] && iface["structural_input"] == key["from"] &&
            iface["structural_output"] == key["to"] && iface["parameters"] == object() &&
            contract["qualification"]["level"] == binding["qualification"] &&
            contract["fingerprint"]["suite_sha256"] == files["spec.json"] &&
            contract["fingerprint"]["observations_sha256"] == files["standalone.json"],
        "Contract differs from the exact binding or fixture: " + name);
  const auto tested = load(archive / "tested-programs.json");
  check(tested["verdict"] == "passed", "Binding qualification did not pass: " + name);
  for (const std::string field : {"spec", "environment", "standalone", "integration"})
    check(tested[field + "_sha256"].isString() && tested[field + "_sha256"] == files[field + ".json"],
          "Qualification test receipt differs: " + name + "/" + field);
  for (const auto *field : {"independent", "integration"})
    check(files.isMember(contract["qualification"][field].asString()), "Missing qualification evidence: " + name);
  for (const auto &claim : contract["claims"])
    for (const auto &evidence : claim["evidence"])
      check(files.isMember(evidence.asString()), "Missing claim evidence: " + name);
  if (listing)
    check_archive_scope(archive, binding, raw, approval, files, source);
  else
    check_direct_scope(package, archive, registry, binding, proof, files, source, tested);
  return object({{"binding", binding}, {"contract", path + "/contract.json"},
                 {"source_registry", path + "/sources.json"}, {"manifest", path + "/manifest.json"},
                 {"manifest_sha256", manifest_pin}});
}

J qualified_binding_entry(const Path &package, const J &reviewed, const std::string &regular_pin) {
  const auto archive = project_file(package, retained_import_path(reviewed));
  return verify_qualified_binding_evidence(package, archive, package / qualified_registry, reviewed, regular_pin);
}

J build_qualified_projections(const Path &package, const Path &scratch, const J &document) {
  const auto &records = document["records"];
  write(package / qualified_records, document);
  add_exact_binding_table(package / database, binding_rows(records));
  fs::create_directories(package / lexical);
  fs::copy_file(package / "packs/brickcontracts" / shard, package / lexical / shard);
  {
    Database db(package / lexical / shard);
    db.script("BEGIN; DELETE FROM passages; DELETE FROM docs; UPDATE meta SET value='qualified-bindings' WHERE key='name'");
    db.insert("UPDATE meta SET value=? WHERE key='passages'", {std::to_string(records.size())});
    unsigned pid = 0;
    for (const auto &entry : records) {
      const auto &row = entry["binding"];
      const auto contract = load(project_file(package, entry["contract"].asString()));
      const auto id = std::to_string(++pid);
      db.insert("INSERT INTO docs VALUES(?,?,?,'brick-miner',?)",
                {id, row["key"]["binding_id"].asString(), lexical_target(row),
                 contract["facets"]["license"][0u].asString()});
      db.insert("INSERT INTO passages VALUES(?,'contract',?,?,'behavior',0)",
                {id, contract["description"].asString(), id});
    }
    db.script("COMMIT");
  }
  const auto reference = tantivy_reference(), reader = scratch / "qualified-query";
  const auto cross = load(package / "cross-check.json");
  const auto indexer_pin = digest(reference / "unllm_index");
  check(indexer_pin == cross["tantivy_binary"].asString(), "Qualified view requires the parent Tantivy indexer");
  run({"env", "-u", "HOME", reference / "unllm_index", package / lexical, "--threads", "1", "--heap-mb", "32"});
  auto proof = check_lexical_hits(package, reader, reference, records);
  fs::create_directory(package / facts);
  fs::copy_file(v5_root() / "qualified-binding-rules.dl", package / rules);
  check(digest(package / rules) == rules_pin, "Qualified binding rules differ from version 1");
  for (const auto &[name, lines] : relations(records))
    if (name.ends_with(".facts"))
      save(package / facts / name, join(lines, "\n") + "\n");
  const auto souffle = main_repo / ".deps/bin/souffle";
  run({souffle, "-F", package / facts, "-D", package / facts, package / rules});
  proof["tantivy_indexer_sha256"] = indexer_pin;
  proof["souffle_launcher_sha256"] = digest(souffle);
  build_qualified_categories(package, records);
  return proof;
}

J review_qualified_projections(const Path &package, const Path &scratch) {
  const auto document = load(package / qualified_records);
  const auto &records = document["records"];
  verify_exact_binding_table(package / database, binding_rows(records));
  check_lexical_shard(package, records);
  auto proof = check_lexical_hits(package, scratch / "qualified-query", tantivy_reference(), records);
  const auto deduced = scratch / "qualified-deduced";
  fs::create_directory(deduced);
  const auto souffle = main_repo / ".deps/bin/souffle";
  run({souffle, "-F", package / facts, "-D", deduced, package / rules});
  auto output = object();
  for (const auto &[name, lines] : relations(records)) {
    if (!name.ends_with(".csv"))
      continue;
    check(lines == lines_of(deduced / name), "Fresh qualified relation differs: " + name);
    output[name] = sha(join(lines, "\n") + "\n");
  }
  proof["records"] = records;
  proof["records_sha256"] = digest(package / qualified_records);
  proof["souffle_relations_sha256"] = output;
  proof["souffle_launcher_sha256"] = digest(souffle);
  if (load(package / "manifest.json")["interfaces"].isMember("category_discovery"))
    proof["category_discovery"] = review_category_discovery(package, scratch);
  return proof;
}

J verify_qualified_bindings(const Path &package, const J &manifest) {
  const auto &view = manifest["interfaces"]["qualified_bindings"], &files = manifest["files"];
  const auto &category = manifest["interfaces"]["category_coverage"];
  const bool categories = !category.isNull();
  const auto &discovery_view = manifest["interfaces"]["category_discovery"];
  const bool discovery = !discovery_view.isNull();
  check(!discovery || (categories && (discovery_view == category_discovery_interface() ||
                                      discovery_view == category_discovery_interface(false))),
        "Category discovery requires the versioned qualified coverage interface");
  if (view.isNull()) {
    check(!categories && !files.isMember(qualified_coverage_parent) &&
              !files.isMember(qualified_compatibility_coverage), "Category coverage requires exact qualified bindings");
    for (const auto &path : files.getMemberNames())
      check(!qualified_member(path) && !category_discovery_member(path),
            "Qualified projection files require an opt-in interface");
    Database db(package / database, true);
    check(db.query("SELECT name FROM sqlite_schema WHERE name IN ('binding','binding_category','binding_facet') OR name GLOB 'category_*'").empty(),
          "Qualified binding table requires an opt-in interface");
    return manifest;
  }
  check(view == qualified_binding_interface(), "Unknown qualified binding interface");
  const bool current_coverage = category == qualified_category_interface();
  check(categories ? current_coverage || category == qualified_category_interface(true) :
                     !files.isMember(qualified_coverage_parent) && !files.isMember(qualified_compatibility_coverage),
        "Unknown or undeclared qualified category interface");
  const auto parent = load(package / qualified_parent);
  auto parent_header = parent, header = manifest;
  const auto prior_files = parent["files"];
  parent_header.removeMember("files");
  header.removeMember("files");
  header["interfaces"].removeMember("qualified_bindings");
  header["interfaces"].removeMember("category_coverage");
  header["interfaces"].removeMember("category_discovery");
  check(header == parent_header, "Qualified view changed inherited manifest metadata");
  for (const auto &member : prior_files.getMemberNames())
    if (member != database.generic_string() && !(categories && member == "coverage.json"))
      check(files[member] == prior_files[member], "Qualified view changed inherited file: " + member);
  check_compatibility_db(package, parent, categories, discovery);

  const auto record = load(package / qualified_records);
  const auto &entries = record["records"];
  const auto regular_pin = load(package / retained_import_record)["parent_sha256"].asString();
  auto names = qualified_archives;
  if (record.isMember("review_batches")) {
    const auto &selections = record["review_batches"];
    const auto registry = load(package / qualified_registry);
    check(selections.isArray() && !selections.empty(), "Invalid qualified review batch list");
    for (const auto &selection : selections) {
      check(selection.isString() && !selection.asString().empty(), "Invalid qualified review batch");
      for (const auto &member : reviewed_import_members(registry["qualified_review_batches"], selection.asString())) {
        check(member.isObject() && member.size() == 1 && member["binding_id"].isString(),
              "Qualified review requires an approved direct binding");
        names.push_back(member["binding_id"].asString());
      }
    }
  }
  check(record["schema"] == version && entries.isArray() && entries.size() == names.size() &&
            std::set<std::string>(names.begin(), names.end()).size() == names.size(),
        "Invalid qualified binding record set");
  std::set<std::string> archives;
  for (Json::ArrayIndex i = 0; i < entries.size(); ++i) {
    const auto &entry = entries[i], &binding = entry["binding"];
    check(binding["key"]["binding_id"].asString() == names[i] &&
              entry == qualified_binding_entry(package, binding, regular_pin),
          "Qualified binding record differs from the original evidence: " + names[i]);
    archives.insert(retained_import_path(binding) + "/");
  }
  for (const auto &member : files.getMemberNames())
    check(prior_files.isMember(member) || qualified_member(member) ||
              (categories && member == qualified_coverage_parent) ||
              (current_coverage && member == qualified_compatibility_coverage) ||
              (discovery && category_discovery_member(member)) ||
              std::any_of(archives.begin(), archives.end(), [&](const auto &prefix) {
                return member.starts_with(prefix);
              }),
          "Unexpected qualified view member: " + member);
  verify_exact_binding_table(package / database, binding_rows(entries));
  check_lexical_shard(package, entries);
  check(digest(package / rules) == rules_pin, "Qualified binding rules differ from version 1");
  for (const auto &[name, lines] : relations(entries))
    check(lines == lines_of(package / facts / name),
          "Qualified binding logical projection differs from its contract: " + name);
  if (categories)
    verify_qualified_categories(package, parent, entries, category, discovery_view);
  return parent;
}
} // namespace v5
