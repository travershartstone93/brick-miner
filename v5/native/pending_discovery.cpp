#include "migration_reports.hpp"
#include "pilot.hpp"
#include "retained_import.hpp"
#include <QByteArray>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
constexpr auto local_archive = "reviewed-local-git-archive";

bool has(const J &values, const J &target) {
  return values.isArray() && std::find(values.begin(), values.end(), target) != values.end();
}

struct SourceMaterial {
  J pins;
  std::vector<Strings> declarations;
  J gallery;
};

std::string pinned_member(const J &source, const std::string &field) {
  const auto path = source[field].asString(), pin = source[field + "_sha256"].asString();
  const auto revision = source[field + "_revision"].asString();
  check(!path.empty() && !pin.empty(), "Missing source document pin");
  check(revision.empty() || (revision.size() == 40 && revision.find_first_not_of("0123456789abcdef") == revision.npos),
        "Source document revision is not immutable");
  const auto content = revision.empty() ? archive_member(source, path)
      : run({"git", "-C", main_repo, "show", revision + ":" + path});
  check(sha(content) == pin, "Source document differs from its pin: " + path);
  return content;
}

SourceMaterial inspect_source(const J &source) {
  check(digest(source["archive"].asString()) == source["sha256"].asString() &&
            sha(archive_member(source, "LICENSE")) == source["rights"]["notice_sha256"].asString(),
        "Retained archive or notice differs from source approval");
  const auto &members = source["members"];
  for (const auto &member : members.getMemberNames())
    check(sha(archive_member(source, members[member][0].asString())) == members[member][1].asString(),
          "Retained member differs from its source pin: " + member);

  SourceMaterial material{object({{"archive_sha256", source["sha256"]}, {"revision", source["revision"]},
      {"license_notice_sha256", source["rights"]["notice_sha256"]}, {"members", members}}), {}, {}};
  if (source["documentation_sha256"].isString() && source["documentation"].asString().ends_with("operations.tsv")) {
    std::istringstream lines(pinned_member(source, "documentation"));
    for (std::string line; std::getline(lines, line);) {
      if (std::count(line.begin(), line.end(), '|') < 5)
        continue;
      Strings fields;
      std::istringstream row(line);
      for (std::string value; fields.size() != 5 && std::getline(row, value, '|');)
        fields.push_back(value);
      material.declarations.push_back(std::move(fields));
    }
    material.pins["documentation_sha256"] = source["documentation_sha256"];
  }
  if (source["examples_sha256"].isString() && source["examples"].asString().ends_with("behavior-fixtures.json")) {
    material.gallery = parse(pinned_member(source, "examples"));
    check(material.gallery["cases"].isObject() && material.gallery["files_hex"].isObject(),
          "Unknown retained behavior gallery shape");
    material.pins["examples_sha256"] = source["examples_sha256"];
    material.pins["examples_origin"] = source["examples_revision"].isString()
        ? source["examples_revision"] : source["revision"];
  }
  return material;
}

std::string gallery_input(const J &gallery, const J &entry) {
  const auto &encoded = gallery["files_hex"][entry["source"].asString()];
  const auto hex = QByteArray::fromStdString(encoded.asString());
  const auto data = QByteArray::fromHex(hex);
  check(encoded.isString() && data.toHex() == hex, "Gallery fixture bytes are missing or noncanonical");
  return data.toStdString();
}

