#include "picker_inventory.hpp"
#include "migration_assets.hpp"
#include "pilot.hpp"
#include <memory>
#include <sstream>

namespace v5 {
J inventory_checksums(const std::string &raw) {
  auto pins = object();
  std::istringstream lines(raw);
  for (std::string line; std::getline(lines, line);) {
    if (line.empty())
      continue;
    check(line.size() > 66 && line[64] == ' ' && (line[65] == ' ' || line[65] == '*'),
          "Malformed legacy checksum record");
    const auto pin = line.substr(0, 64), name = line.substr(66);
    check_inventory_relative(name);
    check(inventory_hex_pin(pin, 64) && !pins.isMember(name), "Invalid or repeated legacy file pin: " + name);
    pins[name] = pin;
  }
  check(!pins.empty(), "Empty legacy checksum manifest");
  return pins;
}

namespace {
J parse_manifest(const std::string &raw, const std::string &name) {
  Json::CharReaderBuilder builder;
  builder["collectComments"] = false;
  builder["failIfExtra"] = true;
  builder["rejectDupKeys"] = true;
  std::unique_ptr<Json::CharReader> parser(builder.newCharReader());
  J result;
  std::string detail;
  check(parser->parse(raw.data(), raw.data() + raw.size(), &result, &detail),
        "Invalid picker " + name + ": " + detail);
  return result;
}

void check_asset(const Path &root, const std::string &name, const J &pin, const std::string &context) {
  check(inventory_hex_pin(pin, 64), "Invalid picker " + context + " digest: " + name);
  check(pin == digest(inventory_asset(root, name, "picker " + context)), "Changed picker " + context + ": " + name);
}

bool has_origin_identity(const J &origin) {
  return origin.isObject() &&
         ((origin["repository"].isString() && !origin["repository"].asString().empty() &&
           (inventory_hex_pin(origin["commit"], 40) ||
            (inventory_hex_pin(origin["revision"], 40) && inventory_hex_pin(origin["source_archive_sha256"], 64)))) ||
          (origin["url"].isString() && origin["package"].isString() && origin["version"].isString() &&
           inventory_hex_pin(origin["artifact_sha256"], 64)));
}

J payload_map(const std::string &raw) {
  auto payloads = object();
  const auto pins = inventory_checksums(raw);
  for (const auto &name : pins.getMemberNames()) {
    const Path path(name);
    auto part = path.begin();
    check(part != path.end() && *part++ == "blocks" && part != path.end(),
          "Frozen block payload must begin with blocks/ID/: " + name);
    const auto id = (part++)->string();
    Path relative;
    for (; part != path.end(); ++part)
      relative /= *part;
    check(!relative.empty(), "Frozen block payload lacks a filename: " + name);
    payloads[id][relative.generic_string()] = pins[name];
  }
  return payloads;
}

J donor_files(const Path &corpus, const std::string &id, const J &source, const J &assets,
              bool frozen_blocks) {
  auto donors = object();
  const auto &origin = source["origin"];
  if (source["files"].isArray() && !source["files"].empty()) {
    check(has_origin_identity(origin), "Missing picker origin identity for card " + id);
    for (const auto &file : source["files"]) {
      check(file.isObject() && file["path"].isString(), "Invalid picker donor file for card " + id);
      const auto path = file["path"].asString();
      check(!donors.isMember(path), "Repeated picker donor file for card " + id + ": " + path);
      check_asset(corpus, path, file["sha256"], "donor file for card " + id);
      donors[path] = file["sha256"];
    }
    return donors;
  }
  check(frozen_blocks && assets.size() == 1 && assets.begin() != assets.end() && *assets.begin() == source["sha256"],
        "Missing or unsupported picker donor join for card " + id);
  if (source["rel"].isString()) {
    check(has_origin_identity(origin), "Missing frozen block origin identity for card " + id);
    check_inventory_relative(source["rel"].asString());
    const auto path = "boilerplate-sources/survey-01/" + source["rel"].asString();
    check_asset(corpus, path, source["sha256"], "donor file for card " + id);
    donors[path] = source["sha256"];
  } else {
    check(origin.isString() && !origin.asString().empty() && source["libraries"].isArray() &&
              !source["libraries"].empty() && source["apis"].isArray() && !source["apis"].empty(),
          "Incomplete frozen native adapter provenance for card " + id);
  }
  return donors;
}
} // namespace

PickerInventory read_picker_inventory(const Path &library, const Path &corpus, const J &document_pins, bool frozen_blocks) {
  PickerInventory snapshot;
  J documents = object();
  const auto *payload_name = frozen_blocks ? "payloads.sha256" : "payloads.json";
  const auto *source_name = frozen_blocks ? "sources.json" : "provenance.json";
  for (const auto *name : {"catalog.json", payload_name, source_name}) {
    check(fs::is_regular_file(fs::symlink_status(library / name)), "Missing picker document: " + (library / name).string());
    const auto raw = bytes(project_file(library, name));
    if (document_pins.isMember(name))
      check(document_pins[name] == sha(raw), "Changed picker document: " + (library / name).string());
    snapshot.documents.emplace(name, raw);
    documents[name] = frozen_blocks && name == payload_name ? payload_map(raw) : parse_manifest(raw, name);
  }
  const J &catalog = documents["catalog.json"], &payloads = documents[payload_name], &provenance = documents[source_name];
  check(catalog.isArray() && !catalog.empty() && payloads.isObject() && provenance.isObject(),
        "Picker catalog, payloads or provenance has an unsupported structure");
  std::set<std::string> ids, expected_files;
  for (const auto &row : catalog) {
    check(row.isObject() && row["id"].isString(), "Missing picker card ID");
    const auto id = row["id"].asString();
    check_inventory_relative(id);
    check(Path(id).filename() == id && ids.insert(id).second, "Invalid or repeated picker card ID: " + id);
    const auto &assets = payloads[id], &donor = provenance[id];
    check(assets.isObject() && !assets.empty(), "Missing picker payload join for card " + id);
    check(donor.isObject() && (donor["selector"].isNull() || donor["selector"].isString()),
          "Missing or unsupported picker donor join for card " + id);
    for (const auto &name : assets.getMemberNames()) {
      check_inventory_relative(name);
      const auto path = "blocks/" + id + "/" + name;
      check_asset(library, path, assets[name], "payload for card " + id);
      expected_files.insert(path);
    }
    auto donors = donor_files(corpus, id, donor, assets, frozen_blocks);
    const auto payload_pin = compact_hash(assets);
    const auto donor_pin = compact_hash(object({
        {"origin", donor["files"].isArray() ? donor["origin"] : donor},
        {"selector", donor["selector"]}, {"files", donors}}));
    const auto implementation = compact_hash(object({{"schema", "unllm.picker-implementation/1"},
        {"payload_map_sha256", payload_pin}, {"donor_identity_sha256", donor_pin}}));
    snapshot.cards.push_back({row, assets, donor, std::move(donors), payload_pin, donor_pin, implementation});
  }
  for (const auto &id : payloads.getMemberNames())
    check(ids.contains(id), "Picker payload references an unknown card: " + id);
  for (const auto &id : provenance.getMemberNames())
    check(ids.contains(id), "Picker provenance references an unknown card: " + id);
  for (const auto &entry : fs::recursive_directory_iterator(library / "blocks")) {
    if (fs::is_directory(entry.symlink_status()))
      continue;
    const auto path = entry.path().lexically_relative(library).generic_string();
    check(fs::is_regular_file(entry.symlink_status()) && expected_files.erase(path) == 1,
          "Unmanifested picker payload: " + path);
  }
  check(expected_files.empty(), "Incomplete picker payload file inventory");
  return snapshot;
}
} // namespace v5
