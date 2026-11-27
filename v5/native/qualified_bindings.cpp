#include "qualified_bindings.hpp"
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

void check_compatibility_db(const Path &package, const J &parent) {
  const auto prior_file = package / qualified_prior_db;
  check(digest(prior_file) == parent["files"][database.generic_string()].asString(),
        "Compatibility database does not match the pinned parent");
  Database prior(prior_file, true), current(package / database, true);
  prior.script("PRAGMA trusted_schema=OFF");
  current.script("PRAGMA trusted_schema=OFF");
  const auto schema = "SELECT type,name,sql FROM sqlite_schema WHERE tbl_name!='binding' ORDER BY 1,2,3";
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

J qualified_archive_entry(const Path &package, const J &reviewed, const std::string &regular_pin) {
  const auto &key = reviewed["key"];
  const auto name = key["binding_id"].asString();
  check(std::find(qualified_archives.begin(), qualified_archives.end(), name) != qualified_archives.end(),
        "Unknown archive listing binding");
  const auto path = retained_import_path(reviewed);
  const auto archive = project_file(package, path);
  const auto manifest_pin = digest(archive / "manifest.json");
  const auto manifest = load(archive / "manifest.json"), pins = manifest["files"];
  auto files = tree_hashes(archive);
  files.removeMember("manifest.json");
  check(files == pins && manifest["schema"] == "unllm.binding-qualification-stage/1" &&
            manifest["catalog_sha256"].asString() == regular_pin &&
            manifest["active_manifest_sha256"] == base_hash && !files.isMember("domain.json"),
        "Archive qualification manifest differs from the pinned regular catalog");
  const auto proof = load(archive / "source.json");
  const auto &raw = proof[proof.isMember("zip_binding") ? "zip_binding" : "binding"];
  const auto bundle = package / "bundle";
  const auto legacy = load(bundle / "providers/contracts.json")["providers"];
  auto binding = file_binding_identity(raw, bundle);
  binding["contract_sha256"] = pins["contract.json"];
  binding["qualification"] = "ordinary-emission-tested";
  const bool zip = name.ends_with("_zip");
  const bool regular_files = name.starts_with("archive_files");
  check(binding["key"] == key && binding["logical_id"] == reviewed["logical_id"] &&
            binding["binding_sha256"] == reviewed["binding_sha256"] &&
            manifest["binding_id"] == binding["logical_id"] &&
            std::count(legacy.begin(), legacy.end(), raw) == 1 &&
            key["component_id"] == (regular_files ? "x42" : "x41") &&
            raw["effect"] == (regular_files ? "archive_files" : "archive_members") &&
            raw["call"] == (regular_files ? "bricks::archives::names<AE_IFREG>" : "bricks::archives::names<>") &&
            raw["header"] == "archive_ops.hpp" && raw["args"] == array() && !raw.isMember("when") &&
            key["from"] == (zip ? "in:application/zip" : "in:application/x-tar") && key["to"] == "strings",
        "Archive qualification differs from its exact MIME binding");
  const auto payload = load(archive / "payload.json");
  check(payload == object({{"schema", "unllm.staged-binding-qualifications/1"},
                           {"catalog_sha256", regular_pin}, {"contract_file", "contract.json"},
                           {"qualified_logical_id", binding["logical_id"]},
                           {"bindings", array({binding})}}),
        "Archive qualification payload differs from its exact binding");
  verify_binding_records(archive, payload["bindings"]);

  const auto contract = load(archive / "contract.json");
  validate(contract, load(package / "contract.schema.json"));
  const auto &source = contract["source"], &iface = contract["interface"];
  const auto approval = approved_source_entry(load(package / qualified_registry), J(archive_source));
  const auto original = approved_source_entry(load(archive / "sources.json"), J(archive_source));
  const auto runtime = load(archive / "environment.json")["linked_libarchive_sha256"];
  const auto expected_runtime = approval["runtime"]["files"]["usr/lib/libarchive.so.13.8.11"];
  check(approval == original && source["id"] == archive_source && proof["source_id"] == archive_source &&
            source["source_registry_sha256"] == files["sources.json"] &&
            source["archive_sha256"] == approval["sha256"] && source["revision"] == approval["revision"] &&
            source["header"] == "headers/archive_ops.hpp" && source["implementation_sha256"] == binding["header_sha256"] &&
            files["original/headers/archive_ops.hpp"] == binding["header_sha256"] &&
            files["notices/project-LICENSE"] == approval["rights"]["notice_sha256"] &&
            files["notices/BSD-2-Clause.txt"] == approval["runtime"]["files"]["usr/share/licenses/libarchive/BSD-2-Clause.txt"] &&
            files["notices/BSD-4-Clause-UC.txt"] == approval["runtime"]["files"]["usr/share/licenses/libarchive/BSD-4-Clause-UC.txt"] &&
            expected_runtime.isString() && runtime == expected_runtime,
        "Archive source or runtime approval differs from the pinned qualification");
  check(contract["provider_id"] == key["component_id"] && contract["capability_id"] == binding["effect"] &&
            iface["callable"] == binding["call"] && iface["structural_input"] == key["from"] &&
            iface["structural_output"] == key["to"] && iface["parameters"] == object() &&
            contract["qualification"]["level"] == binding["qualification"] &&
            contract["fingerprint"]["suite_sha256"] == files["spec.json"] &&
            contract["fingerprint"]["observations_sha256"] == files["standalone.json"],
        "Archive contract differs from the exact binding or fixture");
  const auto tested = load(archive / "tested-programs.json");
  check(tested["verdict"] == "passed", "Archive qualification did not pass");
  for (const std::string field : {"spec", "environment", "standalone", "integration"})
    check(tested[field + "_sha256"] == files[field + ".json"], "Archive test receipt differs: " + field);
  for (const auto *field : {"independent", "integration"})
    check(files.isMember(contract["qualification"][field].asString()), "Missing archive qualification evidence");
  for (const auto &claim : contract["claims"])
    for (const auto &evidence : claim["evidence"])
      check(files.isMember(evidence.asString()), "Missing archive claim evidence");
  return object({{"binding", binding}, {"contract", path + "/contract.json"},
                 {"source_registry", path + "/sources.json"}, {"manifest", path + "/manifest.json"},
                 {"manifest_sha256", manifest_pin}});
}

J build_qualified_projections(const Path &package, const Path &scratch, const J &records) {
  write(package / qualified_records, object({{"schema", version}, {"records", records}}));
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
  return proof;
}

J verify_qualified_bindings(const Path &package, const J &manifest) {
  const auto &view = manifest["interfaces"]["qualified_bindings"], &files = manifest["files"];
  if (view.isNull()) {
    for (const auto &path : files.getMemberNames())
      check(!qualified_member(path), "Qualified projection files require an opt-in interface");
    Database db(package / database, true);
    check(db.query("SELECT name FROM sqlite_schema WHERE name='binding'").empty(),
          "Qualified binding table requires an opt-in interface");
    return manifest;
  }
  check(view == qualified_binding_interface(), "Unknown qualified binding interface");
  const auto parent = load(package / qualified_parent);
  auto parent_header = parent, header = manifest;
  const auto prior_files = parent["files"];
  parent_header.removeMember("files");
  header.removeMember("files");
  header["interfaces"].removeMember("qualified_bindings");
  check(header == parent_header, "Qualified view changed inherited manifest metadata");
  for (const auto &member : prior_files.getMemberNames())
    if (member != database.generic_string())
      check(files[member] == prior_files[member], "Qualified view changed inherited file: " + member);
  check_compatibility_db(package, parent);

  const auto record = load(package / qualified_records);
  const auto &entries = record["records"];
  const auto regular_pin = load(package / retained_import_record)["parent_sha256"].asString();
  check(record["schema"] == version && entries.isArray() && entries.size() == qualified_archives.size(),
        "Invalid qualified archive record set");
  std::set<std::string> archives;
  for (Json::ArrayIndex i = 0; i < entries.size(); ++i) {
    const auto &entry = entries[i], &binding = entry["binding"];
    check(binding["key"]["binding_id"].asString() == qualified_archives[i] &&
              entry == qualified_archive_entry(package, binding, regular_pin),
          "Qualified archive record differs from the original evidence");
    archives.insert(retained_import_path(binding) + "/");
  }
  for (const auto &member : files.getMemberNames())
    check(prior_files.isMember(member) || qualified_member(member) ||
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
  return parent;
}
} // namespace v5
