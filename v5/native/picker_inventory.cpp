#include "picker_inventory.hpp"
#include "pilot.hpp"
#include <memory>

namespace v5 {
namespace {
bool hex_pin(const J &value, std::size_t length) {
  if (!value.isString())
    return false;
  const auto pin = value.asString();
  return pin.size() == length && pin.find_first_not_of("0123456789abcdef") == pin.npos;
}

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

void check_relative(const std::string &name) {
  const Path path(name);
  check(!name.empty() && name.find('\0') == name.npos && path.is_relative() &&
            path.lexically_normal() == path && path.filename() != "." && !path.filename().empty(),
        "Invalid picker relative path: " + name);
  for (const auto &part : path)
    check(part != "..", "Invalid picker relative path: " + name);
}

void check_asset(const Path &root, const std::string &name, const J &pin, const std::string &context) {
  check_relative(name);
  check(hex_pin(pin, 64), "Invalid picker " + context + " digest: " + name);
  check(fs::is_regular_file(fs::symlink_status(root / name)), "Missing picker " + context + ": " + name);
  check(pin == digest(project_file(root, name)), "Changed picker " + context + ": " + name);
}

bool has_origin_identity(const J &origin) {
  return origin.isObject() &&
         ((origin["repository"].isString() && !origin["repository"].asString().empty() &&
           (hex_pin(origin["commit"], 40) ||
            (hex_pin(origin["revision"], 40) && hex_pin(origin["source_archive_sha256"], 64)))) ||
          (origin["url"].isString() && origin["package"].isString() && origin["version"].isString() &&
           hex_pin(origin["artifact_sha256"], 64)));
}
} // namespace

PickerInventory read_picker_inventory(const Path &library, const Path &corpus, const J &document_pins) {
  PickerInventory snapshot;
  J documents = object();
  for (const auto *name : {"catalog.json", "payloads.json", "provenance.json"}) {
    check(fs::is_regular_file(fs::symlink_status(library / name)), "Missing picker document: " + (library / name).string());
    const auto raw = bytes(project_file(library, name));
    if (document_pins.isMember(name))
      check(document_pins[name] == sha(raw), "Changed picker document: " + (library / name).string());
    snapshot.documents.emplace(name, raw);
    documents[name] = parse_manifest(raw, name);
  }
  const J &catalog = documents["catalog.json"], &payloads = documents["payloads.json"],
          &provenance = documents["provenance.json"];
  check(catalog.isArray() && !catalog.empty() && payloads.isObject() && provenance.isObject(),
        "Picker catalog, payloads or provenance has an unsupported structure");
  std::set<std::string> ids, expected_files;
  for (const auto &row : catalog) {
    check(row.isObject() && row["id"].isString(), "Missing picker card ID");
    const auto id = row["id"].asString();
    check_relative(id);
    check(Path(id).filename() == id && ids.insert(id).second, "Invalid or repeated picker card ID: " + id);
    const auto &assets = payloads[id], &donor = provenance[id];
    check(assets.isObject() && !assets.empty(), "Missing picker payload join for card " + id);
    check(donor.isObject() && has_origin_identity(donor["origin"]) &&
              donor["files"].isArray() && !donor["files"].empty() &&
              (donor["selector"].isNull() || donor["selector"].isString()),
          "Missing or unsupported picker donor join for card " + id);
    for (const auto &name : assets.getMemberNames()) {
      check_relative(name);
      const auto path = "blocks/" + id + "/" + name;
      check_asset(library, path, assets[name], "payload for card " + id);
      expected_files.insert(path);
    }
    auto donors = object();
    for (const auto &file : donor["files"]) {
      check(file.isObject() && file["path"].isString(), "Invalid picker donor file for card " + id);
      const auto path = file["path"].asString();
      check(!donors.isMember(path), "Repeated picker donor file for card " + id + ": " + path);
      check_asset(corpus, path, file["sha256"], "donor file for card " + id);
      donors[path] = file["sha256"];
    }
    const auto payload_pin = compact_hash(assets);
    const auto donor_pin = compact_hash(object({{"origin", donor["origin"]}, {"selector", donor["selector"]},
                                                {"files", donors}}));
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