J gallery_example(const J &gallery, const J &raw, const J &types) {
  const auto &entry = gallery["cases"][raw["id"].asString()];
  if (entry.isNull())
    return {};
  const auto name = raw["id"].asString();
  const auto from = raw["from"].asString(), to = raw["to"].asString();
  const auto file_input = "in:" + entry["input_type"].asString();
  const auto &parameters = entry["params"];
  check(entry["input_type"].isString() && (from == file_input || !from.starts_with("in:")) &&
            (to.starts_with("out:") ? to == "out:" + entry["output_type"].asString()
                                    : entry["output_type"] == "application/json") &&
            parameters.isObject() && parameters.getMemberNames() == types.getMemberNames(),
        "Gallery case differs from declared binding ports or parameters: " + name);
  for (const auto &parameter : parameters.getMemberNames())
    check(types[parameter] == "text" && parameters[parameter].isString(),
          "Gallery case differs from the declared argument type: " + parameter);
  const auto data = gallery_input(gallery, entry);
  check(entry.isMember("expected") != entry.isMember("check"), "Ambiguous gallery oracle");
  if (entry.isMember("expected") && (to == "strings" || to == "integers")) {
    const auto &expected = entry["expected"];
    check(expected.isArray() && std::all_of(expected.begin(), expected.end(), [&](const auto &item) {
          return to == "strings" ? item.isString() : item.isIntegral();
        }), "Gallery values differ from the declared output type: " + name);
  }
  const auto kind = entry.isMember("expected") ? "expected_value" : "named_test";
  return object({{"kind", kind}, {"case", raw["id"]}, {"input_sha256", sha(data)},
                 {"input_bytes", Json::UInt64(data.size())}, {"assertion", entry},
                 {"input_companion_required", from != file_input}, {"output_companion_required", !to.starts_with("out:")}});
}

J source_match(const J &registry, const J &source, const std::string &member,
               const SourceMaterial &material, const J &raw, const J &outcomes) {
  const auto &defined = outcomes[raw["effect"].asString()]["parameters"];
  const auto types = defined.isNull() ? object() : defined;
  Strings parameters;
  for (const auto &arg : raw["args"])
    parameters.push_back(arg.asString() + ":" + types[arg.asString()].asString());
  const Strings exact{raw["id"].asString(), raw["from"].asString(), raw["to"].asString(),
                      raw["call"].asString(), join(parameters, ",")};
  const bool declared = std::find(material.declarations.begin(), material.declarations.end(), exact) != material.declarations.end();
  auto neighbors = array(), related = array(), direct = array();
  for (const auto &fields : material.declarations)
    if (fields != exact && fields[3] == exact[3])
      neighbors.append(string_array(fields));
  const auto &profiles = registry["qualification_batches"];
  for (const auto &id : profiles.getMemberNames())
    if (profiles[id]["source"] == source["id"] && profiles[id]["member"].asString() == member)
      related.append(object({{"id", id}, {"probe_schema", profiles[id]["probe_schema"]},
                             {"exact_rule", has(profiles[id]["rules"], raw["id"])}}));
  for (const auto &job : registry["jobs"])
    if (job["target"] == raw["id"] && job["source"] == source["id"] &&
        job["route"] == "direct" && job["callable"] == raw["call"] && job["tests"].isString())
      direct.append(job["tests"]);
  auto result = object({{"source", source["id"]}, {"member", member}, {"pins", material.pins},
      {"callable_listed", has(source["symbols"], raw["call"])}, {"exact_direct_job_fixtures", direct},
      {"exact_declaration", declared}, {"related_declarations", neighbors}, {"related_profiles", related}});
  if (declared)
    result["archive_example"] = gallery_example(material.gallery, raw, types);
  return result;
}
J source_discovery(const Path &package, const std::string &pin, const J &cohort,
                   const std::string &inventory_pin, const Path &registry, const std::string &registry_pin) {
  const auto source_bytes = bytes(registry);
  check(sha(source_bytes) == registry_pin, "Pending source registry changed");
  const auto registrations = parse(source_bytes);
  const auto bundle = package / "bundle";
  const auto definitions = load(bundle / "providers/contracts.json");
  std::map<std::string, J> raw;
  for (const auto &row : definitions["providers"])
    check(raw.emplace(compact_hash(row), row).second, "Duplicate raw binding digest");

  auto rows = array();
  auto counts = object({{"pending", 0}, {"exact_source_bytes", 0}, {"exact_declaration", 0},
      {"archived_examples", 0}, {"archived_expected_values", 0}, {"archived_named_tests", 0},
      {"archived_exact_file_inputs", 0}, {"archived_composed_file_inputs", 0},
      {"archived_parameter_free_value_examples", 0},
      {"callable_listed", 0}, {"direct_job", 0}, {"exact_reusable_profile", 0}});
  std::map<std::string, SourceMaterial> cache;
  for (const auto &pending : cohort["remaining"]) {
    if (pending["verdict"] != "pending-qualification")
      continue;
    const auto &binding = pending["binding"];
    const auto &row = raw.at(binding["binding_sha256"].asString());
    const auto name = row["header"].asString();
    auto identity = file_binding_identity(row, bundle);
    identity.removeMember("contract_sha256");
    identity.removeMember("qualification");
    check(identity == binding && pending["ledger_revision"] ==
              sha(dump(array({"binding", sha(dump(row)), identity["header_sha256"]}))),
          "Pending binding or ledger revision differs from the catalog");
    auto matches = array();
    std::set<std::string> found;
    for (const auto &source : registrations["sources"]) {
      if (source["approval"] != "local-pilot" || source["method"] != local_archive)
        continue;
      for (const auto &member : source["members"].getMemberNames()) {
        if (Path(member).filename() != name || source["members"][member][1] != binding["header_sha256"])
          continue;
        const auto id = source["id"].asString();
        if (!cache.contains(id))
          cache.emplace(id, inspect_source(source));
        const auto match = source_match(registrations, source, member, cache.at(id), row, definitions["outcomes"]);
        found.insert("exact_source_bytes");
        if (match["exact_declaration"].asBool()) found.insert("exact_declaration");
        if (match["callable_listed"].asBool()) found.insert("callable_listed");
        if (!match["exact_direct_job_fixtures"].empty()) found.insert("direct_job");
        for (const auto &profile : match["related_profiles"])
          if (profile["exact_rule"].asBool()) found.insert("exact_reusable_profile");
        if (match["archive_example"].isObject()) {
          const auto &example = match["archive_example"];
          const bool companion = example["input_companion_required"].asBool();
          const bool value = example["kind"] == "expected_value";
          found.insert("archived_examples");
          found.insert(value ? "archived_expected_values" : "archived_named_tests");
          found.insert(companion ? "archived_composed_file_inputs" : "archived_exact_file_inputs");
          if (value && !companion && row["args"].empty() && !row.isMember("when"))
            found.insert("archived_parameter_free_value_examples");
        }
        matches.append(match);
      }
    }
    for (const auto &signal : found)
      counts[signal] = counts[signal].asUInt() + 1;
    counts["pending"] = counts["pending"].asUInt() + 1;
    auto requirements = array();
    if (!found.contains("exact_source_bytes"))
      requirements.append("exact_source_bytes");
    if (!found.contains("callable_listed"))
      requirements.append("exact_callable_approval");
    if (!found.contains("direct_job") && !found.contains("exact_reusable_profile"))
      requirements.append("approved_qualification_route");
    requirements.append("independent_qualification_evidence");
    rows.append(object({{"binding", binding}, {"ledger_revision", pending["ledger_revision"]},
        {"local_sources", matches}, {"exact_source_bytes", found.contains("exact_source_bytes")},
        {"outstanding_requirements", requirements}, {"independent_qualification", "pending"},
        {"execution_performed", false}}));
  }
  return object({{"schema", "unllm.h1b-source-discovery/1"}, {"package_sha256", pin},
      {"inventory_sha256", inventory_pin}, {"registry_sha256", registry_pin},
      {"local_archive_count", Json::UInt64(cache.size())}, {"counts", counts}, {"results", rows},
      {"scope", "Exact retained project source discovery. Archived gallery cases are upstream examples."},
      {"stage_performed", false}});
}

