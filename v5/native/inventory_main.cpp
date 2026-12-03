#include "queue.hpp"
#include "declaration_rank.hpp"
#include "digest_nomination.hpp"
#include "measurement_discovery.hpp"
#include "migration_assets.hpp"
#include "migration_reports.hpp"
#include "numeric_demand.hpp"
#include "picker_inventory.hpp"
#include "qualified_bindings.hpp"
#include "reviewed_batch.hpp"
#include "run_relation_review.hpp"
#include "typed_reader_import.hpp"
#include "utc_family.hpp"
#include <algorithm>
#include <iostream>
#include <memory>
#include <sstream>

// Read only unpacked catalog metadata. A discovered occurrence has no authority
// to activate a provider, including when its descriptive row matches a trial.
using namespace v5;
namespace {
using Locations = std::map<Path, std::set<std::string>>;
const Strings metadata_names = {"catalog.json", "components.json",
                                "providers/contracts.json",
                                "providers/library.json"};
const Strings picker_names = {"catalog.json", "payloads.json", "provenance.json"};
Locations locations() {
  auto paths =
      run({"rg", "--files", "--hidden", "--no-ignore", "--null", "-g",
           "catalog.json", "-g", "components.json", "-g",
           "**/providers/contracts.json", "-g", "**/providers/library.json",
           "-g", "!**/.git/**", "-g", "!**/v5-eval-private-*/**",
           volume / "unllm", main_repo / "experiments/boilerplate"},
          {.seconds = 180});
  std::istringstream input(paths);
  std::map<Path, std::set<std::string>> dirs;
  for (std::string f; std::getline(input, f, '\0');) {
    Path path = f;
    auto dir = path.parent_path();
    if (path.filename() == "contracts.json" ||
        path.filename() == "library.json")
      dir = dir.parent_path();
    dirs[dir].insert(path.lexically_relative(dir).generic_string());
  }
  return dirs;
}
bool under(const Path &path, const Path &dir) {
  auto rel = path.lexically_relative(dir);
  return !rel.empty() && *rel.begin() != "..";
}
bool picker_document(const std::string &name) {
  return name == "payloads.json" || name == "provenance.json";
}
bool legacy_companion(const std::string &name) {
  return name == "payloads.sha256" || name == "sources.json" || name == "reviews.json" ||
         name == "library.txt" || name == "frozen.sha256" || name == "provenance.txt" || name == "replay.txt";
}

struct LegacyInput {
  std::string format;
  J pins;
  Path alias_target;
  std::map<std::string, std::string> documents;
};
using LegacyScope = std::map<Path, LegacyInput>;

LegacyScope legacy_inputs(const Path &file, const std::string &pin) {
  check_corpus(file);
  const auto raw = bytes(file);
  check(sha(raw) == pin, "Legacy inventory scope pin mismatch");
  const auto scope = parse(raw);
  check(scope["schema"] == "unllm.legacy-inventory-scope/1" && scope["sources"].isArray(),
        "Unsupported legacy inventory scope");
  LegacyScope inputs;
  for (const auto &item : scope["sources"]) {
    const auto format = item["format"].asString();
    if (format != "picker_archive_alias" && format != "frozen_blocks" && format != "emitter_library")
      continue;
    const auto location = item["path"].asString();
    check_inventory_relative(location);
    const auto dir = project_file(volume / "unllm", location);
    const auto &pins = item["pins"];
    check(pins.isObject() && !pins.empty(), "Missing legacy input pins: " + location);
    LegacyInput input{format, pins, {}, {}};
    for (const auto &name : pins.getMemberNames()) {
      const auto content = bytes(inventory_asset(dir, name, "legacy " + format + " input"));
      check(pins[name] == sha(content), "Changed legacy " + format + " input: " + (dir / name).string());
      input.documents.emplace(name, content);
    }
    if (format == "picker_archive_alias") {
      const auto target = item["alias_target"].asString();
      check_inventory_relative(target);
      input.alias_target = project_file(volume / "unllm", target);
    }
    check(inputs.emplace(dir, std::move(input)).second, "Repeated legacy inventory location: " + location);
  }
  check(!inputs.empty(), "Legacy inventory scope has no supported additional formats");
  return inputs;
}

struct PickerInput {
  Path library;
  J documents = object();
};

PickerInput picker_input(const Path &file, const std::string &pin, const std::string &candidate_pin) {
  check_corpus(file);
  const auto raw = bytes(file);
  check(sha(raw) == pin, "Picker inventory input manifest pin mismatch");
  const auto input = parse(raw);
  const auto &docs = input["documents"];
  check(input["schema"] == "unllm.picker-inventory-input/1" && input["candidate_sha256"] == candidate_pin &&
            docs.isObject() && docs.size() == picker_names.size(),
        "Picker inventory input does not belong to the candidate");
  for (const auto &name : picker_names)
    check(docs[name].isString(), "Missing picker input manifest pin: " + name);
  return {project_file(volume / "unllm", input["library_path"].asString()), docs};
}

using TemplateScope = std::map<Path, J>;
TemplateScope template_input(const Path &file, const std::string &pin, const std::string &candidate_pin) {
  check_corpus(file);
  const auto raw = bytes(file);
  check(sha(raw) == pin, "Template inventory input manifest pin mismatch");
  const auto input = parse(raw);
  const auto &catalogs = input["catalogs"];
  check(input["schema"] == "unllm.template-inventory-input/1" && input["candidate_sha256"] == candidate_pin &&
            catalogs.isObject() && !catalogs.empty(), "Template inventory input does not belong to the candidate");
  TemplateScope scope;
  for (const auto &name : catalogs.getMemberNames()) {
    check_inventory_relative(name);
    const auto dir = project_file(volume / "unllm", name);
    const auto &pins = catalogs[name];
    check(inventory_hex_pin(pins["catalog_sha256"], 64) && pins["files"].isObject() && !pins["files"].empty(),
          "Missing template catalog or asset pins: " + name);
    for (const auto &asset : pins["files"].getMemberNames()) {
      check_inventory_relative(asset);
      check(inventory_hex_pin(pins["files"][asset], 64), "Invalid template input asset pin: " + asset);
    }
    check(scope.emplace(dir, pins).second, "Repeated template catalog location: " + name);
  }
  return scope;
}

struct TemplateFiles {
  J origin, templates;
  std::string license_path, license_pin;
  std::string identity() const {
    return compact_hash(object({{"schema", "unllm.template-package-implementation/1"}, {"origin", origin},
        {"templates", templates}, {"license", object({{"path", license_path}, {"sha256", license_pin}})}}));
  }
  std::vector<Strings> rows() const {
    std::vector<Strings> rows{{"license", license_path, license_pin}};
    for (const auto &path : templates.getMemberNames())
      rows.push_back({"template", path, templates[path].asString()});
    return rows;
  }
};

TemplateFiles template_files(const Path &dir, const J &entry) {
  const auto id = entry["id"].asString();
  check_inventory_relative(id);
  check(Path(id).filename() == id && fs::is_directory(fs::symlink_status(dir / id)) &&
            entry["files"].isArray() && !entry["files"].empty() && entry["license_file"].isString() &&
            entry["repository"].isString() && !entry["repository"].asString().empty() &&
            inventory_hex_pin(entry["revision"], 40) && inventory_hex_pin(entry["source_archive_sha256"], 64),
        "Missing template package directory or declared origin: " + (dir / id).string());
  auto assets = object();
  for (const auto &file : entry["files"]) {
    const auto name = file.asString(), relative = id + "/" + name;
    check(file.isString() && !assets.isMember(relative), "Invalid or repeated template file for " + id);
    check_inventory_relative(name);
    assets[relative] = digest(inventory_asset(dir / id, name, "template asset"));
  }
  const auto license = entry["license_file"].asString();
  check(!assets.isMember(license), "Template and license declare the same path: " + license);
  return {object({{"repository", entry["repository"]}, {"revision", entry["revision"]},
                  {"source_archive_sha256", entry["source_archive_sha256"]}, {"derived_from", entry["derived_from"]}}),
          assets, license, digest(inventory_asset(dir, license, "template license"))};
}

struct Frozen {
  Path directory;
  std::string pin;
  Database db;
  bool template_assets;
  static Path checked(const Path &dir, const std::string &pin) {
    check_corpus(dir);
    auto path = project_file(dir, "ledger.sqlite");
    check(digest(path) == pin, "frozen ledger pin mismatch");
    return path;
  }
  Frozen(const Path &dir, const std::string &hash)
      : directory(dir), pin(hash), db(checked(dir, hash), true) {
    db.script("PRAGMA trusted_schema=OFF; BEGIN");
    template_assets = !db.query("SELECT name FROM sqlite_master WHERE type='table' AND name='template_file'").empty();
  }
  Locations locations_for(const Path &stage, const Path &base) {
    auto active = db.query("SELECT path,legacy_manifest_sha256 FROM generation "
                           "WHERE role='active legacy'");
    check(active == std::vector<Strings>{{base, base_hash}},
          "frozen active generation differs");
    Locations dirs;
    for (const auto &r : db.query(
             "SELECT generation,path FROM input ORDER BY generation,path")) {
      Path dir = r[0], path = r[1];
      auto name = path.lexically_relative(dir).generic_string();
      check((under(dir, volume / "unllm") ||
             under(dir, main_repo / "experiments/boilerplate")) &&
                (std::find(metadata_names.begin(), metadata_names.end(), name) !=
                     metadata_names.end() || picker_document(name) || legacy_companion(name)),
            "unsupported frozen inventory location");
      dirs[dir].insert(name);
    }
    if (!dirs.contains(stage))
      for (const auto &name : metadata_names)
        if (fs::is_regular_file(stage / name))
          dirs[stage].insert(name);
    return dirs;
  }
  J document_pins(const Path &dir, const Strings &names) {
    auto pins = object();
    for (const auto &name : names) {
      const auto rows = db.query("SELECT bytes_sha256 FROM input WHERE path=?", {dir / name});
      if (!rows.empty())
        pins[name] = rows.front()[0];
    }
    return pins;
  }
};
std::string implementation(const Path &dir, const J &row,
                           const std::string &kind) {
  if (!row.isObject() || !row["header"].isString())
    return {};
  auto name = row["header"].asString();
  if (name.empty() || Path(name).is_absolute())
    return {};
  std::vector<Path> candidates;
  if (kind == "binding")
    candidates.push_back(dir / "providers" / name);
  candidates.push_back(dir / "headers" / name);
  if (kind == "class")
    candidates.push_back(dir / "include" / name);
  if (kind == "component" && row["source"].isString())
    candidates.push_back(dir / row["source"].asString());
  for (const auto &candidate : candidates) {
    if (!fs::is_regular_file(candidate))
      continue;
    auto path = fs::canonical(candidate);
    if (under(path, dir) ||
        (under(dir, main_repo / "experiments/boilerplate") &&
         under(path, main_repo / "experiments/boilerplate")))
      return digest(path);
  }
  return {};
}
struct Qualified {
  J binding, contract;
  std::string contract_hash;
  J provenance;
};
std::vector<Qualified> admitted(const Path &pack, const std::string &pin) {
  const auto bundle = pack / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  const auto manifest = load(pack / "manifest.json");
  std::vector<Qualified> entries;
  for (const auto &c : load(pack / "contracts.json")) {
    auto iface = c["interface"];
    entries.push_back({select_binding(rows, c["capability_id"].asString(),
                                      c["provider_id"].asString(),
                                      iface["structural_input"].asString(),
                                      iface["structural_output"].asString()),
                       c, sha(dump(c)), {}});
  }
  if (manifest["interfaces"].isMember("library_class")) {
    auto lib = load(bundle / "providers/library.json");
    for (const auto &c : load(pack / "class-contracts.json"))
      for (const auto &cl : lib["classes"])
        if (cl["brick"] == c["provider_id"])
          entries.push_back({cl, c, sha(dump(c)), {}});
  }
  // verify() has already checked the sealed opt-in view and its source evidence.
  // Join its exact key to the raw occurrence instead of selecting by effect.
  const auto &view = manifest["interfaces"]["qualified_bindings"];
  if (!view.isNull()) {
    const auto records_path = view["records"].asString();
    const auto payload = bytes(project_file(pack, records_path));
    const auto records_hash = sha(payload);
    check(manifest["files"][records_path] == records_hash,
          "Opt-in records changed during ledger import");
    const auto records = parse(payload)["records"];
    for (const auto &entry : records) {
      const auto &binding = entry["binding"], &key = binding["key"];
      const auto name = key["binding_id"].asString();
      const auto matches = [&](const J &row) {
        return row["brick"] == key["component_id"] && row["id"] == key["binding_id"] &&
               row["from"] == key["from"] && row["to"] == key["to"];
      };
      const auto raw = std::find_if(rows.begin(), rows.end(), matches);
      check(raw != rows.end() && std::count_if(rows.begin(), rows.end(), matches) == 1,
            "Opt-in ledger binding has no unique raw row: " + name);
      const auto contract_bytes = bytes(project_file(pack, entry["contract"].asString()));
      const auto contract_hash = sha(contract_bytes);
      const auto contract = parse(contract_bytes);
      auto exact = file_binding_identity(*raw, bundle);
      exact["contract_sha256"] = contract_hash;
      exact["qualification"] = contract["qualification"]["level"];
      check(exact == binding &&
                contract["source"]["implementation_sha256"] == exact["header_sha256"],
            "Opt-in ledger binding, header or contract digest differs: " + name);
      auto provenance = entry;
      provenance["schema"] = "unllm.migration-opt-in-provenance/1";
      provenance["view"] = "opt-in";
      provenance["package_sha256"] = pin;
      provenance["records"] = records_path;
      provenance["records_sha256"] = records_hash;
      provenance["source_registry_sha256"] = contract["source"]["source_registry_sha256"];
      entries.push_back({*raw, contract, contract_hash, std::move(provenance)});
    }
  }
  return entries;
}
struct Snapshot {
  Database &db;
  const Path base, pack, out;
  const std::vector<Qualified> qualified;
  Frozen *prior;
  const TemplateScope &template_scope;
  size_t frozen_headers = 0;
  const J evidence = load(pack / "evidence/integration.json");
  const J registry = load(pack / "sources.json");
  void record(const std::string &file, unsigned ordinal, const Path &dir,
              const std::string &kind, const J &row,
              const std::string &header, const std::string &asset_identity = {}) {
    const auto field = [&](const std::string &name) {
      return row.isObject() && row[name].isString() ? row[name].asString()
                                                    : std::string{};
    };
    auto id = kind == "class" ? field("brick") : field("id"),
         brick = field("brick");
    const auto bytes = dump(row), row_pin = sha(bytes);
    const auto version = asset_identity.empty()
        ? sha(dump(array({kind, row_pin, header})))
        : compact_hash(array({kind == "template-package" ? "unllm.template-package-revision/1" :
                                                           "unllm.picker-card-revision/1", row_pin, asset_identity}));
    db.insert("INSERT OR IGNORE INTO revision VALUES(?,?,?,?,?,?,?,?,?,?)",
              {version, kind, id, brick, field("effect"), field("from"),
               field("to"), row_pin, header, bytes});
    J claims = object(), proof = object();
    std::string status = "legacy-only pending review", contract,
                contract_version,
                reason = "Legacy occurrence has not passed V5 qualification";
    if (kind == "template-package")
      reason = asset_identity.empty() ? "Unsupported template package catalog. Exact asset identity and review pending."
               : row["language"] == "cpp" ? "Template and license bytes inventoried. Rendering, dependencies, rights scope and independent construction qualification pending."
                                          : "Historical non-C++ template retained for inventory. Language outside the verified C++ route.";
    else if (kind == "library-role")
      reason = "Ordered legacy role, callable and implementation header verified. Semantic contracts, dependency closure "
               "and independent construction qualification pending.";
    else if (!asset_identity.empty())
      reason = "Picker payload and retained donor files verified. Rendering, dependency and rights scope, "
               "and independent construction qualification pending.";
    if (id.empty()) {
      status = "quarantined";
      reason = "Absent or unsupported identity";
    } else if ((kind == "binding" || kind == "class") && header.empty()) {
      status = "quarantined";
      reason = "Unresolved implementation header";
    } else if (kind == "binding" || kind == "class") {
      status = "structural inventory pending qualification";
      reason = "Semantic claims, complete dependency closure and independent "
               "qualification pending";
      if (dir == pack / "bundle" || dir == base)
        for (const auto &q : qualified) {
          const auto &c = q.contract;
          const bool opt_in = !q.provenance.isNull();
          if ((opt_in && dir != pack / "bundle") || q.binding != row ||
              header != c["source"]["implementation_sha256"].asString())
            continue;
          // Baseline receipts and unchanged dependency members are required to
          // extend the selected staged proof to the original occurrence.
          if (dir == base) {
            if (kind == "class") {
              auto tests = load(pack / "evidence/fifo-integration.json");
              check(!tests.empty(), "missing class baseline");
              for (const auto &t :
                   c["interface"]["value_types"].getMemberNames())
                check(!tests[t]["baseline"]["observations"].asString().empty(),
                      "missing class specialization baseline");
            } else if (evidence[c["capability_id"].asString()]["baseline"]
                               ["result"] != "passed")
              continue;
            const J &s = registry["sources"];
            J members;
            for (const auto &source : s)
              if (source["id"] == c["source"]["id"])
                members = source["members"];
            bool same = !members.empty();
            for (const auto &member : members.getMemberNames())
              same &= digest(project_file(dir, member)) ==
                      members[member][1].asString();
            if (!same)
              continue;
          }
          check(contract.empty(),
                "multiple staged proofs for one legacy binding");
          contract = q.contract_hash;
          contract_version = c["schema"].asString();
          status = "qualified in isolated stage";
          reason = "Independent and emitted-program evidence for this binding "
                   "in pinned review package";
          proof = c["qualification"];
          if (opt_in) {
            reason = "Exact opt-in qualification for this binding in pinned review package";
            proof["provenance"] = q.provenance;
          }
          for (const auto &k : c["claims"].getMemberNames())
            claims[k] = c["claims"][k]["status"];
        }
    }
    db.insert("INSERT INTO occurrence VALUES(?,?,?,?,?,?,?,?,?,?)",
              {file, std::to_string(ordinal), version, status, reason, contract,
               contract_version,
               contract.empty() ? "unassessed" : dump(claims, false),
               contract.empty() ? "" : dump(proof, false), "0"});
  }
  void retain_document(const Path &dir, const std::string &name, const std::string &raw,
                       const std::string &kind, std::size_t entries, const std::string &schema) {
    const auto hash = sha(raw);
    const auto retained = out / "metadata" / hash;
    if (!fs::exists(retained))
      save(retained, raw);
    db.insert("INSERT INTO input VALUES(?,?,?,?,?,?,?)",
              {dir / name, dir, hash, kind, std::to_string(entries), "", schema});
  }
  void inventory_picker(const Path &dir, const PickerInput &input, const LegacyInput *frozen = nullptr) {
    const std::string payload = frozen ? "payloads.sha256" : "payloads.json";
    const std::string provenance = frozen ? "sources.json" : "provenance.json";
    const Strings names{"catalog.json", payload, provenance};
    auto pins = prior ? prior->document_pins(dir, names) : object();
    if (frozen)
      for (const auto &name : names) {
        check(frozen->pins[name].isString() && (!pins.isMember(name) || pins[name] == frozen->pins[name]),
              "Frozen block input pin differs from the ledger: " + name);
        pins[name] = frozen->pins[name];
      }
    if (input.library == dir)
      for (const auto &name : picker_names) {
        check(!pins.isMember(name) || pins[name] == input.documents[name],
              "Picker manifest pin differs from frozen input: " + name);
        pins[name] = input.documents[name];
      }
    const auto picker = read_picker_inventory(dir, volume / "unllm", pins, frozen != nullptr);
    for (const auto &[name, raw] : picker.documents) {
      const auto *kind = name == "catalog.json" ? "card" :
                         name == payload ? "picker-payload-manifest" : "picker-provenance-manifest";
      retain_document(dir, name, raw, kind, name == "catalog.json" ? picker.cards.size() : 0,
          frozen ? "unllm.frozen-block-inventory/1" : "unllm.picker-library-inventory/1");
    }
    if (frozen && frozen->documents.contains("reviews.json"))
      retain_document(dir, "reviews.json", frozen->documents.at("reviews.json"), "picker-review-metadata", 0,
                      "unllm.frozen-block-inventory/1");
    const auto catalog = dir / "catalog.json";
    for (unsigned i = 0; i < picker.cards.size(); ++i) {
      const auto &card = picker.cards[i];
      const auto ordinal = std::to_string(i), id = card.row["id"].asString();
      record(catalog, i, dir, "card", card.row, "", card.implementation_sha256);
      db.insert("INSERT INTO picker_join VALUES(?,?,?,?,?,?,?,?,?)",
                {catalog, ordinal, dir / payload, dir / provenance, card.implementation_sha256,
                 card.payload_sha256, card.donor_sha256, dump(card.provenance["origin"], false),
                 dump(card.provenance["selector"], false)});
      for (const auto &name : card.payloads.getMemberNames())
        db.insert("INSERT INTO picker_file VALUES(?,?,?,?,?)",
                  {catalog, ordinal, "payload", "blocks/" + id + "/" + name, card.payloads[name].asString()});
      for (const auto &name : card.donors.getMemberNames())
        db.insert("INSERT INTO picker_file VALUES(?,?,?,?,?)",
                  {catalog, ordinal, "donor", name, card.donors[name].asString()});
    }
  }
  void inventory_picker_alias(const Path &dir, const LegacyInput &input) {
    const auto catalog = dir / "catalog.json", target = input.alias_target / "catalog.json";
    for (const auto *name : {"catalog.json", "provenance.json"}) {
      const auto canonical = db.query("SELECT bytes_sha256 FROM input WHERE path=?", {input.alias_target / name});
      check(input.documents.contains(name) && canonical.size() == 1 &&
                canonical.front()[0] == sha(input.documents.at(name)),
            "Picker alias differs from installed target: " + (dir / name).string());
    }
    const auto rows = db.query("SELECT j.ordinal,r.legacy_row,j.implementation_sha256 FROM picker_join j "
                               "JOIN occurrence o ON o.input=j.catalog_input AND o.ordinal=j.ordinal "
                               "JOIN revision r ON r.key=o.revision WHERE j.catalog_input=? ORDER BY j.ordinal", {target});
    const auto cards = parse(input.documents.at("catalog.json"));
    check(cards.isArray() && !cards.empty() && cards.size() == rows.size(), "Picker alias target has incomplete card joins");
    retain_document(dir, "catalog.json", input.documents.at("catalog.json"), "card", rows.size(), "unllm.picker-archive-alias/1");
    retain_document(dir, "provenance.json", input.documents.at("provenance.json"), "picker-provenance-manifest", 0,
                    "unllm.picker-archive-alias/1");
    for (unsigned i = 0; i < cards.size(); ++i) {
      const auto ordinal = std::to_string(i);
      check(rows[i][0] == ordinal && parse(rows[i][1]) == cards[i], "Picker alias card differs from installed revision");
      record(catalog, i, dir, "card", cards[i], "", rows[i][2]);
      db.insert("INSERT INTO picker_alias VALUES(?,?,?,?)", {catalog, ordinal, target, ordinal});
    }
  }
  void inventory_library(const Path &dir, const LegacyInput &input) {
    check(input.documents.contains("frozen.sha256") && input.documents.contains("provenance.txt"),
          "Emitter library lacks frozen checksum or provenance documents");
    const auto &frozen = input.documents.at("frozen.sha256"), &provenance = input.documents.at("provenance.txt");
    const auto pins = inventory_checksums(frozen);
    for (const auto &name : pins.getMemberNames())
      check(pins[name] == digest(inventory_asset(dir, name, "emitter library member")),
            "Changed emitter library member: " + (dir / name).string());
    check(pins.isMember("library.txt"), "Emitter library lacks a library.txt pin");
    const auto library = dir / "library.txt";
    const auto raw = bytes(inventory_asset(dir, "library.txt", "emitter library"));
    check(pins["library.txt"] == sha(raw), "Changed emitter library rows");
    auto roles = array();
    std::istringstream lines(raw);
    std::set<std::string> ids;
    for (std::string line; std::getline(lines, line);) {
      if (line.empty() || line.starts_with('#'))
        continue;
      std::istringstream row(line);
      std::string id, callable, header, packages, delimiter;
      check(bool(row >> id >> callable >> header >> packages >> delimiter) && delimiter == ":" &&
                ids.insert(id).second, "Invalid or ambiguous emitter library role: " + line);
      const auto member = "bricks/" + header;
      check(pins.isMember(member), "Emitter library header missing from frozen manifest: " + member);
      auto dependencies = array(), required_roles = array();
      if (packages != "-") {
        std::istringstream input(packages);
        for (std::string package; std::getline(input, package, ',');)
          dependencies.append(package);
      }
      for (std::string required; row >> required;)
        required_roles.append(required);
      roles.append(object({{"id", id}, {"call", callable}, {"header", member}, {"packages", dependencies},
          {"required_roles", required_roles}, {"line_sha256", sha(line)}, {"frozen_manifest_sha256", sha(frozen)},
          {"provenance_sha256", sha(provenance)}}));
    }
    check(!roles.empty(), "Emitter library has no roles");
    retain_document(dir, "library.txt", raw, "library-role", roles.size(), "unllm.legacy-emitter-library/1");
    retain_document(dir, "frozen.sha256", frozen, "library-checksums", 0, "unllm.legacy-emitter-library/1");
    retain_document(dir, "provenance.txt", provenance, "library-provenance", 0, "unllm.legacy-emitter-library/1");
    for (unsigned i = 0; i < roles.size(); ++i)
      record(library, i, dir, "library-role", roles[i], pins[roles[i]["header"].asString()].asString());
  }
  void inventory_file(const Path &dir, const std::string &name) {
    auto file = dir / name;
    auto cached =
        prior ? prior->db.query("SELECT bytes_sha256 FROM input WHERE path=?",
                                {file})
              : std::vector<Strings>{};
    const bool immutable = dir == base || dir == pack / "bundle";
    std::string raw;
    std::vector<Strings> observations;
    if (cached.empty())
      raw = bytes(file);
    else {
      raw =
          bytes(project_file(prior->directory / "metadata", cached.front()[0]));
      check(sha(raw) == cached.front()[0], "frozen metadata pin mismatch");
      if (immutable)
        check(digest(file) == cached.front()[0],
              "pinned generation metadata changed since inventory");
      observations = prior->db.query(
          "SELECT ordinal,row_sha256,header_sha256 FROM occurrence o JOIN "
          "revision r ON r.key=o.revision WHERE input=? ORDER BY ordinal",
          {file});
    }
    auto hash = sha(raw);
    auto retained = out / "metadata" / hash;
    if (!fs::exists(retained))
      save(retained, raw);
    std::string kind = name == "catalog.json"             ? "card"
                       : name == "components.json"        ? "component"
                       : name == "providers/library.json" ? "class"
                                                          : "binding";
    J rows, doc;
    std::string issue;
    try {
      doc = parse(raw);
      if (kind == "binding" && doc.isObject())
        rows = doc["providers"];
      else if (kind == "class" && doc.isObject())
        rows = doc["classes"];
      else if (kind == "card" && doc.isObject() && doc["entries"].isArray()) {
        kind = "template-package";
        rows = doc["entries"];
      } else
        rows = doc;
      if (!rows.isArray())
        issue = "Unrecognized metadata structure";
    } catch (const std::exception &e) {
      issue = e.what();
    }
    auto count = issue.empty() ? rows.size() : 0;
    const auto scope = template_scope.find(dir);
    const bool is_template = kind == "template-package" && doc["schema_version"] == 1;
    if (name == "catalog.json" && scope != template_scope.end())
      check(is_template && scope->second["catalog_sha256"] == hash,
            "Template catalog differs from its input pin or supported schema: " + file.string());
    if (kind == "template-package" && !cached.empty())
      check(hash == digest(inventory_asset(dir, name, "template catalog")),
            "Changed frozen template catalog: " + file.string());
    std::string version = "unversioned legacy metadata";
    if (doc.isObject())
      for (const auto *field : {"schema", "schema_version"})
        if (doc.isMember(field)) {
          version = dump(doc[field], false);
          break;
        }
    db.insert("INSERT INTO input VALUES(?,?,?,?,?,?,?)",
              {file, dir, hash, kind, std::to_string(count), issue, version});
    check(cached.empty() || observations.size() == count,
          "frozen row count mismatch");
    std::set<std::string> template_paths, template_ids;
    for (unsigned i = 0; i < count; ++i) {
      std::string header;
      if (!cached.empty()) {
        const auto &obs = observations[i];
        check(obs[0] == std::to_string(i) && obs[1] == sha(dump(rows[i])),
              "frozen row identity mismatch");
        header = obs[2];
        if (immutable)
          check(header == implementation(dir, rows[i], kind),
                "immutable generation header changed");
        else
          ++frozen_headers;
      } else
        header = implementation(dir, rows[i], kind);
      if (!is_template) {
        record(file.string(), i, dir, kind, rows[i], header);
        continue;
      }
      const auto &entry = rows[i];
      check(entry["id"].isString() && template_ids.insert(entry["id"].asString()).second,
            "Absent or repeated template ID in " + file.string());
      const auto assets = template_files(dir, entry);
      const auto files = assets.rows();
      const auto ordinal = std::to_string(i), identity = assets.identity();
      for (const auto &asset : files) {
        template_paths.insert(asset[1]);
        if (scope != template_scope.end())
          check(scope->second["files"][asset[1]] == asset[2],
                "Changed template " + asset[0] + " or absent asset pin: " + (dir / asset[1]).string());
      }
      if (!cached.empty() && prior->template_assets) {
        check(prior->db.query("SELECT role,relative_path,sha256 FROM template_file WHERE catalog_input=? AND ordinal=? "
                              "ORDER BY role,relative_path", {file, ordinal}) == files,
              "Changed frozen template assets for " + entry["id"].asString() + " in " + file.string());
      }
      record(file, i, dir, kind, entry, header, identity);
      db.insert("INSERT INTO template_join VALUES(?,?,?,?)", {file, ordinal, identity, dump(assets.origin, false)});
      for (const auto &asset : files)
        db.insert("INSERT INTO template_file VALUES(?,?,?,?,?)", {file, ordinal, asset[0], asset[1], asset[2]});
    }
    if (name == "catalog.json" && scope != template_scope.end())
      check(template_paths.size() == scope->second["files"].size(), "Unaccounted pins in template input: " + file.string());
  }
};
J count_by(Database &db, const std::string &sql) {
  J counts = object();
  for (const auto &row : db.query(sql))
    counts[row[0]] = Json::UInt64(std::stoull(row[1]));
  return counts;
}
} // namespace
int main(int argc, char **argv) try {
  if (argc >= 2 && std::string_view(argv[1]) == "--review-staged-bindings") {
    check((argc == 7 || (argc == 9 && std::string_view(argv[7]) == "--parent")) &&
              std::string_view(argv[4]) == "--source-registry",
          "Expected --review-staged-bindings PACKAGE SHA256 --source-registry FILE SHA256 [--parent PACKAGE]");
    const auto out = review_staged_bindings(fs::canonical(argv[2]), argv[3], argv[5], argv[6],
                                           argc == 9 ? fs::canonical(argv[8]) : Path{});
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  const std::string_view action = argc >= 2 ? argv[1] : "";
  if (action == "--prepare-utc-family") {
    check(argc == 6 || argc == 8,
          "Expected --prepare-utc-family BATCH SHA256 POLICY SHA256 [PLAN SHA256]");
    std::cout << dump(prepare_utc_family(argv[2], argv[3], argv[4], argv[5],
        argc == 8 ? Path(argv[6]) : Path(), argc == 8 ? argv[7] : ""));
    return 0;
  }
  if (action == "--rank-upstream-declarations") {
    check(argc == 6 || argc == 8,
          "Expected --rank-upstream-declarations SOURCE_POLICY SHA256 TYPED_TASK_OR_GAP SHA256 [VOCABULARY SHA256]");
    J measurement;
    if (argc == 8) {
      check(fs::file_size(argv[4]) <= 1024 * 1024 && fs::file_size(argv[6]) <= 1024 * 1024,
            "Measured API control input exceeds the read bound");
      const auto demand = bytes(argv[4]), vocabulary = bytes(argv[6]);
      check(sha(demand) == argv[5] && sha(vocabulary) == argv[7], "Measured API control input pin mismatch");
      const auto parsed = parse(demand);
      measurement = measurement_request(parsed["schema"] == "unllm.capability-gap/1" ? parsed["typed_task"] : parsed,
                                        parse(vocabulary),argv[7]);
      check(!measurement.isNull(), "Unsupported measured API control task");
    }
    std::cout << dump(rank_upstream_declarations(argv[2], argv[3], argv[4], argv[5], measurement));
    return 0;
  }
  if (action == "--discover-digest-family") {
    check(argc == 4, "Expected --discover-digest-family POLICY SHA256");
    std::cout << dump(discover_digest_family(argv[2], argv[3]));
    return 0;
  }
  if (action == "--stage-qualified-categories") {
    check(argc == 4, "Expected --stage-qualified-categories PACKAGE SHA256");
    const auto out = stage_qualified_categories(fs::canonical(argv[2]), argv[3]);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (action == "--qualify-retained-file-values") {
    check(argc == 8 || (argc == 11 && std::string_view(argv[8]) == "--resume"),
          "Expected PACKAGE REGULAR PACKET APPROVAL APPROVAL_SHA256 INTEGER_WRITER [--resume RECEIPT SHA256]");
    const auto out = qualify_retained_file_values(fs::canonical(argv[2]), fs::canonical(argv[3]),
        fs::canonical(argv[4]), fs::canonical(argv[5]), argv[6], fs::canonical(argv[7]),
        argc == 11 ? fs::canonical(argv[9]) : Path{}, argc == 11 ? argv[10] : "");
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return load(out)["disposition"] == "completed" ? 0 : 1;
  }
  if (action == "--qualify-numeric-demand") {
    check(argc == 6, "Expected PACKAGE SHA256 PUBLIC_HANDOFF SOURCE_SCREEN");
    const auto out = qualify_numeric_demand(fs::canonical(argv[2]), argv[3],
        fs::canonical(argv[4]), fs::canonical(argv[5]));
    std::cout << out.string() << '\n' << digest(out / "manifest.json") << '\n';
    return 0;
  }
  if (action == "--verify-numeric-demand") {
    check(argc == 4, "Expected PACKAGE SHA256");
    std::cout << dump(verify_numeric_demand(fs::canonical(argv[2]), argv[3]));
    return 0;
  }
  if (action == "--stage-reviewed-local-batch") {
    check(argc == 6, "Expected PARENT QUALIFICATION SELECTION SHA256");
    const auto out = stage_reviewed_local_batch(fs::canonical(argv[2]), fs::canonical(argv[3]),
                                                 fs::canonical(argv[4]), argv[5], verify_numeric_demand);
    std::cout << out.string() << '\n' << digest(out / "manifest.json") << '\n';
    return 0;
  }
  if (action == "--verify-reviewed-local-batch") {
    check(argc == 8, "Expected PACKAGE SHA256 PARENT QUALIFICATION SELECTION SHA256");
    std::cout << dump(verify_reviewed_local_batch(fs::canonical(argv[2]), argv[3],
        fs::canonical(argv[4]), fs::canonical(argv[5]), fs::canonical(argv[6]), argv[7], verify_numeric_demand));
    return 0;
  }
  if (action == "--stage-reviewed-sibling-catalog") {
    check(argc == 4,"Expected PLAN SHA256");
    std::cout << dump(stage_reviewed_sibling_catalog(fs::canonical(argv[2]),argv[3],verify_numeric_demand));
    return 0;
  }
  if (action == "--verify-reviewed-sibling-catalog") {
    check(argc == 6,"Expected PACKAGE SHA256 PLAN SHA256");
    std::cout << dump(verify_reviewed_sibling_catalog(fs::canonical(argv[2]),argv[3],
        fs::canonical(argv[4]),argv[5],verify_numeric_demand));
    return 0;
  }
  if (action == "--return-composed-conditional") {
    check(argc == 8,"Expected PARENT SHA256 PACKAGE SHA256 DECISION SHA256");
    std::cout << dump(return_composed_conditional(fs::canonical(argv[2]),argv[3],
        fs::canonical(argv[4]),argv[5],fs::canonical(argv[6]),argv[7],verify_numeric_demand));
    return 0;
  }
  if (action == "--stage-reviewed-typed-reader") {
    check(argc == 4,"Expected DECISION SHA256");
    std::cout << dump(stage_reviewed_typed_reader(fs::canonical(argv[2]),argv[3]));
    return 0;
  }
  if (action == "--lookup-reviewed-typed-reader") {
    check(argc == 6,"Expected PACKAGE SHA256 QUERY SHA256");
    const auto query = fs::canonical(argv[4]);
    const auto input = bytes(query);
    check(sha(input) == argv[5],"Typed reader query pin changed");
    std::cout << dump(lookup_reviewed_typed_reader(fs::canonical(argv[2]),argv[3],parse(input)));
    return 0;
  }
  if (action == "--prepare-digest-qualification") {
    check(argc == 6,"Expected QUEUE BATCH_SHA256 RUNTIME_MEMBER NOTICE_MEMBER");
    const auto proposal = prepare_digest_qualification(fs::canonical(argv[2]),argv[3],argv[4],argv[5]);
    std::cout << proposal.string() << '\n' << digest(proposal) << '\n';
    return 0;
  }
  if (action == "--review-current-run-relation" || action == "--verify-current-run-relation") {
    const bool verify_review = action == "--verify-current-run-relation";
    check(argc == (verify_review ? 6 : 4),"Expected HANDOFF SHA256 [REVIEW SHA256]");
    const auto review = dump(review_current_run_relation(fs::canonical(argv[2]),argv[3],verify_numeric_demand));
    if (verify_review) {
      const auto recorded = bytes(fs::canonical(argv[4]));
      check(sha(recorded) == argv[5] && recorded == review,"Current run relation receipt differs from verified observations");
    }
    std::cout << review;
    return 0;
  }
  if (action == "--stage-reviewed-family-return") {
    check(argc == 6, "Expected PARENT FAMILY_STAGE DIRECTION SHA256");
    const auto out = stage_reviewed_family_return(fs::canonical(argv[2]),fs::canonical(argv[3]),
                                                  fs::canonical(argv[4]),argv[5]);
    std::cout << out.string() << '\n' << digest(out / "manifest.json") << '\n';
    return 0;
  }
  if (action == "--verify-reviewed-family-return") {
    check(argc == 8, "Expected PACKAGE SHA256 PARENT FAMILY_STAGE DIRECTION SHA256");
    std::cout << dump(verify_reviewed_family_return(fs::canonical(argv[2]),argv[3],fs::canonical(argv[4]),
                    fs::canonical(argv[5]),fs::canonical(argv[6]),argv[7]));
    return 0;
  }
  if (action == "--stage-numeric-additive") {
    check(argc == 6, "Expected PARENT SHA256 TRIAL SHA256");
    const auto out = stage_numeric_additive(fs::canonical(argv[2]), argv[3],
                                           fs::canonical(argv[4]), argv[5], verify_numeric_demand);
    std::cout << out.string() << '\n' << digest(out / "manifest.json") << '\n';
    return 0;
  }
  if (action == "--verify-numeric-additive") {
    check(argc == 8, "Expected PACKAGE SHA256 PARENT SHA256 TRIAL SHA256");
    std::cout << dump(verify_numeric_additive(fs::canonical(argv[2]), argv[3],
        fs::canonical(argv[4]), argv[5], fs::canonical(argv[6]), argv[7], verify_numeric_demand));
    return 0;
  }
  if (action == "--replay-file-values") {
    check(argc == 5 || (argc == 8 && std::string_view(argv[5]) == "--integer-writer"),
          "Expected --replay-file-values PACKAGE SHA256 REGULAR [--integer-writer MANIFEST SHA256]");
    const auto package = fs::canonical(argv[2]), regular = fs::canonical(argv[4]);
    const auto out = argc == 5 ? replay_file_values(package, argv[3], regular)
        : replay_integer_file_values(package, argv[3], regular, fs::canonical(argv[6]), argv[7]);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (action == "--review-file-value-admission") {
    check((argc == 12 || (argc == 14 && std::string_view(argv[12]) == "--git-leads-sha256")) &&
              std::string_view(argv[7]) == "--source-registry",
          "Expected PACKAGE SHA256 REGULAR INVENTORY SHA256 --source-registry FILE SHA256 INPUT SHA256 [--git-leads-sha256 SHA256]");
    const auto out = review_file_value_admission(fs::canonical(argv[2]), argv[3], fs::canonical(argv[4]),
        fs::canonical(argv[5]), argv[6], argv[8], argv[9], fs::canonical(argv[10]), argv[11], argc == 14 ? argv[13] : "");
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (action == "--prepare-pending-source-review") {
    check(argc == 13 && std::string_view(argv[7]) == "--source-registry" &&
              std::string_view(argv[10]) == "--git-leads",
          "Expected PACKAGE SHA256 REGULAR INVENTORY SHA256 --source-registry FILE SHA256 --git-leads FILE SHA256");
    const auto out = prepare_pending_source_review(fs::canonical(argv[2]), argv[3], fs::canonical(argv[4]),
        fs::canonical(argv[5]), argv[6], argv[8], argv[9], fs::canonical(argv[11]), argv[12]);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (action == "--dispatch-active-inventory" || action == "--discover-pending-sources") {
    check(argc == 10 && std::string_view(argv[7]) == "--source-registry",
          "Expected PACKAGE SHA256 REGULAR INVENTORY SHA256 --source-registry FILE SHA256");
    const auto operation = action == "--dispatch-active-inventory" ? dispatch_active_inventory : discover_pending_sources;
    const auto out = operation(fs::canonical(argv[2]), argv[3], fs::canonical(argv[4]),
        fs::canonical(argv[5]), argv[6], argv[8], argv[9]);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return load(out).isMember("stage_failure") ? 1 : 0;
  }
  if (action == "--prepare-qualified-batch" || action == "--stage-qualified-batch") {
    check(argc == 9 && std::string_view(argv[6]) == "--source-registry",
          "Expected BATCH PACKAGE SHA256 REGULAR --source-registry FILE SHA256");
    const auto operation = action == "--prepare-qualified-batch" ? prepare_qualified_batch : stage_qualified_batch;
    const auto out = operation(fs::canonical(argv[3]), argv[4],
        fs::canonical(argv[5]), argv[7], argv[8], argv[2]);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (action == "--stage-qualified-archives") {
    check(argc == 8 && std::string_view(argv[5]) == "--source-registry",
          "Expected --stage-qualified-archives PACKAGE SHA256 REGULAR --source-registry FILE SHA256");
    const auto out = stage_qualified_archives(fs::canonical(argv[2]), argv[3],
                                              fs::canonical(argv[4]), argv[6], argv[7]);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (action == "--stage-reviewed-binding" || action == "--stage-reviewed-bindings") {
    check(argc >= 8 && std::string_view(argv[5]) == "--source-registry",
          "Expected --stage-reviewed-binding BINDING or --stage-reviewed-bindings BATCH, "
          "followed by PACKAGE SHA256 --source-registry FILE SHA256");
    const auto parent = fs::canonical(argv[3]);
    const bool batch = action == "--stage-reviewed-bindings";
    CurrentContractImportReview review;
    int next = 8;
    if (argc >= 11 && std::string_view(argv[next]) == "--current-contract-review") {
      review = {fs::canonical(argv[next + 1]),argv[next + 2],verify_numeric_demand};
      next += 3;
    }
    if (argc == next + 1 && std::string_view(argv[next]) == "--preflight") {
      std::cout << dump(preflight_reviewed_bindings(parent,argv[4],argv[6],argv[7],argv[2],batch,review));
      return 0;
    }
    check(argc == next,"Expected optional --current-contract-review FILE SHA256 and --preflight");
    const auto out = stage_reviewed_bindings(parent,argv[4],argv[6],argv[7],argv[2],batch,review);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (argc >= 2 && std::string_view(argv[1]) == "--reconcile-active-bindings") {
    check(argc == 7 && std::string_view(argv[4]) == "--source-registry",
          "Expected --reconcile-active-bindings PACKAGE SHA256 --source-registry FILE SHA256");
    const auto report = reconcile_active_bindings(fs::canonical(argv[2]), argv[3],
                                                  argv[5], argv[6]);
    const auto work = fresh_run("v5-active-binding-review"), out = work / "report.json";
    write(work / ".report.json", report);
    fs::rename(work / ".report.json", out);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (argc >= 2 && std::string_view(argv[1]) == "--review-ranked-stages") {
    check(argc >= 7 && argc % 2 == 1,
          "Expected --review-ranked-stages TARGET PACKAGE SHA256 MANIFEST SHA256 [MANIFEST SHA256 ...]");
    std::cout << dump(review_ranked_stages(fs::canonical(argv[3]), argv[4], argv[2],
                                           Strings(argv + 5, argv + argc)));
    return 0;
  }
  if (argc == 6 && std::string(argv[1]) == "--rank-supplied") {
    auto report = rank_supplied_usage(argv[2], argv[3], argv[4], argv[5]);
    auto out = fresh_run("v5-supplied-priority") / "priority.json";
    write(out, report);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (argc == 4 && std::string(argv[1]) == "--replay-usage") {
    auto report = replay_binding_usage(fs::canonical(argv[2]), argv[3]);
    auto out = fresh_run("v5-replay-usage") / "usage.json";
    write(out, report);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (argc == 4 && std::string(argv[1]) == "--binding-identity-fixture") {
    auto out = binding_identity_fixture(fs::canonical(argv[2]), argv[3]);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (argc == 4 && std::string(argv[1]) == "--qualify-writer") {
    auto out = qualify_writer(fs::canonical(argv[2]), argv[3]);
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  if (argc >= 2 && std::string_view(argv[1]) == "--qualify-detached-row") {
    check(argc == 9 && std::string_view(argv[5]) == "--source-registry" &&
              std::string_view(argv[7]).size() == 64,
          "Expected --qualify-detached-row TARGET PACKAGE SHA256 --source-registry FILE SHA256 NEW_DIR");
    auto stage = qualify_detached_row(argv[2], fs::canonical(argv[3]), argv[4],
                                      argv[6], argv[7], argv[8]);
    std::cout << stage.string() << '\n' << digest(stage) << '\n';
    return 0;
  }
  if (argc == 9 && std::string_view(argv[1]) == "--qualify-uri-reader") {
    check(std::string_view(argv[4]) == "--source-registry" &&
              std::string_view(argv[6]).size() == 64 &&
              std::string_view(argv[7]) == "--work-dir",
          "Expected --qualify-uri-reader PACKAGE SHA256 --source-registry FILE SHA256 --work-dir NEW_DIR");
    auto stage = qualify_uri_reader_at(fs::canonical(argv[2]), argv[3],
                                       argv[5], argv[6], argv[8]);
    std::cout << stage.string() << '\n' << digest(stage) << '\n';
    return 0;
  }
  const std::map<std::string, decltype(&qualify_uri_reader)> file_trials{
      {"--qualify-tsv-writer", qualify_tsv_writer},
      {"--qualify-read-lines", qualify_line_reader},
      {"--qualify-recursive-files", qualify_recursive_files},
      {"--qualify-parent-paths", qualify_parent_paths},
      {"--qualify-basenames", qualify_basenames},
      {"--qualify-uri-reader", qualify_uri_reader},
      {"--qualify-archive-names", qualify_archive_names},
      {"--qualify-archive-members", qualify_archive_members},
      {"--qualify-nested-lists", qualify_nested_lists},
      {"--qualify-named-lists", qualify_named_lists},
      {"--qualify-named-sets", qualify_named_sets},
      {"--qualify-object-keys", qualify_object_keys},
      {"--audit-read-named-lists", audit_named_lists_alias},
      {"--qualify-read-named-sets", qualify_named_sets_alias},
      {"--qualify-read-nested-lists", qualify_nested_lists_alias},
      {"--qualify-reverse-groups", qualify_reverse_groups},
      {"--qualify-schedule", qualify_schedule},
      {"--qualify-nested-writer", qualify_nested_writer},
      {"--qualify-named-writer", qualify_named_writer},
      {"--qualify-named-sets-writer", qualify_named_sets_writer},
      {"--qualify-xml-attributes", qualify_xml_attributes},
      {"--qualify-xml-text", qualify_xml_text},
      {"--qualify-xml-names", qualify_xml_names},
      {"--qualify-xml-paths", qualify_xml_paths},
      {"--qualify-text-column", qualify_text_column},
      {"--qualify-zip-records", qualify_zip_records},
      {"--qualify-tree-records", qualify_tree_records},
      {"--qualify-json-records", qualify_json_records},
      {"--qualify-csv-records", qualify_csv_records},
      {"--qualify-uri-records", qualify_uri_records},
      {"--qualify-sqlite-records", qualify_sqlite_records},
      {"--qualify-xml-records", qualify_xml_records},
      {"--qualify-filter-records", qualify_filter_records},
      {"--qualify-report-fields", qualify_report_fields},
      {"--qualify-group-rows", qualify_group_rows},
      {"--qualify-column", qualify_column},
      {"--qualify-tab-records", qualify_tab_records},
      {"--qualify-select-group-row", qualify_select_group_row},
      {"--qualify-aggregate-groups", qualify_aggregate_groups},
      {"--qualify-annotate-group-measure", qualify_annotate_group_measure},
      {"--qualify-derive-integer", qualify_derive_integer},
      {"--qualify-order-records", qualify_order_records},
      {"--qualify-rank-records", qualify_rank_records},
      {"--qualify-previous-field", qualify_previous_field},
      {"--qualify-running-total", qualify_running_total},
      {"--qualify-first-items", qualify_first_items},
      {"--qualify-last-items", qualify_last_items},
      {"--qualify-filter-membership", qualify_filter_membership},
      {"--qualify-first-matching-field", qualify_first_matching_field},
      {"--qualify-filter-extension", qualify_filter_extension},
      {"--qualify-matching-lines", qualify_matching_lines},
      {"--qualify-json-writer", qualify_json_writer},
      {"--qualify-write-numbers", qualify_numeric_writer}};
  if ((argc == 4 || argc == 7) && file_trials.contains(argv[1])) {
    auto qualify = file_trials.at(argv[1]);
    const bool frozen = argc == 7;
    check(!frozen || (std::string(argv[4]) == "--source-registry" &&
                      std::string(argv[6]).size() == 64),
          "expected --source-registry FILE SHA256");
    auto out = qualify(fs::canonical(argv[2]), argv[3],
                       frozen ? Path(argv[5]) : v5_root() / "sources.json",
                       frozen ? argv[6] : "");
    std::cout << out.string() << '\n' << digest(out) << '\n';
    return 0;
  }
  check(
      argc >= 3 && argc <= 15 && (argc - 3) % 3 == 0,
      "usage: v5-inventory STAGED_PACKAGE EXPECTED_MANIFEST_SHA256 [--frozen "
      "SNAPSHOT LEDGER_SHA256] [--picker-library MANIFEST SHA256] [--template-packages MANIFEST SHA256], "
      "[--legacy-formats SCOPE SHA256], "
      "--replay-usage SNAPSHOT LEDGER_SHA256, "
      "--rank-supplied AUDIT AUDIT_SHA256 SNAPSHOT LEDGER_SHA256, "
      "--reconcile-active-bindings PACKAGE SHA256 --source-registry FILE SHA256, "
      "--dispatch-active-inventory PACKAGE SHA256 REGULAR INVENTORY SHA256 --source-registry FILE SHA256, "
      "--discover-pending-sources PACKAGE SHA256 REGULAR INVENTORY SHA256 --source-registry FILE SHA256, "
      "--discover-digest-family POLICY SHA256, "
      "--rank-upstream-declarations SOURCE_POLICY SHA256 TYPED_TASK_OR_GAP SHA256 [VOCABULARY SHA256], "
      "--prepare-utc-family BATCH SHA256 POLICY SHA256 [PLAN SHA256], "
      "--replay-file-values PACKAGE SHA256 REGULAR [--integer-writer MANIFEST SHA256], "
      "--qualify-retained-file-values PACKAGE REGULAR PACKET APPROVAL APPROVAL_SHA256 INTEGER_WRITER [--resume RECEIPT SHA256], "
      "--qualify-numeric-demand PACKAGE SHA256 PUBLIC_HANDOFF SOURCE_SCREEN, "
      "--verify-numeric-demand PACKAGE SHA256, "
      "--stage-reviewed-local-batch PARENT QUALIFICATION SELECTION SHA256, "
      "--verify-reviewed-local-batch PACKAGE SHA256 PARENT QUALIFICATION SELECTION SHA256, "
      "--stage-reviewed-sibling-catalog PLAN SHA256, --verify-reviewed-sibling-catalog PACKAGE SHA256 PLAN SHA256, "
      "--return-composed-conditional PARENT SHA256 PACKAGE SHA256 DECISION SHA256, "
      "--stage-reviewed-typed-reader DECISION SHA256, --lookup-reviewed-typed-reader PACKAGE SHA256 QUERY SHA256, "
      "--prepare-digest-qualification QUEUE BATCH_SHA256 RUNTIME_MEMBER NOTICE_MEMBER, "
      "--review-current-run-relation HANDOFF SHA256, --verify-current-run-relation HANDOFF SHA256 REVIEW SHA256, "
      "--stage-reviewed-family-return PARENT FAMILY_STAGE DIRECTION SHA256, "
      "--verify-reviewed-family-return PACKAGE SHA256 PARENT FAMILY_STAGE DIRECTION SHA256, "
      "--stage-numeric-additive PARENT SHA256 TRIAL SHA256, "
      "--verify-numeric-additive PACKAGE SHA256 PARENT SHA256 TRIAL SHA256, "
      "--review-file-value-admission PACKAGE SHA256 REGULAR INVENTORY SHA256 --source-registry FILE SHA256 INPUT SHA256 "
      "[--git-leads-sha256 SHA256], "
      "--prepare-pending-source-review PACKAGE SHA256 REGULAR INVENTORY SHA256 --source-registry FILE SHA256 --git-leads FILE SHA256, "
      "--review-staged-bindings PACKAGE SHA256 --source-registry FILE SHA256 [--parent PACKAGE], "
      "--stage-reviewed-binding BINDING PACKAGE SHA256 --source-registry FILE SHA256 "
      "[--current-contract-review FILE SHA256] [--preflight], "
      "--stage-reviewed-bindings BATCH PACKAGE SHA256 --source-registry FILE SHA256, "
      "--stage-qualified-archives PACKAGE SHA256 REGULAR --source-registry FILE SHA256, "
      "--stage-qualified-categories PACKAGE SHA256, "
      "--stage-qualified-batch BATCH PACKAGE SHA256 REGULAR --source-registry FILE SHA256, "
      "--prepare-qualified-batch BATCH PACKAGE SHA256 REGULAR --source-registry FILE SHA256, "
      "--review-ranked-stages TARGET PACKAGE SHA256 MANIFEST SHA256 [MANIFEST SHA256 ...] or "
      "--binding-identity-fixture, --qualify-writer, --qualify-tsv-writer, --qualify-read-lines, "
      "--qualify-recursive-files "
      "--qualify-parent-paths, --qualify-basenames, --qualify-archive-names, --qualify-archive-members, "
      "--qualify-nested-lists, --qualify-named-lists, --qualify-named-sets, --qualify-object-keys, "
      "--qualify-read-named-sets, --qualify-read-nested-lists, --qualify-reverse-groups, "
      "--qualify-schedule, "
      "--qualify-nested-writer, --qualify-named-writer, --qualify-named-sets-writer, "
      "--qualify-xml-attributes, --qualify-xml-text, --qualify-xml-names, --qualify-xml-paths, "
      "--qualify-text-column, --qualify-zip-records, "
      "--qualify-tree-records, --qualify-json-records, --qualify-csv-records, --qualify-uri-records, "
      "--qualify-sqlite-records, --qualify-xml-records, "
      "--qualify-filter-extension, --qualify-matching-lines, "
      "--qualify-json-writer, --qualify-write-numbers, --qualify-filter-records, --qualify-report-fields, "
      "--qualify-group-rows, --qualify-column, --qualify-select-group-row, "
      "--qualify-tab-records, --qualify-aggregate-groups, --qualify-annotate-group-measure "
      "--qualify-derive-integer, --qualify-order-records, --qualify-rank-records, "
      "--qualify-previous-field, --qualify-running-total, --qualify-first-items, --qualify-last-items, "
      "--qualify-filter-membership, --qualify-first-matching-field "
      "or --qualify-uri-reader STAGED_PACKAGE EXPECTED_MANIFEST_SHA256");
  auto pack = fs::canonical(argv[1]), base = verified_base();
  auto ids = verify(pack, argv[2]);
  auto qualified = admitted(pack, argv[2]);
  auto opt_in = array();
  for (const auto &entry : qualified)
    if (!entry.provenance.isNull())
      opt_in.append(entry.provenance["binding"]);
  check(qualified.size() == ids.size() + opt_in.size(), "Incomplete verified admissions");
  std::unique_ptr<Frozen> prior;
  PickerInput picker;
  TemplateScope templates;
  LegacyScope legacy;
  std::string picker_pin, template_pin, legacy_pin;
  for (int i = 3; i < argc; i += 3) {
    const auto flag = std::string_view(argv[i]);
    if (flag == "--frozen") {
      check(!prior, "Repeated frozen inventory option");
      prior = std::make_unique<Frozen>(fs::canonical(argv[i + 1]), argv[i + 2]);
    } else if (flag == "--picker-library") {
      check(picker.library.empty(), "Repeated picker inventory option");
      picker_pin = argv[i + 2];
      picker = picker_input(fs::canonical(argv[i + 1]), picker_pin, argv[2]);
      check(under(picker.library, volume / "unllm/boilerplate") || under(picker.library, runs),
            "Picker library lies outside installed or isolated corpus paths");
    } else if (flag == "--template-packages") {
      check(templates.empty(), "Repeated template inventory option");
      template_pin = argv[i + 2];
      templates = template_input(fs::canonical(argv[i + 1]), template_pin, argv[2]);
    } else {
      check(flag == "--legacy-formats" && legacy.empty(), "Unknown or repeated inventory option");
      legacy_pin = argv[i + 2];
      legacy = legacy_inputs(fs::canonical(argv[i + 1]), legacy_pin);
    }
  }
  if (prior)
    for (const auto &row : prior->db.query("SELECT DISTINCT generation FROM input WHERE legacy_version IN "
                                         "('unllm.picker-archive-alias/1','unllm.frozen-block-inventory/1','unllm.legacy-emitter-library/1')"))
      check(legacy.contains(row[0]), "Frozen ledger requires --legacy-formats for " + row[0]);
  auto dir = fresh_run("v5-migration"), out = dir / ".snapshot";
  fs::create_directory(out);
  auto dirs = prior ? prior->locations_for(pack / "bundle", base) : locations();
  const auto installed_picker = volume / "unllm/boilerplate/picker-library-v2";
  if (fs::is_directory(installed_picker))
    dirs.try_emplace(installed_picker);
  if (!picker.library.empty())
    dirs.try_emplace(picker.library);
  for (const auto &[d, pins] : templates)
    dirs[d].insert("catalog.json");
  for (const auto &[d, input] : legacy)
    dirs.try_emplace(d);
  check(dirs.contains(pack / "bundle") && dirs.contains(base),
        "missing selected package or active generation in inventory");
  J summary;
  {
    Database db(out / "ledger.sqlite");
    db.script(R"sql(PRAGMA foreign_keys=ON; BEGIN;
      CREATE TABLE generation(path TEXT PRIMARY KEY,role TEXT,legacy_manifest_sha256 TEXT);
      CREATE TABLE input(path TEXT PRIMARY KEY,generation TEXT REFERENCES generation,bytes_sha256 TEXT,kind TEXT,entries INTEGER,issue TEXT,legacy_version TEXT);
      CREATE TABLE revision(key TEXT PRIMARY KEY,kind TEXT,id TEXT,brick TEXT,effect TEXT,inport TEXT,outport TEXT,row_sha256 TEXT,header_sha256 TEXT,legacy_row TEXT);
      CREATE TABLE occurrence(input TEXT REFERENCES input,ordinal INTEGER,revision TEXT REFERENCES revision,disposition TEXT,reason TEXT,contract_hash TEXT,new_contract_version TEXT,claim_status TEXT,qualification TEXT,activated INTEGER,PRIMARY KEY(input,ordinal));
      CREATE TABLE port_assessment(contract_hash TEXT,direction TEXT,role_status TEXT,unit_status TEXT,cardinality_status TEXT,record_sha256 TEXT,PRIMARY KEY(contract_hash,direction));
      CREATE TABLE picker_join(catalog_input TEXT,ordinal INTEGER,payload_input TEXT REFERENCES input,provenance_input TEXT REFERENCES input,
        implementation_sha256 TEXT,payload_sha256 TEXT,donor_sha256 TEXT,origin_json TEXT,selector_json TEXT,
        PRIMARY KEY(catalog_input,ordinal),FOREIGN KEY(catalog_input,ordinal) REFERENCES occurrence(input,ordinal));
      CREATE TABLE picker_file(catalog_input TEXT,ordinal INTEGER,role TEXT,relative_path TEXT,sha256 TEXT,
        PRIMARY KEY(catalog_input,ordinal,role,relative_path),FOREIGN KEY(catalog_input,ordinal) REFERENCES picker_join(catalog_input,ordinal));
      CREATE TABLE picker_alias(catalog_input TEXT,ordinal INTEGER,target_catalog TEXT,target_ordinal INTEGER,
        PRIMARY KEY(catalog_input,ordinal),FOREIGN KEY(catalog_input,ordinal) REFERENCES occurrence(input,ordinal),
        FOREIGN KEY(target_catalog,target_ordinal) REFERENCES picker_join(catalog_input,ordinal));
      CREATE TABLE template_join(catalog_input TEXT,ordinal INTEGER,implementation_sha256 TEXT,origin_json TEXT,
        PRIMARY KEY(catalog_input,ordinal),FOREIGN KEY(catalog_input,ordinal) REFERENCES occurrence(input,ordinal));
      CREATE TABLE template_file(catalog_input TEXT,ordinal INTEGER,role TEXT,relative_path TEXT,sha256 TEXT,
        PRIMARY KEY(catalog_input,ordinal,role,relative_path),FOREIGN KEY(catalog_input,ordinal) REFERENCES template_join(catalog_input,ordinal));
      CREATE INDEX by_version ON occurrence(revision);
      CREATE INDEX by_binding ON revision(kind,id,brick,effect,inport,outport);
      CREATE VIEW inventory AS SELECT g.role,i.generation,i.path,i.bytes_sha256 AS legacy_document_sha256,i.legacy_version,o.*,r.kind,r.id,r.brick,r.effect,r.inport,r.outport,r.header_sha256,
        CASE WHEN o.contract_hash='' THEN 'pending' ELSE 'classified in staged contract' END AS classification
        FROM occurrence o JOIN input i ON i.path=o.input JOIN generation g ON g.path=i.generation JOIN revision r ON r.key=o.revision;
      CREATE VIEW output_assessment AS SELECT i.generation,i.role,i.id,i.revision,i.contract_hash,p.record_sha256,
          COALESCE(p.role_status,'pending') AS role_status,COALESCE(p.unit_status,'pending') AS unit_status,COALESCE(p.cardinality_status,'pending') AS cardinality_status
          FROM inventory i LEFT JOIN port_assessment p ON p.contract_hash=i.contract_hash AND p.direction='output' WHERE i.kind='binding';
      CREATE VIEW picker_inventory AS SELECT i.role,i.generation,i.id AS card_id,i.revision,r.row_sha256,
        i.disposition,i.reason,i.activated,j.*
        FROM picker_join j JOIN inventory i ON i.input=j.catalog_input AND i.ordinal=j.ordinal
        JOIN revision r ON r.key=i.revision;
      CREATE VIEW template_inventory AS SELECT i.role,i.generation,i.id AS package_id,i.revision,r.row_sha256,
        i.disposition,i.reason,i.activated,t.*
        FROM template_join t JOIN inventory i ON i.input=t.catalog_input AND i.ordinal=t.ordinal
        JOIN revision r ON r.key=i.revision;
      CREATE VIEW picker_alias_inventory AS SELECT i.generation,i.id AS card_id,i.revision,i.disposition,i.activated,a.*
        FROM picker_alias a JOIN inventory i ON i.input=a.catalog_input AND i.ordinal=a.ordinal;
      CREATE VIEW legacy_role_inventory AS SELECT i.generation,i.input,i.ordinal,i.id AS role_id,i.revision,
        i.header_sha256,i.disposition,i.reason,i.activated,r.legacy_row
        FROM inventory i JOIN revision r ON r.key=i.revision WHERE i.kind='library-role';
    )sql");
    if (load(pack / "manifest.json")["interfaces"].isMember("semantic_ports"))
      for (const auto &p : load(pack / "semantic-ports.json"))
        db.insert("INSERT INTO port_assessment VALUES(?,?,?,?,?,?)",
                  {p["contract_hash"].asString(), p["direction"].asString(),
                   p["role_status"].asString(), p["unit_status"].asString(),
                   p["cardinality_status"].asString(), sha(dump(p))});
    Snapshot snap{db, base, pack, out, std::move(qualified), prior.get(), templates};
    for (const auto &[d, files] : dirs) {
      const auto extra = legacy.find(d);
      const bool is_picker = extra == legacy.end() && (d == installed_picker || d == picker.library ||
                             files.contains("payloads.json") || files.contains("provenance.json"));
      auto role = d == base              ? "active legacy"
                  : d == pack / "bundle" ? "reviewed stage input"
                  : under(d, main_repo)  ? "sibling source metadata"
                  : under(d, volume / "unllm/boilerplate")
                      ? "installed legacy"
                      : "historical or experimental";
      auto manifest = d / "SHA256SUMS";
      std::string manifest_pin;
      if (prior && d != base && d != pack / "bundle") {
        auto receipt = prior->db.query(
            "SELECT legacy_manifest_sha256 FROM generation WHERE path=?", {d});
        check(receipt.size() == 1 || (receipt.empty() && (is_picker || templates.contains(d) || extra != legacy.end())),
              "missing frozen generation identity");
        if (!receipt.empty())
          manifest_pin = receipt.front()[0];
      } else if (fs::is_regular_file(manifest))
        manifest_pin = digest(manifest);
      db.insert("INSERT INTO generation VALUES(?,?,?)",
                {d, role, manifest_pin});
      if (extra != legacy.end()) {
        const auto &input = extra->second;
        const auto pinned = prior ? prior->document_pins(d, files.empty() ? Strings{} : Strings{files.begin(), files.end()})
                                  : object();
        for (const auto &[name, raw] : input.documents)
          check(!pinned.isMember(name) || pinned[name] == sha(raw), "Legacy document differs from frozen ledger: " + (d / name).string());
        if (input.format == "frozen_blocks")
          snap.inventory_picker(d, {}, &input);
        else if (input.format == "emitter_library")
          snap.inventory_library(d, input);
        // Alias rows are joined after their target has been imported.
        continue;
      }
      if (is_picker)
        snap.inventory_picker(d, picker);
      for (const auto &name : files)
        if (!is_picker || std::find(picker_names.begin(), picker_names.end(), name) == picker_names.end())
          snap.inventory_file(d, name);
    }
    for (const auto &[d, input] : legacy)
      if (input.format == "picker_archive_alias")
        snap.inventory_picker_alias(d, input);
    check(db.query("SELECT i.path FROM input i WHERE entries!=(SELECT COUNT(*) "
                   "FROM occurrence o WHERE o.input=i.path)")
              .empty(),
          "unaccounted input rows");
    check(db.query("PRAGMA foreign_key_check").empty(),
          "unresolved ledger references");
    for (const auto &row : db.query("SELECT DISTINCT bytes_sha256 FROM input"))
      check(digest(out / "metadata" / row[0]) == row[0],
            "legacy document round trip failed");
    check(db.query("SELECT COUNT(*) FROM inventory WHERE role='reviewed stage "
                   "input' AND contract_hash!=''")[0][0] ==
              std::to_string(snap.qualified.size()),
          "incomplete staged qualifications");
    db.script("COMMIT");
    summary = object(
        {{"schema", "unllm.migration-inventory/1"},
         {"package", pack.string()},
         {"manifest_sha256", argv[2]},
         {"active", base.string()},
         {"active_manifest_sha256", base_hash},
         {"locations", Json::UInt64(dirs.size())},
         {"active_occurrences",
          count_by(db, "SELECT kind,COUNT(*) FROM inventory WHERE role='active "
                       "legacy' GROUP BY kind")},
         {"active_binding_disposition",
          count_by(
              db,
              "SELECT disposition,COUNT(*) FROM inventory WHERE role='active "
              "legacy' AND kind='binding' GROUP BY disposition")},
         {"active_output_unit_status",
          count_by(db, "SELECT unit_status,COUNT(*) FROM output_assessment "
                       "WHERE role='active legacy' GROUP BY unit_status")},
         {"occurrences",
          count_by(db, "SELECT kind,COUNT(*) FROM inventory GROUP BY kind")},
         {"distinct_metadata_and_header_versions",
          count_by(db, "SELECT kind,COUNT(*) FROM revision GROUP BY kind")},
         {"input_formats",
          count_by(db, "SELECT kind,COUNT(*) FROM input GROUP BY kind")},
         {"unrecognized_documents",
          std::stoi(
              db.query("SELECT COUNT(*) FROM input WHERE issue!=''")[0][0])},
         {"stage_contracts", ids},
         {"activated", 0},
         {"picker_library_inventory", object({
             {"cards", Json::UInt64(std::stoull(db.query("SELECT COUNT(*) FROM picker_join j JOIN input i ON "
                 "i.path=j.catalog_input WHERE i.legacy_version='unllm.picker-library-inventory/1'")[0][0]))},
             {"files_by_role", count_by(db, "SELECT f.role,COUNT(*) FROM picker_file f JOIN input i ON i.path=f.catalog_input "
                 "WHERE i.legacy_version='unllm.picker-library-inventory/1' GROUP BY f.role")},
             {"dispositions", count_by(db, "SELECT p.disposition,COUNT(*) FROM picker_inventory p JOIN input i ON i.path=p.catalog_input "
                 "WHERE i.legacy_version='unllm.picker-library-inventory/1' GROUP BY p.disposition")},
             {"input_manifest_sha256", picker_pin.empty() ? J() : J(picker_pin)}})},
         {"template_package_inventory", object({
             {"occurrences", Json::UInt64(std::stoull(db.query("SELECT COUNT(*) FROM template_join")[0][0]))},
             {"exact_revisions", Json::UInt64(std::stoull(db.query("SELECT COUNT(DISTINCT revision) FROM template_inventory")[0][0]))},
             {"files_by_role", count_by(db, "SELECT role,COUNT(*) FROM template_file GROUP BY role")},
             {"dispositions", count_by(db, "SELECT disposition,COUNT(*) FROM template_inventory GROUP BY disposition")},
             {"input_manifest_sha256", template_pin.empty() ? J() : J(template_pin)}})},
         {"supported_legacy_inventory", object({
             {"input_scope_sha256", legacy_pin.empty() ? J() : J(legacy_pin)},
             {"block_cards", Json::UInt64(std::stoull(db.query("SELECT COUNT(*) FROM picker_join j JOIN input i ON "
                 "i.path=j.catalog_input WHERE i.legacy_version='unllm.frozen-block-inventory/1'")[0][0]))},
             {"block_files_by_role", count_by(db, "SELECT f.role,COUNT(*) FROM picker_file f JOIN input i ON i.path=f.catalog_input "
                 "WHERE i.legacy_version='unllm.frozen-block-inventory/1' GROUP BY f.role")},
             {"picker_alias_cards", Json::UInt64(std::stoull(db.query("SELECT COUNT(*) FROM picker_alias")[0][0]))},
             {"ordered_roles", Json::UInt64(std::stoull(db.query("SELECT COUNT(*) FROM legacy_role_inventory")[0][0]))},
             {"role_headers", Json::UInt64(std::stoull(db.query("SELECT COUNT(DISTINCT header_sha256) FROM legacy_role_inventory")[0][0]))}})},
         {"scope",
          "Unpacked catalog.json, components.json, providers/library.json and "
          "providers/contracts.json "
          "under the corpus unllm directory and sibling "
          "experiments/boilerplate; sealed V5 evaluation directories and "
          "symlinked trees are excluded. Installed picker catalog, payload and provenance "
          "documents are joined by card ID with verified payload and retained donor bytes. "
          "Supported template package catalogs include exact template and license hashes. Raw "
          "documents frozen by hash. Compressed archives and nonstandard "
          "formats require separate review. Revision identity covers the full "
          "row and resolved header where available. Identical bytes in other "
          "directories carry no qualification automatically."}});
    if (!opt_in.empty())
      summary["stage_opt_in_bindings"] = opt_in;
    if (prior)
      summary["frozen_inputs"] = object(
          {{"snapshot", prior->directory.string()},
           {"ledger_sha256", prior->pin},
           {"historical_row_observations_reused",
            Json::UInt64(snap.frozen_headers)},
           {"scope", "Frozen catalog locations plus the named stage. The "
                     "active and selected stage headers were rechecked. All "
                     "qualification dispositions were recomputed."}});
  }
  summary["ledger_sha256"] = digest(out / "ledger.sqlite");
  write(out / "summary.json", summary);
  fs::rename(out, dir / "snapshot");
  std::cout << (dir / "snapshot/summary.json").string() << '\n'
            << dump(summary);
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
