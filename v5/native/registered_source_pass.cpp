#include "registered_source_pass.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "upstream_documentation.hpp"
#include <algorithm>

namespace v5 {
namespace {
constexpr auto schema = "brick-miner.registered-exploratory-source-pass/1";

J pinned_catalog_json(const Path &catalog, const std::string &member, const J &pin) {
  const auto file = project_file(catalog,member);
  check(pin.isString() && fs::is_regular_file(file) && fs::file_size(file) <= 16 * 1024 * 1024,
        "Invalid registered source comparison member");
  const auto data = bytes(file);
  check(sha(data) == pin.asString(), "Registered source comparison pin differs: " + member);
  return parse(data);
}

struct Evidence {
  J manifest, rows, classes;
};

Evidence comparison_evidence(const Path &catalog, const J &comparison) {
  const auto manifest = pinned_catalog_json(catalog,"manifest.json",comparison["live_manifest_sha256"]);
  const auto &pins = manifest["files"];
  const auto definitions = pinned_catalog_json(catalog,"bundle/providers/contracts.json",
      pins["bundle/providers/contracts.json"]);
  const auto contracts = pinned_catalog_json(catalog,"contracts.json",pins["contracts.json"]);
  const auto bundle = catalog / "bundle";
  Evidence evidence{manifest,array(),array()};
  for (const auto &contract : contracts) {
    if (contract["qualification"]["level"] != "ordinary-emission-tested")
      continue;
    const auto &iface = contract["interface"];
    const auto row = select_binding(definitions["providers"],contract["capability_id"].asString(),
        contract["provider_id"].asString(),iface["structural_input"].asString(),iface["structural_output"].asString());
    const auto binding = file_binding_identity(row,bundle);
    check(iface["callable"] == binding["call"] && contract["source"]["implementation_sha256"] == binding["header_sha256"],
          "Registered source comparison contract names different material");
    evidence.rows.append(object({{"binding",binding},{"operation",contract["capability_id"]},
        {"contract_sha256",sha(dump(contract))},{"source",contract["source"]}}));
  }
  if (pins.isMember("qualified-bindings.json")) {
    const auto exact = pinned_catalog_json(catalog,"qualified-bindings.json",pins["qualified-bindings.json"]);
    for (const auto &entry : exact["records"]) {
      const auto &binding = entry["binding"];
      const auto member = entry["contract"].asString();
      const auto contract = pinned_catalog_json(catalog,member,pins[member]);
      const auto &key = binding["key"], &iface = contract["interface"];
      const auto &rows = definitions["providers"];
      const auto matches = [&](const J &raw) {
        return raw["id"] == key["binding_id"] && raw["brick"] == key["component_id"] &&
            raw["from"] == key["from"] && raw["to"] == key["to"];
      };
      const auto raw = std::find_if(rows.begin(),rows.end(),matches);
      check(raw != rows.end() && std::count_if(rows.begin(),rows.end(),matches) == 1,
            "Registered source exact view lacks a unique raw binding");
      auto current = file_binding_identity(*raw,bundle);
      current["contract_sha256"] = pins[member];
      current["qualification"] = "ordinary-emission-tested";
      check(binding == current && iface["callable"] == binding["call"] &&
            contract["source"]["implementation_sha256"] == binding["header_sha256"],
            "Registered source exact view disagrees with its contract");
      evidence.rows.append(object({{"binding",binding},{"operation",contract["capability_id"]},
          {"contract_sha256",pins[member]},{"source",contract["source"]}}));
    }
  }
  if (pins.isMember("class-contracts.json")) {
    evidence.classes = pinned_catalog_json(catalog,"class-contracts.json",pins["class-contracts.json"]);
    for (const auto &contract : evidence.classes)
      if (contract["qualification"]["level"] == "ordinary-header-tested") {
        const auto member = "bundle/" + contract["source"]["header"].asString();
        check(pins[member] == contract["source"]["implementation_sha256"] &&
              digest(project_file(catalog,member)) == pins[member].asString(),
              "Registered source class implementation differs from its pinned header");
      }
  }
  return evidence;
}

bool same_source(const J &expected, const J &record) {
  return expected["id"] == record["id"] && expected["sha256"] == record["archive_sha256"] &&
      expected["revision"] == record["revision"];
}

J test_fixture(const J &test) {
  if (!test["locator"].isString())
    return test;
  const auto locator = test["locator"].asString();
  const bool fixture = locator.ends_with(".json") &&
      (locator.starts_with("fixtures/") || locator.starts_with("v5/fixtures/"));
  if (!fixture)
    return test;
  const auto file = project_file(locator.starts_with("v5/") ? root : v5_root(),locator);
  if (!fs::is_regular_file(file) || fs::file_size(file) > 1024 * 1024)
    return object({{"locator",locator},{"state","missing_or_oversized_fixture"}});
  const auto content = bytes(file), pin = sha(content);
  const auto value = parse(content);
  const J binding = value.isObject() ? value["binding"] : J();
  const bool explicit_pin = test["sha256"].isString();
  check(!explicit_pin || test["sha256"] == pin, "Registered operation fixture pin differs");
  return object({{"locator",locator},{"sha256",pin},{"binding",binding},
      {"state",explicit_pin ? "verified_registration_pin" : "observed_registry_fixture"}});
}

bool confirmed_link(const J &link, const J &test, const J &source) {
  const auto &binding = link["binding"];
  const auto &fixture = test["binding"];
  if (fixture.isObject() && fixture["binding_id"] == binding["key"]["binding_id"])
    return fixture == binding["key"];
  return link["match"] == "target_and_callable" ||
      std::any_of(source["members"].begin(),source["members"].end(),[&](const J &member) {
        return member.isArray() && member[1u] == binding["header_sha256"];
      });
}

J row_operation(const J &source, const J &grant, const J &operation, const Evidence &evidence) {
  auto test = test_fixture(operation["test"]);
  J target = operation["target"];
  if (target.isNull() && operation["route"] == "composition")
    for (const auto &peer : grant["operations"])
      if (peer["route"] == "composition" && peer["target"].isString()) {
        check(target.isNull() || target == peer["target"], "Ambiguous registered composition target");
        target = peer["target"];
      }
  auto result = object({{"target",target},{"callable",operation["callable"]},{"route",operation["route"]},
      {"selector",operation["selector"]},{"registration_sha256",operation["registration_sha256"]},
      {"test",test},{"ordinary_execution_scheduled",false}});
  if (operation["route"] == "composition") {
    result["state"] = "composition_scope";
    return result;
  }
  auto qualified = array(), classes = array(), live = array(), prior = array();
  for (const auto &row : evidence.rows) {
    const auto &binding = row["binding"];
    if (!same_source(source,row["source"]) ||
        (target.isString() && target != row["operation"] && target != binding["key"]["binding_id"]) ||
        (operation["callable"].isString() && operation["callable"] != binding["call"]))
      continue;
    const auto &fixture = test["binding"];
    if (fixture.isObject() && fixture["binding_id"] == binding["key"]["binding_id"] && fixture != binding["key"])
      continue;
    qualified.append(row);
  }
  if (target.isNull() && operation["registration_kind"] == "source_selector") {
    for (const auto &contract : evidence.classes)
      if (same_source(source,contract["source"]) && contract["qualification"]["level"] == "ordinary-header-tested") {
        const auto &iface = contract["interface"], &proof = contract["source"], &members = source["members"];
        const auto header = proof["header"].asString();
        check(members[header].isArray() && members[header][1u] == proof["implementation_sha256"],
              "Registered source class header differs from its contract");
        std::set<std::string> methods;
        for (const auto &method : iface["methods"])
          methods.insert(iface["type"].asString() + "::" + method["member"].asString());
        check(methods.size() == source["symbols"].size() &&
              std::all_of(source["symbols"].begin(),source["symbols"].end(),
                  [&](const J &symbol) { return methods.contains(symbol.asString()); }),
              "Registered source class methods differ from its approved symbols");
        classes.append(object({{"provider",contract["provider_id"]},{"source",contract["source"]},
            {"contract_sha256",sha(dump(contract))},{"methods",contract["interface"]["methods"]}}));
      }
    if (qualified.size() + classes.size() > 1) {
      result["state"] = "ambiguous_registered_target";
      return result;
    }
    if (qualified.size() == 1) {
      result["target"] = qualified[0u]["binding"]["key"]["binding_id"];
      result["callable"] = qualified[0u]["binding"]["call"];
    }
    if (classes.size() == 1)
      result["target"] = classes[0u]["provider"];
  }
  for (const auto &link : operation["coverage"]["live"])
    if (confirmed_link(link,test,source))
      live.append(link);
  for (const auto &link : operation["coverage"]["detached"])
    if (confirmed_link(link,test,source))
      prior.append(link);
  result["live_qualified"] = qualified;
  result["live_class"] = classes;
  result["live_registration"] = live;
  result["prior_detached"] = prior;
  result["state"] = !qualified.empty() || !classes.empty() ? "covered_live_qualified"
      : !prior.empty() ? "known_detached_binding"
      : !live.empty() ? "existing_live_registration"
      : target.isString() ? "no_exact_scoped_binding_or_worker" : "unresolved_registered_target";
  return result;
}

using MemberPins = std::map<std::string,std::string>;

MemberPins declared_members(const J &source) {
  MemberPins pins;
  const auto &members = source["members"];
  for (const auto &name : members.getMemberNames()) {
    const auto &member = members[name];
    check(member.isArray() && member.size() == 2 &&
          pins.emplace(member[0u].asString(),member[1u].asString()).second,
          "Invalid registered source member pins");
  }
  if (source["method"] == "reviewed-local-git-archive" && source["rights"]["notice_sha256"].isString())
    pins.emplace("LICENSE",source["rights"]["notice_sha256"].asString());
  return pins;
}
} // namespace

J inspect_unscouted_sources(const J &registry, const Path &catalog, const J &comparison,
                            const J &grant_review, const J &frozen) {
  const auto &unscouted = grant_review["operation_eligibility"]["unscouted_sources"];
  const auto &grants = grant_review["grants"];
  check(unscouted.isArray() && grant_review["comparison_budget_matches"].isBool(),
        "Missing registered operation pass inputs");
  const auto evidence = comparison_evidence(catalog,comparison);
  std::map<std::string,MemberPins> archives;
  std::vector<std::pair<const J *,const J *>> scopes;
  for (const auto &id : unscouted) {
    const auto source = std::find_if(registry["sources"].begin(),registry["sources"].end(),
        [&](const J &entry) { return entry["id"] == id; });
    const auto grant = std::find_if(grants.begin(),grants.end(),[&](const J &entry) { return entry["source"] == id; });
    check(source != registry["sources"].end() && grant != grants.end() &&
          source->isObject() && (*source)["approval"] == "local-pilot" &&
          (*grant)["archive_pin_verified"] == true && (*grant)["registry_entry_sha256"] == compact_hash(*source),
          "Unscouted pass crossed its local source grant");
    scopes.emplace_back(&*source,&*grant);
    auto &pins = archives[(*source)["archive"].asString()];
    for (const auto &[member,pin] : declared_members(*source)) {
      const auto [pos,inserted] = pins.emplace(member,pin);
      check(inserted || pos->second == pin, "Conflicting source member pins under one archive");
    }
  }
  unsigned member_reads = 0, member_archives = 0;
  for (const auto &[archive,pins] : archives) {
    if (pins.empty())
      continue;
    ++member_archives;
    member_reads += pins.size();
    // The archive digest is verified by grant_review on every readback.
    if (!frozen.isNull())
      continue;
    std::set<std::string> wanted;
    for (const auto &[member,pin] : pins)
      wanted.insert(member);
    for (const auto &[member,data] : packaged_evidence_members(archive,wanted))
      check(sha(data) == pins.at(member), "Registered exploratory member pin differs: " + member);
  }

  auto records = array(), states = object();
  unsigned operations = 0;
  for (const auto &[source,grant] : scopes) {
    auto fixtures = array();
    for (const auto &operation : (*grant)["operations"]) {
      auto row = row_operation(*source,*grant,operation,evidence);
      const auto state = row["state"].asString();
      states[state] = states.get(state,0u).asUInt() + 1;
      fixtures.append(std::move(row));
      ++operations;
    }
    auto members = object(), local_files = object(), units = array();
    for (const auto &[member,pin] : declared_members(*source))
      members[member] = pin;
    const auto &files = (*source)["files"], &catalog_pins = evidence.manifest["files"];
    for (const auto &file : files.getMemberNames()) {
      check(digest(file) == files[file].asString(), "Registered exploratory local file differs: " + file);
      local_files[file] = files[file];
    }
    if ((*source)["source_unit_sha256"].isString())
      for (const auto &member : catalog_pins.getMemberNames())
        if (member.find("/upstream/src/") != member.npos && catalog_pins[member] == (*source)["source_unit_sha256"]) {
          check(digest(project_file(catalog,member)) == catalog_pins[member].asString(), "Registered source unit pin differs");
          units.append(object({{"member",member},{"sha256",catalog_pins[member]}}));
        }
    records.append(object({{"source",(*source)["id"]},{"revision",(*source)["revision"]},
        {"archive_sha256",(*source)["sha256"]},{"registry_entry_sha256",(*grant)["registry_entry_sha256"]},
        {"rights_scope",(*source)["rights"]["scope"]},{"worker_scope","existing registered queue jobs only"},
        {"archive_members",members},{"local_files",local_files},{"catalog_source_units",units},
        {"operations",fixtures}}));
  }
  const auto result = object({{"schema",schema},{"comparison_manifest_sha256",comparison["live_manifest_sha256"]},
      {"comparison_budget_matches",grant_review["comparison_budget_matches"]},{"source_ids",unscouted},
      {"sources",records},{"operation_dispositions",states},
      {"counts",object({{"source_scopes",records.size()},{"distinct_archives",Json::UInt(archives.size())},
          {"archives_with_member_evidence",member_archives},{"distinct_archive_members",member_reads},
          {"operation_registrations",operations}})},
      {"scope","Resolve the remaining local grant registrations against pinned source and operation evidence. "
               "Existing worker eligibility is determined by the ordinary queue."}});
  check(frozen.isNull() || dump(result) == dump(frozen), "Frozen registered source pass differs from its evidence");
  return result;
}
} // namespace v5