J pending_source_report(const Path &package, const std::string &pin, const Path &regular,
                        const Path &inventory, const std::string &inventory_pin,
                        const Path &registry, const std::string &registry_pin) {
  const auto input = verified_active_cohort(package, pin, regular, inventory, inventory_pin, registry, registry_pin);
  auto report = source_discovery(package, pin, input["cohort"], inventory_pin, registry, registry_pin);
  report["review_sha256"] = input["review_sha256"];
  return report;
}
} // namespace

Path discover_pending_sources(const Path &package, const std::string &pin, const Path &regular,
                              const Path &inventory, const std::string &inventory_pin,
                              const Path &registry, const std::string &registry_pin) {
  const auto receipt = pending_source_report(package, pin, regular, inventory, inventory_pin, registry, registry_pin);
  const auto work = fresh_run("v5-h1b-source-discovery");
  write(work / ".receipt.json", receipt);
  const auto out = work / "receipt.json";
  fs::rename(work / ".receipt.json", out);
  return out;
}

namespace {
using LeadRows = std::map<std::string, Strings>;

LeadRows read_git_leads(const std::string &contents) {
  LeadRows leads;
  std::istringstream stream(contents);
  for (std::string line; std::getline(stream, line);) {
    std::istringstream fields(line);
    Strings row;
    for (std::string value; std::getline(fields, value, '\t');)
      row.push_back(value);
    check(row.size() == 5 && !row[0].empty(), "Git lead must contain binding, repository, revision, path and SHA-256");
    check(leads.emplace(row[0], row).second, "Repeated Git lead: " + row[0]);
  }
  return leads;
}

J put_material(const Path &stage, const std::string &bytes, const std::string &expected) {
  const auto hash = sha(bytes);
  check(hash == expected, "Source review material differs from its pin");
  const auto relative = "material/" + hash;
  const auto destination = stage / relative;
  if (!fs::exists(destination))
    save(destination, bytes);
  return object({{"path", relative}, {"sha256", hash}, {"bytes", Json::UInt64(bytes.size())}});
}

J archive_material(const Path &stage, const J &source) {
  const auto &pins = source["members"];
  check(digest(source["archive"].asString()) == source["sha256"].asString(),
        "Source archive changed before materialization");
  auto members = object();
  for (const auto &name : pins.getMemberNames())
    members[name] = put_material(stage, archive_member(source, pins[name][0].asString()), pins[name][1].asString());
  auto material = object({{"source_record", source}, {"members", members},
      {"project_license", put_material(stage, archive_member(source, "LICENSE"),
                                      source["rights"]["notice_sha256"].asString())}});
  for (const std::string field : {"documentation", "examples"})
    if (source[field + "_sha256"].isString())
      material[field] = put_material(stage, pinned_member(source, field), source[field + "_sha256"].asString());
  return material;
}

J git_material(const J &binding, const Strings &lead, const auto &retain) {
  const auto &repository = lead[1], &revision = lead[2], &file = lead[3], &pin = lead[4];
  const Path member(file);
  check(repository == "." || repository == "../unllm-upgrade", "Git lead repository is outside the reviewed workspaces");
  check(revision.size() == 40 && revision.find_first_not_of("0123456789abcdef") == revision.npos,
        "Git lead requires an immutable commit");
  check(member.is_relative() && member.lexically_normal() == member &&
            std::find(member.begin(), member.end(), Path("..")) == member.end() &&
            member.filename() == binding["header"].asString() && pin == binding["header_sha256"].asString(),
        "Git lead differs from the pending binding identity: " + lead[0]);
  const auto repo = repository == "." ? root : main_repo;
  const RunOptions offline{.environment = {{"GIT_TERMINAL_PROMPT", "0"}, {"GIT_NO_LAZY_FETCH", "1"}}};
  check(run({"git", "-C", repo, "cat-file", "-t", revision}, offline) == "commit\n",
        "Git lead revision must identify a commit");
  const auto file_bytes = run({"git", "-C", repo, "show", revision + ":" + file}, offline);
  auto record = object({{"kind", "git_header_lead"}, {"repository", repository}, {"revision", revision},
      {"member", file}, {"header", retain(file_bytes, pin)}, {"scope_status", "review-required"}});
  const auto license = execute({"git", "-C", repo, "show", revision + ":LICENSE"}, offline);
  if (license.status == 0)
    record["repository_root_license"] = retain(license.out, sha(license.out));
  record["license_applicability"] = "pending";
  return record;
}

J review_fixture(const Path &stage, const J &source_material, const J &example, const J &binding) {
  const auto gallery = load(project_file(stage, source_material["examples"]["path"].asString()));
  const auto &assertion = example["assertion"];
  check(gallery["cases"][binding["key"]["binding_id"].asString()] == assertion,
        "Materialized gallery case differs from its verified assertion");
  const auto input = gallery_input(gallery, assertion);
  check(input.size() == example["input_bytes"].asUInt64(), "Materialized gallery input has the wrong size");
  auto fixture = example;
  fixture["bytes"] = put_material(stage, input, example["input_sha256"].asString());
  fixture["origin"] = "archived-upstream-example";
  return fixture;
}
} // namespace

