#include "retained_import.hpp"
#include "migration_reports.hpp"
#include <algorithm>

namespace v5 {
J approved_source_entry(const J &registry, const J &id) {
  J found;
  for (const auto &row : registry["sources"])
    if (row["id"] == id) {
      check(found.isNull(), "Repeated retained source entry");
      found = row;
    }
  check(registry["schema"] == "unllm.source-registry/1" && found["approval"] == "local-pilot",
        "Retained source entry is missing or lacks local approval");
  return found;
}

namespace {
bool rebuilt_member(const std::string &member) {
  return member == "contracts.json" || member == "contracts.sqlite" ||
         member == "coverage.json" || member == "cross-check.json" || member == "semantic-ports.json" ||
         member.starts_with("packs/brickcontracts/") || member.starts_with("facts/") ||
         member.starts_with("deduced/");
}

bool import_member(const std::string &member) {
  return member == retained_import_manifest || member == retained_import_record ||
         member.starts_with(std::string(retained_import_archive) + "/") ||
         member.starts_with("evidence/retained-bindings/");
}

void check_directory_import(const Path &archive, const J &proof, const J &key) {
  const auto spec = load(archive / "spec.json");
  const auto integration = load(archive / "integration.json");
  const auto &staged = integration["staged"];
  const auto &cases = spec["cases"];
  const auto prefix = join({key["binding_id"].asString(), key["from"].asString(),
      key["to"].asString(), proof["binding"]["call"].asString(), "", ""}, "|");
  check(spec["binding"] == key && proof["declaration"].asString().starts_with(prefix) &&
            staged["chain"] == array({key["binding_id"], "write_texts"}) &&
            integration["baseline"]["cases"] == staged["cases"] &&
            cases.isArray() && !cases.empty() && staged["cases"].size() == 2 * cases.size(),
        "Directory import lacks matching input and destination evidence");
  auto observations = array();
  for (const auto &fixture : cases) {
    const bool failed = fixture.isMember("error");
    check(failed ? fixture["error"].isString() : fixture["expected"].isArray(),
          "Directory import fixture has no independent expectation");
    for (const bool existed : {false, true})
      observations.append(object({{"case", fixture["name"]}, {"destination_existed", existed},
          {"exit", failed ? 1 : 0}, {"destination_exists", !failed || existed},
          {"output", failed ? (existed ? J("sentinel") : J()) : fixture["expected"]}}));
  }
  check(observations == staged["cases"], "Directory import effects differ from the pinned fixtures");
}
} // namespace

J retained_import_interface(bool batch) {
  return object({{"version", batch ? "unllm.retained-binding-import/2"
                                  : "unllm.retained-binding-import/1"},
                 {"record", retained_import_record}});
}

J retained_import_items(const J &record) {
  if (record.isNull())
    return array();
  return record["schema"] == retained_import_interface(true)["version"] ? record["imports"]
                                                                        : array({record});
}

std::string retained_import_path(const J &binding) {
  // Preserve the trim contract's already-sealed evidence paths in cumulative stages.
  if (binding["key"]["binding_id"] == "trim_lines")
    return retained_import_archive;
  const auto logical_id = binding["logical_id"].asString();
  check(logical_id.size() == 64 && logical_id.find_first_not_of("0123456789abcdef") == logical_id.npos,
        "Invalid retained import logical binding ID");
  return "evidence/retained-bindings/" + logical_id;
}

RetainedImport describe_retained_import(const Path &package, const std::string &parent_pin,
                                        const std::string &detached_pin,
                                        const std::string &archive_path) {
  const auto raw_parent = bytes(package / retained_import_manifest);
  const auto parent = parse(raw_parent);
  const auto archive = project_file(package, archive_path);
  const auto raw_detached = bytes(archive / "manifest.json");
  const auto detached = parse(raw_detached);
  check(sha(raw_parent) == parent_pin && parent["schema"] == "unllm.staged-acquisition/1" &&
            parent["baseline_sha256"] == base_hash.c_str() &&
            parent["status"] == "local staged review" &&
            !parent["interfaces"].isMember("retained_binding_import") &&
            parent["interfaces"]["semantic_ports"]["version"] == "unllm.semantic-ports/1" &&
            parent["files"].isObject(),
        "Retained import parent manifest differs from pin");
  check(sha(raw_detached) == detached_pin &&
            detached["schema"] == "unllm.binding-qualification-stage/1" &&
            detached["catalog_sha256"].asString() == parent_pin &&
            detached["active_manifest_sha256"] == parent["baseline_sha256"],
        "Detached import does not belong to the pinned parent");
  const auto &files = detached["files"];
  auto members = tree_hashes(archive);
  members.removeMember("manifest.json");
  check(members == files && !files.isMember("domain.json"),
        "Imported evidence file inventory or scope differs");
  const auto citing = [&](const std::string &member) {
    check(files.isMember(member), "Missing pinned retained evidence: " + member);
    return archive_path + "/" + member;
  };

  const auto original = load(package / citing("contract.json"));
  const auto proof = load(package / citing("source.json"));
  const auto payload = load(package / citing("payload.json"));
  const auto tested = load(package / citing("tested-programs.json"));
  const auto &qualification = original["qualification"];
  const auto &iface = original["interface"];
  const auto &raw = proof["binding"];
  const auto bundle = package / "bundle";
  const bool directory = raw["from"] == "in:inode/directory";
  const auto binding = select_binding(load(bundle / "providers/contracts.json")["providers"],
      original["capability_id"].asString(), original["provider_id"].asString(),
      iface["structural_input"].asString(), iface["structural_output"].asString());
  check(binding == raw && raw["id"] == raw["effect"] && raw["args"] == array() &&
            (raw["from"] == "strings" || directory) && raw["to"] == "strings" && !raw.isMember("when") &&
            iface["parameters"] == object() && iface["callable"] == raw["call"] &&
            original["legacy_brick"] == raw["brick"] &&
            !proof.isMember("alias") &&
            original["claims"]["state_protocol"]["status"] == "not-applicable" &&
            qualification["level"] == "ordinary-emission-tested",
        "Import requires an exact qualified string transform or directory reader");
  auto identity = file_binding_identity(raw, bundle);
  identity["contract_sha256"] = files["contract.json"];
  identity["qualification"] = qualification["level"];
  check(detached["binding_id"] == identity["logical_id"] &&
            payload["schema"] == "unllm.staged-binding-qualifications/1" &&
            payload["catalog_sha256"] == detached["catalog_sha256"] &&
            payload["qualified_logical_id"] == identity["logical_id"] &&
            payload["contract_file"] == "contract.json" &&
            payload["bindings"] == array({identity}),
        "Retained evidence identifies a different binding");
  verify_binding_records(archive, payload["bindings"]);

  const auto &source = original["source"];
  const auto &source_id = source["id"];
  const auto parent_registry_pin = digest(package / "sources.json");
  const auto parent_entry = approved_source_entry(load(package / "sources.json"), source_id);
  const auto original_entry = approved_source_entry(load(package / citing("sources.json")), source_id);
  check(parent_registry_pin == parent["files"]["sources.json"].asString() &&
            source["source_registry_sha256"] == files["sources.json"] &&
            parent_entry == original_entry && source["revision"] == original_entry["revision"] &&
            source["archive_sha256"] == original_entry["sha256"] &&
            proof["source_id"] == source_id && proof["revision"] == source["revision"] &&
            proof["archive_sha256"] == source["archive_sha256"],
        "Approved source differs between retained import registries");
  const auto header = source["header"].asString();
  const auto &closure = proof["unchanged_members"];
  check(closure.isMember(header) &&
            source["implementation_sha256"] == identity["header_sha256"] &&
            files["original/" + header] == identity["header_sha256"],
        "Retained source proof omits the exact implementation");
  for (const auto &member : closure.getMemberNames()) {
    const auto hash = closure[member][1];
    citing("original/" + member);
    check(files["original/" + member] == hash && parent["files"]["bundle/" + member] == hash,
          "Retained import changed source member: " + member);
  }

  check(tested["verdict"] == "passed" && qualification["independent"] == "standalone.json" &&
            qualification["integration"] == "integration.json" &&
            original["fingerprint"]["suite_sha256"] == files["spec.json"] &&
            original["fingerprint"]["observations_sha256"] == files["standalone.json"],
        "Retained qualification or fingerprint evidence differs");
  for (const auto *name : {"standalone", "integration", "environment", "spec"}) {
    const std::string key = name;
    citing(key + ".json");
    check(tested[key + "_sha256"] == files[key + ".json"],
          "Retained test receipt does not pin " + key);
  }
  if (directory)
    check_directory_import(archive, proof, identity["key"]);

  auto contract = original;
  contract["source"]["source_registry_sha256"] = parent_registry_pin;
  for (const auto *name : {"independent", "integration"})
    contract["qualification"][name] = citing(qualification[name].asString());
  for (const auto &name : contract["claims"].getMemberNames())
    for (auto &reference : contract["claims"][name]["evidence"])
      reference = citing(reference.asString());
  validate(contract, load(package / "contract.schema.json"));
  return {parent,
          object({{"schema", retained_import_interface()["version"]},
                  {"parent_sha256", parent_pin}, {"detached_manifest_sha256", detached_pin},
                  {"binding", identity}, {"qualification_scope", qualification["scope"]},
                  {"original_contract_sha256", files["contract.json"]},
                  {"original_registry_sha256", files["sources.json"]},
                  {"parent_registry_sha256", parent_registry_pin},
                  {"source_entry_sha256", sha(dump(parent_entry))},
                  {"projected_contract_sha256", sha(dump(contract))}}),
          contract, semantic_ports(contract, raw, object())};
}

void verify_retained_import(const Path &package, J manifest, J contracts) {
  const auto files = manifest["files"];
  manifest.removeMember("files");
  const auto view = manifest["interfaces"].get("retained_binding_import", J{});
  if (view.isNull()) {
    const auto names = files.getMemberNames();
    check(std::none_of(names.begin(), names.end(), import_member),
          "Retained import files require a versioned manifest interface");
    for (const auto &contract : contracts)
      check(!import_member(contract["qualification"]["independent"].asString()) &&
                !import_member(contract["qualification"]["integration"].asString()),
            "Retained import qualification requires its lineage archive");
    return;
  }
  const bool batch = view == retained_import_interface(true);
  check(batch || view == retained_import_interface(), "Unknown retained import interface");
  const auto record = load(package / retained_import_record);
  const auto parent_pin = record["parent_sha256"].asString();
  const auto items = retained_import_items(record);
  auto ports = load(package / "semantic-ports.json");
  check(items.isArray() && !items.empty() && items.size() <= contracts.size() &&
            items.size() <= ports.size() / 2 &&
            (batch ? record == object({{"schema", retained_import_interface(true)["version"]},
                                       {"parent_sha256", parent_pin}, {"imports", items}})
                   : items.size() == 1),
        "Invalid retained import record set");
  const auto retained_contracts = contracts.size() - items.size(),
             retained_ports = ports.size() - items.size() * 2;
  std::set<std::string> archives, binding_ids;
  J parent;
  for (Json::ArrayIndex i = 0; i < items.size(); ++i) {
    const auto &item = items[i];
    const auto archive = batch ? retained_import_path(item["binding"]) : retained_import_archive;
    check(archives.insert(archive + "/").second &&
              binding_ids.insert(item["binding"]["logical_id"].asString()).second,
          "Duplicate retained import binding or archive");
    const auto input = describe_retained_import(package, parent_pin,
        item["detached_manifest_sha256"].asString(), archive);
    auto expected = input.record;
    if (batch)
      expected["archive"] = archive;
    check(item == expected && contracts[retained_contracts + i] == input.contract,
          "Projected retained contract differs from pinned import");
    for (Json::ArrayIndex direction = 0; direction < input.ports.size(); ++direction)
      check(ports[retained_ports + i * 2 + direction] == input.ports[direction],
            "Retained import requires explicit unknown port semantics");
    parent = input.parent_manifest;
  }
  contracts.resize(retained_contracts);
  ports.resize(retained_ports);
  const auto prior_files = parent["files"];
  parent.removeMember("files");
  manifest["interfaces"].removeMember("retained_binding_import");
  check(manifest == parent && sha(dump(contracts)) == prior_files["contracts.json"].asString(),
        "Retained import changed existing contract or manifest metadata");
  check(sha(dump(ports)) == prior_files["semantic-ports.json"].asString(),
        "Retained import changed existing semantic port rows");
  for (const auto &member : prior_files.getMemberNames())
    if (!rebuilt_member(member))
      check(files[member] == prior_files[member], "Retained import changed inherited file: " + member);
  for (const auto &member : files.getMemberNames())
    check(prior_files.isMember(member) || rebuilt_member(member) ||
              member == retained_import_record || member == retained_import_manifest ||
              std::any_of(archives.begin(), archives.end(), [&](const auto &archive) {
                return member.starts_with(archive);
              }),
          "Retained import added an unexpected file: " + member);
}
} // namespace v5
