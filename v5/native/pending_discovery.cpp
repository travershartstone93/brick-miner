#include "migration_reports.hpp"
#include "pilot.hpp"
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
  const auto source = entry["source"].asString();
  const auto hex = QByteArray::fromStdString(gallery["files_hex"][source].asString());
  const auto bytes = QByteArray::fromHex(hex);
  check(gallery["files_hex"][source].isString() && bytes.toHex() == hex,
        "Gallery fixture bytes are missing or noncanonical");
  check(entry.isMember("expected") != entry.isMember("check"), "Ambiguous gallery oracle");
  if (entry.isMember("expected") && (to == "strings" || to == "integers")) {
    const auto &expected = entry["expected"];
    check(expected.isArray() && std::all_of(expected.begin(), expected.end(), [&](const auto &item) {
          return to == "strings" ? item.isString() : item.isIntegral();
        }), "Gallery values differ from the declared output type: " + name);
  }
  const auto kind = entry.isMember("expected") ? "expected_value" : "named_test";
  return object({{"kind", kind}, {"case", raw["id"]}, {"input_sha256", sha(bytes.toStdString())},
                 {"input_bytes", Json::UInt64(bytes.size())}, {"assertion", entry},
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
} // namespace

Path discover_pending_sources(const Path &package, const std::string &pin, const Path &regular,
                              const Path &inventory, const std::string &inventory_pin,
                              const Path &registry, const std::string &registry_pin) {
  const auto input = verified_active_cohort(package, pin, regular, inventory, inventory_pin, registry, registry_pin);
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
  for (const auto &pending : input["cohort"]["remaining"]) {
    if (pending["verdict"] != "pending-qualification")
      continue;
    const auto &binding = pending["binding"];
    const auto &row = raw.at(binding["binding_sha256"].asString());
    const auto name = row["header"].asString();
    check(digest(binding_header(bundle, name)) == binding["header_sha256"].asString(),
          "Pending header bytes changed after cohort verification");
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
  const auto work = fresh_run("v5-h1b-source-discovery");
  write(work / ".receipt.json", object({{"schema", "unllm.h1b-source-discovery/1"}, {"package_sha256", pin},
      {"inventory_sha256", inventory_pin}, {"registry_sha256", registry_pin}, {"review_sha256", input["review_sha256"]},
      {"local_archive_count", Json::UInt64(cache.size())}, {"counts", counts}, {"results", rows},
      {"scope", "Exact retained project source discovery. Archived gallery cases are upstream examples."},
      {"stage_performed", false}}));
  const auto out = work / "receipt.json";
  fs::rename(work / ".receipt.json", out);
  return out;
}
} // namespace v5