Path prepare_pending_source_review(const Path &package, const std::string &pin, const Path &regular,
                                   const Path &inventory, const std::string &inventory_pin,
                                   const Path &registry, const std::string &registry_pin,
                                   const Path &git_leads, const std::string &git_leads_pin) {
  const auto lead_bytes = bytes(git_leads);
  check(sha(lead_bytes) == git_leads_pin, "Git lead inventory pin mismatch");
  auto leads = read_git_leads(lead_bytes);
  const auto discovery = pending_source_report(package, pin, regular, inventory, inventory_pin, registry, registry_pin);
  const auto registry_bytes = bytes(registry);
  check(sha(registry_bytes) == registry_pin, "Pending source registry changed before review packaging");
  const auto registrations = parse(registry_bytes);
  const auto definitions = load(package / "bundle/providers/contracts.json");
  std::map<std::string, J> raw_rows;
  for (const auto &row : definitions["providers"])
    check(raw_rows.emplace(compact_hash(row), row).second, "Duplicate raw binding digest");

  const auto work = fresh_run("v5-h1b-pending-review"), stage = work / ".review";
  write(stage / "discovery.json", discovery);
  save(stage / "git-leads.tsv", lead_bytes);
  auto sources = object(), rows = array();
  unsigned archived = 0, git = 0, missing = 0, fixtures = 0;
  for (const auto &row : discovery["results"]) {
    const auto &binding = row["binding"];
    const auto id = binding["key"]["binding_id"].asString(), logical = binding["logical_id"].asString();
    auto archive_options = array();
    bool has_fixture = false;
    for (const auto &match : row["local_sources"]) {
      const auto source_id = match["source"].asString(), member = match["member"].asString();
      if (!sources.isMember(source_id))
        sources[source_id] = archive_material(stage, approved_source_entry(registrations, match["source"]));
      const auto &material = sources[source_id];
      const auto &header = material["members"][member];
      check(header["sha256"] == binding["header_sha256"], "Review header differs from its pending binding");
      auto option = object({{"source", source_id}, {"member", member}, {"header", header},
          {"exact_declaration", match["exact_declaration"]}, {"related_declarations", match["related_declarations"]},
          {"related_profiles", match["related_profiles"]}, {"callable_listed", match["callable_listed"]},
          {"exact_direct_job_fixtures", match["exact_direct_job_fixtures"]}});
      if (match["archive_example"].isObject()) {
        option["fixture"] = review_fixture(stage, material, match["archive_example"], binding);
        has_fixture = true;
      }
      archive_options.append(option);
    }
    auto review = object({{"schema", "unllm.h1b-pending-binding-review/1"}, {"binding", binding},
        {"raw_binding", raw_rows.at(binding["binding_sha256"].asString())}, {"ledger_revision", row["ledger_revision"]},
        {"archive_sources", archive_options}, {"outstanding_requirements", row["outstanding_requirements"]},
        {"admission", "review-only"}, {"independent_qualification", "pending"}, {"execution_performed", false}});
    if (!archive_options.empty()) {
      review["source_status"] = "archived-source";
      ++archived;
    } else if (const auto found = leads.find(id); found != leads.end()) {
      review["source_status"] = "git-header-lead";
      review["git_source"] = git_material(binding, found->second, [&](const auto &contents, const auto &hash) {
        return put_material(stage, contents, hash);
      });
      review["outstanding_requirements"] = array({"reviewed_source_closure", "exact_callable_approval",
              "approved_qualification_route", "independent_qualification_evidence"});
      leads.erase(found);
      ++git;
    } else {
      review["source_status"] = "source-material-missing";
      ++missing;
    }
    fixtures += has_fixture;
    const auto relative = "bindings/" + logical + ".json";
    write(stage / relative, review);
    rows.append(object({{"binding_id", id}, {"logical_id", logical}, {"review", relative},
        {"review_sha256", digest(stage / relative)}, {"source_status", review["source_status"]},
        {"has_archived_fixture", has_fixture}}));
  }
  check(leads.empty(), "Git lead does not identify a pending binding with missing archived source");
  const auto sources_file = "archive-sources.json";
  write(stage / sources_file, sources);
  const auto files = tree_hashes(stage);
  const auto manifest = object({{"schema", "unllm.h1b-pending-source-review/1"}, {"admission", "review-only"},
      {"catalog_sha256", pin}, {"inventory_sha256", inventory_pin}, {"registry_sha256", registry_pin},
      {"discovery_sha256", files["discovery.json"]}, {"git_leads_sha256", git_leads_pin},
      {"archive_sources", sources_file}, {"bindings", rows}, {"files", files},
      {"counts", object({{"bindings", rows.size()}, {"archived_sources", archived}, {"git_header_leads", git},
                         {"missing_source_material", missing}, {"bindings_with_archived_fixtures", fixtures}})},
      {"independent_qualifications", 0}, {"execution_performed", false}, {"catalog_stage_performed", false}});
  write(stage / "manifest.json", manifest);
  run({"sync", "-f", stage});
  fs::rename(stage, work / "review");
  return work / "review/manifest.json";
}

J pending_file_value_admission(const Path &package, const std::string &pin,
    const Path &regular, const Path &inventory, const std::string &inventory_pin,
    const Path &registry, const std::string &registry_pin, const Path &review, const J &manifest,
    const std::string &git_leads_pin) {
  check(manifest["admission"] == "review-only" && manifest["catalog_sha256"] == pin &&
            manifest["registry_sha256"] == registry_pin && manifest["inventory_sha256"] == inventory_pin &&
            manifest["execution_performed"] == false && manifest["catalog_stage_performed"] == false &&
            manifest["independent_qualifications"] == 0,
        "Pending review is outside its pinned review-only scope");
  const auto &files = manifest["files"];
  auto actual = tree_hashes(review);
  actual.removeMember("manifest.json");
  const auto git_bytes = bytes(project_file(review, "git-leads.tsv"));
  check(sha(git_bytes) == git_leads_pin, "Pending review Git leads differ from the external pin");
  auto git_leads = read_git_leads(git_bytes);
  check(files == actual && manifest["discovery_sha256"] == files["discovery.json"] &&
            manifest["git_leads_sha256"] == git_leads_pin,
        "Pending review file inventory or discovery pin differs");
  verify(package, pin);
  const auto regular_pin = load(package / retained_import_record)["parent_sha256"].asString();
  verify(regular, regular_pin);
  const auto cohort_bytes = bytes(inventory);
  check(sha(cohort_bytes) == inventory_pin, "Frozen active cohort pin differs");
  const auto cohort = parse(cohort_bytes);
  check(cohort["schema"] == "unllm.h1b-active-cohort/1" && cohort["catalog_sha256"] == pin &&
            cohort["registry_sha256"] == registry_pin,
        "Frozen active cohort differs from the catalog or review registry");
  const auto discovery = source_discovery(package, pin, cohort, inventory_pin, registry, registry_pin);
  auto sealed_discovery = load(review / "discovery.json");
  // Preserve the earlier full-projection preflight as lineage. Recheck its
  // source evidence here without building live-query helpers or candidates.
  sealed_discovery.removeMember("review_sha256");
  check(dump(sealed_discovery) == dump(discovery), "Pending review discovery differs from the pinned active cohort");
  const auto registrations = load(registry);
  const auto archives = load(project_file(review, manifest["archive_sources"].asString()));
  const auto &index = manifest["bindings"], &rows = discovery["results"];
  check(index.isArray() && index.size() == rows.size() && index.size() == manifest["counts"]["bindings"].asUInt(),
        "Pending review does not cover the entire discovered cohort");

  const auto material = [&](const J &ref, const J &pin) {
    const auto relative = "material/" + pin.asString();
    check(pin.isString() && ref["sha256"] == pin && ref["path"] == relative && files[relative] == pin &&
              ref["bytes"].asUInt64() == fs::file_size(project_file(review, relative)),
          "Review material differs from pinned source or fixture bytes");
  };
  auto results = array();
  for (Json::ArrayIndex i = 0; i < rows.size(); ++i) {
    const auto &summary = index[i], &audited = rows[i], &binding = audited["binding"];
    const auto &id = binding["key"]["binding_id"], &logical = binding["logical_id"];
    const auto relative = "bindings/" + logical.asString() + ".json";
    check(summary["binding_id"] == id && summary["logical_id"] == logical &&
              summary["review"] == relative && summary["review_sha256"] == files[relative],
          "Pending review index differs from the discovered binding");
    const auto entry = load(project_file(review, relative));
    const auto &raw = entry["raw_binding"], &options = entry["archive_sources"];
    check(entry["schema"] == "unllm.h1b-pending-binding-review/1" && entry["admission"] == "review-only" &&
              entry["execution_performed"] == false && entry["independent_qualification"] == "pending" &&
              entry["binding"] == binding && binding["binding_sha256"] == compact_hash(raw) &&
              entry["ledger_revision"] == audited["ledger_revision"] && options.isArray() &&
              options.size() == audited["local_sources"].size() && entry["source_status"] == summary["source_status"],
          "Pending review record differs from its exact binding or scope");
    auto fixtures = array();
    bool has_direct_values = false;
    for (Json::ArrayIndex j = 0; j < options.size(); ++j) {
      const auto &option = options[j], &match = audited["local_sources"][j];
      for (const auto *field : {"source", "member", "exact_declaration", "related_declarations", "related_profiles",
                               "callable_listed", "exact_direct_job_fixtures"})
        check(option[field] == match[field], "Archive scope differs from discovery: " + std::string(field));
      const auto &archive = archives[match["source"].asString()];
      const auto source = approved_source_entry(registrations, match["source"]);
      check(archive["source_record"] == source &&
                option["header"] == archive["members"][match["member"].asString()],
            "Archive material is outside the frozen source registry");
      material(option["header"], binding["header_sha256"]);
      material(archive["project_license"], source["rights"]["notice_sha256"]);
      const auto &fixture = option["fixture"], &example = match["archive_example"];
      auto expected = fixture;
      expected.removeMember("origin");
      expected.removeMember("bytes");
      check(dump(expected) == dump(example), "Archived fixture differs from discovery");
      if (fixture.isObject()) {
        check(fixture["origin"] == "archived-upstream-example", "Fixture claims a different evidence origin");
        material(archive["examples"], source["examples_sha256"]);
        material(fixture["bytes"], example["input_sha256"]);
        has_direct_values |= example["kind"] == "expected_value" && example["input_companion_required"] == false;
        fixtures.append(object({{"source", match["source"]}, {"kind", example["kind"]},
            {"input_sha256", example["input_sha256"]}, {"input_companion_required", example["input_companion_required"]}}));
      }
    }
    const auto &lead = entry["git_source"];
    const auto locator = git_leads.find(id.asString());
    if (locator != git_leads.end()) {
      const auto resolved = git_material(binding, locator->second, [&](const auto &contents, const auto &hash) {
        check(sha(contents) == hash, "Git lead object differs from its pin");
        auto ref = object({{"path", "material/" + hash}, {"sha256", hash}, {"bytes", Json::UInt64(contents.size())}});
        material(ref, hash);
        return ref;
      });
      check(options.empty() && entry["source_status"] == "git-header-lead" && dump(lead) == dump(resolved),
            "Git lead metadata differs from the pinned Git object or notice");
      git_leads.erase(locator);
    } else {
      check(lead.isNull() && entry["source_status"] == (options.empty() ? "source-material-missing" : "archived-source"),
            "Pending source status differs from verified material");
    }
    check(summary["has_archived_fixture"] == !fixtures.empty(), "Review fixture index differs");
    const auto route = file_value_reader_route(binding["key"], !raw["args"].empty() || raw.isMember("when"));
    auto prerequisites = audited["outstanding_requirements"];
    if (lead.isObject())
      prerequisites[0u] = "reviewed_source_closure";
    check(prerequisites == entry["outstanding_requirements"], "Pending scope requirements differ from discovery");
    results.append(object({{"binding", binding}, {"ledger_revision", entry["ledger_revision"]},
        {"source_status", entry["source_status"]}, {"archived_fixtures", fixtures}, {"route", route},
        {"has_direct_value_fixture", has_direct_values}, {"execution_permitted", false},
        {"disposition", "deferred_pending_qualification"}, {"outstanding_requirements", prerequisites}}));
  }
  check(git_leads.empty(), "Pinned Git lead does not refer to a pending binding");
  return results;
}
} // namespace v5
