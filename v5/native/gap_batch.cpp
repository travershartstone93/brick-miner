#include "gap_batch.hpp"
#include "adapter_assessment.hpp"
#include "declaration_rank.hpp"
#include "database.hpp"
#include "digest_nomination.hpp"
#include "family_batch.hpp"
#include "gap_admission.hpp"
#include "measurement_discovery.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include <algorithm>
#include <set>

namespace v5 {
namespace {
Path experiment_root() { return volume / "unllm/experiments"; }
constexpr auto batch_schema = "unllm.verified-gap-batch/1";
constexpr auto pickup_schema = "brick-miner.verified-gap-pickup/1";
constexpr auto source_selection_schema = "brick-miner.registered-gap-discovery/1";
constexpr auto links_v1 = "unllm.desktop-requirement-links/1";
constexpr auto links_v2 = "unllm.desktop-requirement-links/2";
constexpr auto verifier_v1 = "unllm.desktop-requirement-gap-verifier/1";
constexpr auto verifier_v2 = "unllm.desktop-requirement-gap-verifier/2";
constexpr unsigned max_exports = 32;
constexpr unsigned max_pickup_entries = 4096;
constexpr int max_pickup_depth = 4;

Path reference_path(const Path &base, const J &reference, std::uintmax_t limit = 1024 * 1024) {
  check(reference.isObject() && reference.size() == 2 &&
            reference["path"].isString() && reference["sha256"].isString(),
        "Invalid pinned gap-batch reference");
  const auto path = project_file(base, reference["path"].asString());
  check(fs::is_regular_file(path) && fs::file_size(path) <= limit,
        "Invalid gap-batch evidence file");
  return path;
}

J pinned_json(const Path &base, const J &reference) {
  const auto raw = bytes(reference_path(base, reference));
  check(reference["sha256"] == sha(raw),
        "Gap-batch evidence pin mismatch: " + reference["path"].asString());
  return parse(raw);
}

Path pinned_verifier_file(const J &reference) {
  const auto path = reference_path(experiment_root(), reference, 64 * 1024 * 1024);
  check(reference["sha256"] == digest(path), "Desktop verifier runtime pin mismatch: " + path.string());
  return path;
}

J verify_desktop_action(const J &registry, const J &entry, const J &gap, const J &checked,
                        const J &decision, bool recorded_v1_provenance) {
  const auto &action = checked["action"];
  const bool linked = checked.isMember("requirement_source");
  const auto &source = checked["requirement_source"];
  const bool revised = source.isMember("links_schema");
  check(!revised || source["links_schema"] == links_v2, "Unsupported desktop requirement link schema");
  const auto &obligation = linked ? source["requirement"]["id"] : action;
  check(gap["environment"] == object({{"artifact","desktop-qt"},{"language","C++20"},{"os","linux"}}) &&
            checked["environment"] == gap["environment"] && checked["catalog_sha256"] == gap["catalog_sha256"] &&
            checked["gap_sha256"] == entry["gap"]["sha256"] &&
            checked["decision_sha256"] == entry["decision"]["sha256"] &&
            checked["lookup_task_sha256"] == decision["task_sha256"] && checked["mining_authorized"] == false &&
            action.isString() && obligation.isString() && gap["obligation_ids"] == array({obligation}),
        "Crossed desktop job or action evidence");
  const auto experiments = experiment_root();
  const auto gap_path = reference_path(experiments, entry["gap"]);
  const auto action_name = action.asString();
  const auto gap_dir = gap_path.parent_path();
  const bool per_action = gap_dir.filename() == "reviewed" &&
                          gap_path.filename() == action_name + ".gap.json";
  const auto job = per_action ? gap_dir.parent_path() : gap_dir;
  const auto task_path = Path("reviewed") / (action_name + ".task.json");
  check((per_action || gap_path == job / "gap.json") && reference_path(experiments, entry["decision"]) ==
            job / "reviewed" / (action_name + ".decision.json"),
        "Crossed desktop job or action evidence");

  const auto &verifiers = registry["gap_verifiers"];
  const auto &singleton = verifiers["desktop-qt"];
  check(singleton["schema"] == "unllm.desktop-gap-verifier/1" && singleton["runtime"].isArray() &&
            !singleton["runtime"].empty(), "Missing registered desktop gap verifier runtime");
  auto policy = singleton;
  J active_checker;
  if (linked) {
    policy = verifiers["desktop-qt-requirements-v2"];
    check(policy.isObject() && policy.size() == 2 && policy["schema"] == verifier_v2,
          "Missing registered desktop requirement gap verifier");
    active_checker = policy["checker"];
    // Recorded provenance for readback never chooses the checker used for admission.
    if (!revised && recorded_v1_provenance) {
      policy = verifiers["desktop-qt-requirements"];
      check(policy.isObject() && policy.size() == 2 && policy["schema"] == verifier_v1,
            "Missing recorded v1 desktop verifier provenance");
    } else if (!revised)
      policy["schema"] = verifier_v1;
    policy["runtime"] = singleton["runtime"];
  } else if (per_action) {
    policy = verifiers["desktop-qt-actions"];
    check(policy.isObject() && policy.size() == 2 && policy["schema"] == "unllm.desktop-action-gap-verifier/1",
          "Missing registered multi-action desktop gap verifier");
    policy["runtime"] = singleton["runtime"];
  }
  auto command = sandbox(pinned_verifier_file(linked ? active_checker : policy["checker"]));
  command.pop_back(); // Add the read-only proof mounts before launching the pinned checker.
  append(command, {"--ro-bind", job, "/job", "--setenv", "LD_LIBRARY_PATH", "/proof-lib"});
  for (const auto &library : policy["runtime"]) {
    const auto path = pinned_verifier_file(library);
    append(command, {"--ro-bind", path, Path("/proof-lib") / path.filename()});
  }
  append(command, {"/probe", "/job/specification.json", action_name, gap["catalog_sha256"].asString(), "/job"});
  const auto result = execute(command, {.probe_limits=true, .wall_ms=5000,
      .max_output_bytes=1024 * 1024, .own_process_group=true});
  check(result.status == 0 && !result.timed_out && !result.output_exhausted,
        "Desktop gap verifier refused: " + result.err);
  check(entry["checked"]["sha256"] == sha(result.out), "Desktop verifier output differs from the checked export");
  auto proof = object({{"schema",policy["schema"]}, {"policy_sha256",compact_hash(policy)},
                       {"checker_sha256",policy["checker"]["sha256"]}, {"action",action},
                       {"raw_decision_status",decision["status"]}, {"lookup_task_sha256",checked["lookup_task_sha256"]},
                       {"specification_file_sha256",digest(job / "specification.json")},
                       {"lookup_task_file_sha256",digest(job / task_path)}, {"job_report_sha256",digest(job / "report.json")}});
  if (linked) {
    const Path member = "reviewed/requirement-links.json";
    const auto path = job / member;
    check(fs::canonical(path) == path && fs::is_regular_file(path) && fs::file_size(path) <= 65536,
          "Invalid original desktop requirement link");
    const auto raw = bytes(path);
    const auto links = parse(raw);
    check(links["schema"] == (revised ? links_v2 : links_v1) &&
              compact_hash(links) == source["links_sha256"].asString(),
          "Desktop requirement link differs from the checked source");
    proof["obligation_ids"] = gap["obligation_ids"];
    proof["requirement_source"] = source;
    proof["requirement_link"] = object({{"member",member.generic_string()},{"sha256",sha(raw)}});
  }
  return proof;
}

struct Export {
  J entry, gap, checked, verification, producer_proofs, vocabulary;
  std::string evidence_key;
  J relational_receipt;
};

J file_reference(const Path &file, const J &pin) {
  return object({{"path",file.lexically_relative(experiment_root()).generic_string()},{"sha256",pin}});
}

J local_json(const Path &path, std::size_t limit = 1024 * 1024) {
  check(fs::is_regular_file(path) && fs::canonical(path) == path && fs::file_size(path) <= limit,
        "Missing or redirected relational producer proof: " + path.filename().string());
  return load(path);
}

Path catalog_member(const Path &package, const J &manifest, const std::string &name) {
  const auto path = project_file(package,name);
  check(manifest["files"][name].isString() && digest(path) == manifest["files"][name].asString(),
        "Relational evidence differs from its catalog: " + name);
  return path;
}

void check_task_admission(J original, const J &task) {
  check(original["admission"].isObject(),"Relational task lacks confirmed field obligations");
  auto &admission = original["admission"];
  for (const auto &field : admission.getMemberNames()) {
    if (!field.ends_with("obligation_ids") && !field.ends_with("_obligations"))
      continue;
    auto &ids = admission[field];
    check(ids.isArray() && ids.size() <= 64,"Invalid relational task obligation list");
    Strings order;
    for (const auto &id : ids) {
      check(id.isString(),"Invalid relational task obligation identity");
      order.push_back(id.asString());
    }
    std::sort(order.begin(),order.end());
    ids = string_array(order);
  }
  check(original == task,"Relational field obligations or task differ from the producer task");
}

J exact_edge(Database &database, const std::string &from, const std::string &to) {
  auto hits = array();
  for (const auto &row : database.query(
           "SELECT logical_id,component_id,binding_id FROM binding "
           "WHERE qualification='ordinary-emission-tested' AND inport=? AND outport=? ORDER BY logical_id LIMIT 65",
           {from,to}))
    hits.append(object({{"logical_id",row[0]},{"component_id",row[1]},{"binding_id",row[2]}}));
  check(hits.size() <= 64,"Relational exact lookup exceeds checked candidate scope");
  return hits;
}

void check_update_scope(const J &operation) {
  // This intake records the existing checked prefix and transaction demand.
  // Only the observed protocol is supported by this review path.
  const auto &source = operation["source"], &target = operation["destination"];
  const auto &columns = source["columns"], &stages = operation["stages"];
  check(operation.size() == 4 && source.size() == 5 && source["separator"] == "tab" &&
            source["header"] == "absent" && source["record_termination"] == "lf_each_row" &&
            source["empty"] == "zero_rows" && columns.isArray() && columns.size() == 2 &&
            columns[0u]["type"] == "ascii_identifier" && columns[0u]["name"].isString() &&
            columns[0u]["extra_ascii_bytes"].isString() && columns[0u].size() == 3 &&
            columns[1u]["type"] == "signed_decimal_int32" && columns[1u]["name"].isString() && columns[1u].size() == 2 &&
            target.size() == 7 && target["resource"] == "existing_database" && target["table"].isString() &&
            target["key"]["column"].isString() && target["key"].size() == 4 &&
            target["key"]["type"] == "text" && target["key"]["primary_key"] == true &&
            target["key"]["matching"] == "case_sensitive_exact" &&
            target["quantity"]["column"].isString() && target["quantity"]["column"] != target["key"]["column"] &&
            target["quantity"]["type"] == "signed_int32" && target["quantity"]["nullable"] == false &&
            target["quantity"]["domain"] == "nonnegative" && target["quantity"].size() == 4 &&
            target["change"] == parse(R"({"kind":"add_net_once","arithmetic":"signed_int32","unknown_key":"reject_batch","minimum_final":0,"empty_batch":"accept"})") &&
            target["transaction"] == parse(R"({"scope":"batch","on_accept":"commit","on_reject":"rollback","preserve":["row_keys","schema","untouched_rows","unrelated_contents"],"invocation":"input_output_paths","accepted_exit":0,"rejected_exit":2})") &&
            target["using"].size() == 2 && target["using"]["key"] == columns[0u]["name"] &&
            target["using"]["delta"].isString() && stages == array({object({{"op","group_reduce"},
                {"key",columns[0u]["name"]},{"value",columns[1u]["name"]},{"reduce","sum"},{"as",target["using"]["delta"]}})}),
        "Relational update lacks the checked net-row or whole-batch transaction conditions");
}

void check_projection_scope(const J &source) {
  const auto &columns = source["columns"];
  check(source.size() == 4 && source["table"].isString() && source["association"] == "preserve" &&
            source["duplicates"] == "preserve" && columns.isArray() && columns.size() == 2 &&
            columns[0u].size() == 4 && columns[0u]["name"].isString() && columns[0u]["type"] == "integer" &&
            columns[0u]["domain"] == "positive" && columns[0u]["nullable"] == false &&
            columns[1u].size() == 5 && columns[1u]["name"].isString() && columns[1u]["name"] != columns[0u]["name"] &&
            columns[1u]["type"] == "text" && columns[1u]["domain"] == "ascii_alphanumeric_plus" &&
            columns[1u]["extra_ascii_bytes"].isString() && columns[1u]["nullable"] == true,
        "Relational projection lacks the checked association, duplicate or nullable column conditions");
}

void check_lf_evidence(const Path &profile_file, const Path &package, const J &manifest,
                       const J &rows, const J &decision) {
  const auto profile = local_json(profile_file), &proof = decision["input_record_claim_evidence"];
  check(profile["schema"] == "unllm.reviewed-file-endpoints/1" && proof["status"] == "fixture_verified",
        "Relational update requires reviewed LF input evidence");
  const auto &reader = profile["reader_package"], &approval = profile["reader_authority"];
  check(reader.isObject() && reader.size() == 2 && approval.isObject() && approval.size() == 2 &&
            proof["origin_catalog_sha256"] == reader["sha256"],"Relational reader evidence crossed its endpoint profile");
  const auto evidence_path = [](const J &ref, const char *member) -> Path {
    const Path path = ref["path"].asString();
    check(path.is_absolute() && path.lexically_normal() == path &&
              path.string().starts_with(experiment_root().string() + "/"),"Endpoint proof is outside the experiments root");
    return member ? path / member : path;
  };
  const auto settings = pinned_json(experiment_root(),
      file_reference(evidence_path(approval,nullptr),approval["sha256"]));
  const auto registry = pinned_json(experiment_root(),file_reference(
      evidence_path(object({{"path",settings["registry"]}}),nullptr),settings["registry_sha256"]));
  const auto archived = evidence_path(reader,"manifest.json");
  const auto archive = pinned_json(experiment_root(),file_reference(archived,reader["sha256"]));
  const auto &view = archive["interfaces"]["input_record_claims"];
  check(registry["schema"] == "unllm.reviewed-local-batches/1" &&
            view["version"] == "unllm.input-record-claims/1" && view["records"] == "input-record-claims.json" &&
            view["review"] == "evidence/input-record-claims-review.json" &&
            settings["build_catalog_sha256"] == reader["sha256"] &&
            settings["parent_sha256"] == view["parent_sha256"] &&
            settings["review_sha256"] == proof["review_sha256"],
        "Relational reader attachment differs from its reviewed origin");
  const auto archived_pack = archived.parent_path();
  verify_intake_inventory(archived_pack,reader["sha256"].asString());
  const auto claims_file = catalog_member(archived_pack,archive,"input-record-claims.json");
  const auto claims = load(claims_file);
  const auto &entry = claims["records"][0u];
  const auto &connector = decision["reviewed_input_connector"];
  const auto original_rows = load(catalog_member(archived_pack,archive,"bundle/providers/contracts.json"))["providers"];
  check(claims["schema"] == view["version"] && claims["records"].size() == 1 &&
            proof["attachment_sha256"] == digest(claims_file) && entry["binding"] == proof["binding"] &&
            entry["evidence"] == proof["evidence"] && entry["qualification_manifest_sha256"] == proof["qualification_manifest_sha256"] &&
            proof["record_framing"] == entry["claims"]["record_framing"] &&
            proof["separator_policy"] == entry["claims"]["separator_policy"] &&
            proof["record_framing"]["value"] == "lf_delimited_bytes" &&
            proof["separator_policy"]["value"] == "exclude_from_record" &&
            connector["id"] == proof["connector"] && connector["from"] == "in:text/plain" &&
            connector["to"] == "strings" && connector["args"].empty() && connector["effect"].isNull() &&
            std::count(rows.begin(),rows.end(),connector) == 1 &&
            std::count(original_rows.begin(),original_rows.end(),connector) == 1 &&
            compact_hash(connector) == proof["binding"]["binding_sha256"].asString(),
        "Relational reader claim does not join to the exact LF input binding");
  const auto evidence = load(catalog_member(archived_pack,archive,"evidence/input-record-claims-review.json"));
  auto named = file_binding_identity(connector,package / "bundle");
  const auto logical = named["logical_id"].asString();
  const auto prefix = "evidence/retained-bindings/" + logical + "/";
  const auto detached = catalog_member(archived_pack,archive,prefix + "manifest.json");
  const auto detached_contract = catalog_member(archived_pack,archive,prefix + "contract.json");
  const auto stage = load(detached);
  check(named["logical_id"] == proof["binding"]["logical_id"] &&
            proof["binding"]["contract_sha256"] == digest(detached_contract) &&
            proof["qualification_manifest_sha256"] == digest(detached) &&
            proof["review_sha256"] == archive["files"]["evidence/input-record-claims-review.json"] &&
            stage["catalog_sha256"] == settings["qualification_parent_sha256"] &&
            evidence["binding"] == proof["binding"] && evidence["claims"] == entry["claims"],
        "Relational reader contract or claim witness differs");
  auto implementations = object();
  for (const auto &name : stage["files"].getMemberNames()) {
    if (!name.starts_with("original/"))
      continue;
    const auto current = "bundle/" + name.substr(std::string_view("original/").size());
    const auto pin = digest(catalog_member(package,manifest,current));
    check(pin == stage["files"][name].asString() &&
              pin == digest(catalog_member(archived_pack,archive,prefix + name)) &&
              (!current.starts_with("bundle/headers/") ||
               !fs::exists(package / "bundle/providers" / Path(current).filename())),
          "Relational reader implementation closure differs");
    implementations[current] = pin;
  }
  check(implementations == proof["implementation_members"] && !implementations.empty(),
        "Relational reader implementation evidence is incomplete");
  for (const auto *member : {"spec.json","standalone.json","integration.json"}) {
    const auto name = prefix + member;
    const auto witness = catalog_member(archived_pack,archive,name);
    check(proof["evidence"][name] == digest(witness) && evidence["evidence"][member] == proof["evidence"][name] &&
              stage["files"][member] == proof["evidence"][name],"Relational LF evidence witness differs");
  }
}

J recheck_relational_lookup(const Path &package, const J &manifest, const J &gap, const J &task,
                           const J &decision, const Path &profile) {
  constexpr auto raw_member = "bundle/providers/contracts.json";
  constexpr auto index_member = "contracts.sqlite";
  const auto &files = manifest["files"];
  const auto &diagnosis = gap["diagnosis"];
  const auto &operation = task["operation"];
  const bool update = operation["kind"] == "relational_update";
  check(manifest["interfaces"]["qualified_bindings"] == qualified_binding_interface(),
        "Relational origin lacks the exact qualified binding view");
  const auto definitions = load(catalog_member(package,manifest,raw_member))["providers"];
  const auto records = load(catalog_member(package,manifest,qualified_records));
  const auto database = catalog_member(package,manifest,index_member);
  check(definitions.isArray() && records["schema"] == manifest["interfaces"]["qualified_bindings"]["version"] &&
            records["records"].isArray(),"Invalid relational lookup catalog rows");
  auto bindings = array();
  for (const auto &entry : records["records"])
    bindings.append(entry["binding"]);
  verify_exact_binding_table(database,bindings);
  Database db(database,true);
  auto lookup = object({{"catalog_projection_sha256",files[index_member]},
      {"qualification_records_sha256",files[qualified_records]},{"compatibility_view_sha256",files[raw_member]}});
  const auto state = "in:application/vnd.sqlite3";
  const auto output = "out:application/vnd.sqlite3";
  auto raw = array();
  auto expected = object({{"package",gap["catalog_sha256"]},{"considered",array()},{"eligible",array()},
      {"search_complete",true},{"unrecognized",array()},{"status","no_qualified_provider"},
      {"task_sha256",compact_hash(task)},{"required_operation",diagnosis["required_operation"]}});
  if (update) {
    check_update_scope(operation);
    check(!profile.empty(),"Relational update lacks the endpoint profile from its original job");
    check_lf_evidence(profile,package,manifest,definitions,decision);
    auto searches = array();
    for (const auto &[from,to] : {std::pair{"in:text/plain","strings"},std::pair{"strings","rows"},
            std::pair{"rows","rows"},std::pair{"rows",output},std::pair{state,"rows"},
            std::pair{state,output},std::pair{"strings",output}}) {
      const auto hits = exact_edge(db,from,to);
      check(std::string_view(to) != output || hits.empty(),"Existing-database lookup has qualified destination hits");
      searches.append(object({{"from",from},{"to",to},{"qualified_matches",hits}}));
    }
    for (const auto &row : definitions)
      if (row["from"] == state || row["to"] == output)
        raw.append(object({{"binding",row},{"binding_sha256",compact_hash(row)}}));
    lookup["from"] = "rows";
    lookup["state_input"] = state;
    lookup["to"] = output;
    lookup["contract"] = operation["destination"];
    lookup["native_update_available"] = false;
    lookup["compatibility_inventory"] = raw;
    lookup["qualified_port_searches"] = searches;
    expected["catalog_projection_sha256"] = files[index_member];
    expected["qualified_port_searches"] = searches;
    expected["input_record_claim_evidence"] = decision["input_record_claim_evidence"];
    expected["reviewed_input_connector"] = decision["reviewed_input_connector"];
    expected["native_row_prefix"] = object({{"source",operation["source"]},{"stages",operation["stages"]}});
    check(diagnosis["input_record_claim_evidence"] == expected["input_record_claim_evidence"] &&
              diagnosis["native_row_prefix"] == expected["native_row_prefix"] &&
              diagnosis["destination_update_lookup"] == lookup,
          "Relational update edge or prefix differs from the admitted operation and pinned inventory");
    expected["destination_update_lookup"] = lookup;
  } else {
    check_projection_scope(operation["source"]);
    check(profile.empty() && exact_edge(db,state,"rows").empty(),"Relational projection is not a complete exact miss");
    for (const auto &row : definitions)
      if (row["from"] == state && row["to"] == "rows")
        raw.append(object({{"binding",row},{"binding_sha256",compact_hash(row)},{"qualified",false}}));
    lookup["from"] = state;
    lookup["to"] = "rows";
    lookup["access"] = task["input"]["access"];
    lookup["source"] = operation["source"];
    lookup["downstream_status"] = "not_reached";
    lookup["compatibility_matches"] = raw;
    lookup["qualified_matches"] = array();
    expected["relation_reader_lookup"] = lookup;
    check(diagnosis["relation_reader_lookup"] == lookup,
          "Relational reader edge differs from the admitted projection and pinned inventory");
  }
  check(decision == expected,"Relational decision differs from the independent exact lookup");
  return lookup;
}

J checked_relational_review(const Path &file, const J &gap, const J &task, const J &entry) {
  const auto root = experiment_root();
  const auto job = file.parent_path();
  const auto directory = job / "verified-gap-batch";
  check(file == job / "gap.json" && fs::canonical(file) == file &&
            file.string().starts_with(root.string() + "/"),"Expected the original relational file job");
  const auto referral_file = directory / "referral.json";
  const auto referral = local_json(referral_file);
  const auto original_batch = local_json(directory / "batch.json");
  const auto &origin = entry["origin"], &proof = entry["checked"];
  const auto &pin = gap["catalog_sha256"];
  const auto catalog_file = reference_path(root,origin["manifest"]);
  const auto package = catalog_file.parent_path();
  const auto manifest = pinned_json(root,origin["manifest"]);
  const auto vocabulary = pinned_json(root,origin["vocabulary"]);
  const auto &typed = referral["task"], &endpoint = referral["endpoint_profile"];
  check(referral["schema"] == "unllm.file-gap-referral/1" && referral.size() == 10 &&
            referral["status"] == "pending_consumer_review" && referral["route"] == "catalog_review" &&
            referral["mining_authorized"] == false && referral["gap_id"] == gap["gap_id"] &&
            original_batch["schema"] == batch_schema && original_batch.size() == 3 &&
            original_batch["module"].isString() && original_batch["exports"] == array({entry}) &&
            referral["batch"] == file_reference(directory / "batch.json",digest(directory / "batch.json")) &&
            referral["origin"] == origin && origin.size() == 2 &&
            entry.size() == 4 && entry["gap"] == file_reference(file,digest(file)),
        "Crossed relational producer job or catalog evidence");
  check(catalog_file.filename() == "manifest.json" && origin["manifest"]["sha256"] == pin &&
            manifest["schema"] == "unllm.staged-acquisition/1" &&
            origin["vocabulary"] == file_reference(package / "semantic-vocabulary.json",manifest["files"]["semantic-vocabulary.json"]) &&
            vocabulary["id"] == manifest["interfaces"]["semantic_ports"]["version"] && vocabulary["roles"].isObject() &&
            entry["decision"] == file_reference(job / "decision.json",digest(job / "decision.json")) &&
            proof == file_reference(directory / "checked.json",digest(directory / "checked.json")) &&
            typed == file_reference(directory / "task.json",digest(directory / "task.json")) &&
            (endpoint.isNull() ? !fs::exists(directory / "endpoint-profile.json") :
              endpoint == file_reference(directory / "endpoint-profile.json",digest(directory / "endpoint-profile.json"))) &&
            referral["evidence_sha256"] == compact_hash(array({entry["gap"]["sha256"],entry["decision"]["sha256"],
                proof["sha256"],pin,origin["vocabulary"]["sha256"],typed["sha256"],endpoint["sha256"]})),
        "Relational referral pins differ from the original job");
  check_task_admission(pinned_json(root,typed),task);
  const auto decision = pinned_json(root,entry["decision"]);
  const auto checked = pinned_json(root,proof);
  const bool update = task["operation"]["kind"] == "relational_update";
  check(checked == object({{"application_delivered",false},{"gap_id",gap["gap_id"]},{"goal_id",gap["goal_id"]},
            {"obligation_ids",gap["obligation_ids"]},{"diagnosis",gap["diagnosis"]},{"observed_status","construction_failure"},
            {"first_failed_stage",update ? "qualified_destination_lookup" : "qualified_provider_lookup"},
            {"artifacts",object({{"decision.json",entry["decision"]["sha256"]},{"gap.json",entry["gap"]["sha256"]}})}}),
        "Relational checked refusal differs from the original gap, decision or obligations");
  const auto edge = recheck_relational_lookup(package,manifest,gap,task,decision,
                    endpoint.isNull() ? Path() : reference_path(root,endpoint));
  auto receipt = acquisition_receipt(gap);
  receipt["disposition"] = "pending_catalog_review";
  receipt["review_scope"] = update ? "existing_database_transaction" : "read_only_relation_projection";
  receipt["reviewed_edge"] = edge;
  receipt["lookup_task_sha256"] = decision["task_sha256"];
  receipt["confirmed_admission"] = task["admission"];
  receipt["gap_sha256"] = entry["gap"]["sha256"];
  receipt["reviewed_catalog_sha256"] = pin;
  receipt["producer_evidence"] = object({{"referral_sha256",digest(referral_file)},
      {"decision_sha256",entry["decision"]["sha256"]},{"checked_sha256",proof["sha256"]},
      {"origin",origin},{"task",typed},{"endpoint_profile",endpoint}});
  return receipt;
}

J projection_predecessor(const J &registry, const J &edge, const J &origins) {
  check(edge["qualified_matches"].empty() && edge["compatibility_matches"].size() == 1 &&
            edge["compatibility_matches"][0u]["qualified"] == false,
        "Relational projection preflight needs one checked compatibility lead");
  const auto &lead = edge["compatibility_matches"][0u];
  const auto &row = lead["binding"];
  J job, source;
  for (const auto &item : registry["jobs"])
    if (item["target"] == row["id"] && item["callable"] == row["call"] && item["parameter"].isObject()) {
      check(job.isNull(),"Ambiguous registered projection profile");
      job = item;
    }
  check(!job.isNull(),"No registered projection qualification profile");
  for (const auto &item : registry["sources"])
    if (item["id"] == job["source"]) {
      check(source.isNull(),"Ambiguous registered projection source");
      source = item;
    }
  check(!source.isNull() && source["method"] == "signed-local-package" &&
            source["approval"] == "local-pilot","No registered local projection archive and profile");
  J stage_ref;
  // Ranked jobs already cite their predecessors. Reuse that sealed scope
  // instead of looking for newly discovered callables in the package.
  for (const auto &item : registry["jobs"])
    for (const auto &ref : item["previous_scopes"])
      if (ref["schema"] == "unllm.scoped-file-evidence/1" && ref["selector"]["parameters"] == job["parameter"]) {
        check(stage_ref.isNull() || stage_ref == ref,"Conflicting registered projection predecessor");
        stage_ref = ref;
      }
  check(!stage_ref.isNull(),"Missing sealed exact-selector projection evidence");
  const auto stage_manifest = project_file(runs,stage_ref["manifest"].asString());
  const auto stage = stage_manifest.parent_path();
  const auto manifest = local_json(stage_manifest);
  auto actual = tree_hashes(stage);
  actual.removeMember("manifest.json");
  const auto &files = manifest["files"];
  check(manifest["schema"] == stage_ref["schema"] &&
            stage_ref["sha256"] == digest(stage_manifest) && files == actual,
        "Retained projection manifest or members differ");
  const auto domain = load(stage / "domain.json"), provenance = load(stage / "source.json"),
             contract = load(stage / "contract.json"), integration = load(stage / "integration.json"),
             standalone = load(stage / "standalone.json"), spec = load(stage / "spec.json");
  const auto &iface = contract["interface"], &record = contract["source"];
  const auto binding_key = object({{"component_id",row["brick"]},{"binding_id",row["id"]},
      {"from",edge["from"]},{"to",edge["to"]}});
  const auto logical = compact_hash(binding_key);
  check(provenance["binding"] == row && provenance["source_id"] == source["id"] &&
            record["id"] == source["id"] && record["archive_sha256"] == source["sha256"] &&
            record["implementation_sha256"] == provenance["kernel_sha256"] &&
            provenance["arch_signature_sha256"] == source["signature_sha256"] &&
            provenance["arch_signer"] == source["signer"] &&
            record["source_registry_sha256"] == files["sources.json"] &&
            iface["callable"] == row["call"] && iface["parameters"] == job["parameter"] &&
            iface["structural_input"] == edge["from"] && iface["structural_output"] == edge["to"] &&
            contract["qualification"]["level"] == "ordinary-emission-tested" &&
            manifest["binding_id"] == logical && domain["logical_id"] == logical && domain["binding_key"] == binding_key &&
            domain["raw_binding_sha256"] == lead["binding_sha256"] && domain["contract_sha256"] == files["contract.json"] &&
            domain["quantifier"] == "arguments" && domain["all_of"] == file_argument_scope(row["args"],job["parameter"]) &&
            spec["parameters"] == job["parameter"],
        "Retained projection qualification differs from the exact compatibility binding");
  const auto archive = project_file(runs,Path(source["archive"].asString()).lexically_relative(runs).generic_string());
  check(source["sha256"] == digest(archive) && source["signature_sha256"] == digest(archive.string() + ".sig"),
        "Registered projection archive or signature differs");
  const auto abi_header = "original/" + row["header"].asString();
  check(domain["header_sha256"] == files[abi_header] &&
            bytes(stage / "original/provider_types.hpp").find("using Fields = std::vector<std::string>;") != std::string::npos,
        "Retained projection no longer has the observed text-only row ABI");
  for (const auto &origin : origins) {
    const auto manifest_file = reference_path(experiment_root(),origin["producer_evidence"]["origin"]["manifest"]);
    const auto catalog = local_json(manifest_file);
    const auto package = manifest_file.parent_path();
    const auto effective_header = binding_header(package / "bundle",row["header"].asString());
    check(digest(effective_header) == domain["header_sha256"].asString() &&
              digest(catalog_member(package,catalog,"bundle/providers/provider_types.hpp")) ==
                  files["original/provider_types.hpp"].asString() &&
              origin["compatibility_matches"] == edge["compatibility_matches"],
          "Origin does not retain the exact observed projection implementation");
    for (const auto &runtime : provenance["runtime_files"]) {
      const auto member = "bundle/runtime/duckdb/lib/" + runtime["path"].asString();
      check(catalog["files"][member] == runtime["sha256"],"Origin projection runtime differs: " + member);
      catalog_member(package,catalog,member);
    }
  }
  J rejected_null, ordered;
  for (const auto &test : standalone["cases"]) {
    if (test["name"] == "late-null")
      rejected_null = test["observation"];
    if (test["name"] == "ordered")
      ordered = test["observation"];
  }
  const auto &rows = ordered["rows"];
  check(spec["inputs"]["late-null"]["sql"].asString().find("NULL") != std::string::npos &&
            rejected_null["exception"] == "invalid_argument" && rejected_null["phase"] == "visit" &&
            rejected_null["rows"].size() == 1 && rows.isArray() && !rows.empty() &&
            rows[0u]["fields"][4u].isString() && ordered["same_instance_repeat"] == true &&
            integration["staged"]["execution"].size() == 2u * standalone["cases"].size() &&
            integration["removed"]["gaps"]["r"].asString().find(row["id"].asString()) != std::string::npos,
        "Missing archived projection observations for the ABI and NULL mismatch");
  return object({{"source_id",source["id"]},{"release",source["release"]},{"source_family",source["family"]},
      {"method",source["method"]},{"archive",source["archive"]},{"archive_sha256",source["sha256"]},
      {"signature_sha256",source["signature_sha256"]},{"signer",source["signer"]},{"rights",source["rights"]},
      {"manifest",stage_ref},{"binding",lead},{"logical_id",logical},{"selector",job["parameter"]},
      {"contract_sha256",files["contract.json"]},{"domain_sha256",files["domain.json"]},
      {"adapter_sha256",files["original/adapter.cpp"]},{"provider_abi_sha256",files["original/provider_types.hpp"]},
      {"notices",object({{"sqlite",files["notices/sqlite-license.txt"]},{"abi",files["notices/provider-abi-MIT"]}})},
      {"runtime",provenance["runtime_files"]},{"scope",contract["qualification"]["scope"]},
      {"archived_evidence",object({{"standalone_sha256",files["standalone.json"]},{"ordinary_sha256",files["integration.json"]},
          {"standalone_cases",standalone["cases"].size()},{"ordinary_cases_per_arm",integration["staged"]["execution"].size()},
          {"late_selected_null",rejected_null},{"retained_numeric_representation","text"},
          {"semantic_output",iface["semantic_output"]},{"state_protocol",contract["claims"]["state_protocol"]}})}});
}

J check_prepared_projection(const J &demand, const J &registry, const Path &file,
                            const std::string &pin) {
  check_corpus(file);
  check(file.parent_path().parent_path().parent_path() == runs && file.filename() == "manifest.json",
        "Expected the isolated prepared projection packet");
  const auto manifest = pinned_json(experiment_root(),file_reference(file,pin));
  const auto package = file.parent_path();
  auto files = tree_hashes(package);
  files.removeMember("manifest.json");
  const auto &lead = demand["retained_lead"];
  check(manifest["schema"] == "brick-miner.prepared-sqlite-projection/1" && manifest.size() == 9 &&
            manifest["gap_id"] == demand["gap_id"] && manifest["source_archive_sha256"] == lead["archive_sha256"] &&
            manifest["build_scope"] == "compile-link-only" && manifest["reader_invocations"].isUInt() &&
            manifest["reader_invocations"].asUInt() == 0 && manifest["files"] == files,
        "Prepared projection crossed its demand, source or compile-only scope");
  const auto published = project_file(experiment_root(),manifest["public_trial"].asString());
  constexpr auto header = "typed_row_trial_v1.hpp";
  constexpr auto interface_pin = "8defc136920efa3d2b883ee7c498ae99dc83439fbae3a5596a9ecb9ed27fc9b5";
  constexpr auto oracle = "fd3bad30cac931d2d03ae7671cbbb54f398d92e1ebe048ce87101394028330a7";
  check(digest(published / "SHA256SUMS") == "ae1aa4d55f9cc887175c250e22f175bce8256513b980caa5498b6c56baa94a08" &&
            digest(published / header) == interface_pin && files[header] == interface_pin &&
            bytes(published / "oracle-commitment.sha256") == std::string(oracle) + "\n" &&
            manifest["oracle_commitment_sha256"] == oracle,
        "Prepared projection interface or public oracle commitment differs");
  run({"/usr/bin/sha256sum","--strict","--quiet","-c","SHA256SUMS"},{.cwd=published,.seconds=10});

  const auto old_manifest = load(project_file(runs,lead["manifest"]["manifest"].asString()));
  const auto runtime = package / "runtime/lib/libsqlite3.so.0";
  const auto compiled = package / "libsqlite_typed_projection_trial.so";
  const auto source = package / "sqlite-typed-projection.cpp";
  const auto &old_files = old_manifest["files"];
  check(files["runtime/include/sqlite3.h"] == old_files["original/sqlite3.h"] &&
            files["notices/sqlite-license.txt"] == old_files["notices/sqlite-license.txt"] &&
            files["sqlite-typed-projection.cpp"] == digest(v5_root() / "fixtures/sqlite-typed-projection.cpp") &&
            std::any_of(lead["runtime"].begin(),lead["runtime"].end(),[&](const J &row) {
              return row["path"] == runtime.filename().string() && row["sha256"] == files["runtime/lib/libsqlite3.so.0"];
            }),"Pinned adapter, header, SQLite runtime or notice differs");
  const auto build = local_json(package / "build-inputs.json");
  for (const auto *section : {"compiler_headers","link_files","tools","native_dependencies"}) {
    const auto &entries = build[section];
    check(entries.isObject() && !entries.empty(),"Missing prepared projection build inputs");
    for (const auto &name : entries.getMemberNames()) {
      check((name.starts_with("/usr/") || name.starts_with(package.string() + "/")) &&
                digest(name) == entries[name].asString(),"Prepared projection build input differs: " + name);
    }
  }
  const auto compile_argv = local_json(package / "compile-argv.json");
  const auto link_argv = local_json(package / "link-argv.json");
  check(compile_argv[0u] == "/usr/bin/g++-15" && link_argv[0u] == "/usr/bin/g++-15" &&
            std::count(compile_argv.begin(),compile_argv.end(),J("-std=c++17")) == 1 &&
            std::count(compile_argv.begin(),compile_argv.end(),J(source.string())) == 1 &&
            std::count(link_argv.begin(),link_argv.end(),J(runtime.string())) == 1 &&
            build["tools"]["/usr/bin/g++-15"].isString() && build["link_files"][runtime.string()] == digest(runtime) &&
            build["compiler_headers"][source.string()] == digest(source) &&
            build["compiler_headers"][(package / header).string()] == interface_pin &&
            build["compiler_headers"][(package / "runtime/include/sqlite3.h").string()] == files["runtime/include/sqlite3.h"],
        "Build records do not select the exact prepared interface and runtime");
  const auto dynamic = run({"/usr/bin/readelf","-dW",compiled},{.seconds=8,.max_output_bytes=65536});
  const auto exports = run({"/usr/bin/nm","-CD","--defined-only",compiled},{.seconds=8,.max_output_bytes=128*1024});
  check(dynamic == bytes(package / "elf-dynamic.txt") && exports == bytes(package / "elf-exports.txt") &&
            dynamic.find("Shared library: [libsqlite3.so.0]") != dynamic.npos &&
            dynamic.find("Library runpath: [$ORIGIN/runtime/lib]") != dynamic.npos &&
            exports.find(" T unllm_row_trial_v1::read_projection(") != exports.npos,
        "Prepared projection binary does not carry the reviewed linkage and callable");
  const auto &budget = manifest["qualification_budget"];
  const auto &caps = registry["queue_policy"]["limits"];
  check(budget.isObject() && budget.size() == 10 && budget["workers"] == 1 && budget["max_attempts"] == 1 &&
            budget["jobs"] == array({"standalone_typed_rows","ordinary_emission_and_exact_removal"}) &&
            budget["download_bytes"] == 0 && budget["wall_seconds"].isUInt() && budget["wall_seconds"].asUInt() <= 600 &&
            budget["wall_seconds"].asUInt() > 0,"Invalid proposed typed projection qualification budget");
  for (const auto *cap : {"wall_seconds_per_step","cpu_seconds_per_process","address_space_mib_per_process",
                         "disk_mib_per_run","reserve_mib"})
    check(budget[cap].isUInt() && budget[cap].asUInt() > 0 && budget[cap].asUInt() <= caps[cap].asUInt(),
          "Typed projection proposal exceeds the queue resource cap");
  check(family_profile(object({{"form","sqlite-typed-row-projection"}})).isNull(),
        "A typed row profile now exists and needs an explicit exact prepared-job readback");
  return object({{"packet",file_reference(file,pin)},{"library_sha256",files["libsqlite_typed_projection_trial.so"]},
      {"callable","unllm_row_trial_v1::read_projection"},{"abi_sha256",interface_pin},
      {"source_sha256",files["sqlite-typed-projection.cpp"]},{"runtime_sha256",files["runtime/lib/libsqlite3.so.0"]},
      {"toolchain_sha256",files["build-inputs.json"]},{"public_oracle_commitment_sha256",oracle},
      {"public_fixture_sha256",digest(published / "example.sqlite")},{"qualification_budget",budget},
      {"build","compile-link-only"},{"reader_invocations",0},{"automatic_discovery_credit",0},
      {"receipts_required",array({"independent_standalone_rows","ordinary_emitted_rows_and_report",
                                    "exact_reader_removal","read_only_input_and_runtime_readback"})}});
}

Export verified_export(const J &registry, const J &entry, bool pickup, bool recorded_v1_provenance) {
  check(entry.isObject() && entry.size() == 4 &&
            entry["origin"].isObject() && entry["origin"].size() == 2,
        "Invalid verified gap export references");
  const auto &origin = entry["origin"];
  const auto experiments = experiment_root();
  const auto manifest = pinned_json(experiments, origin["manifest"]);
  const auto vocabulary = pinned_json(experiments, origin["vocabulary"]);
  const auto gap = pinned_json(experiments, entry["gap"]);
  const auto decision = pinned_json(experiments, entry["decision"]);
  const auto checked = pinned_json(experiments, entry["checked"]);
  const auto task = admitted_gap_task(gap);
  const auto &catalog = origin["manifest"]["sha256"];
  check(manifest["schema"] == "unllm.staged-acquisition/1" &&
            gap["catalog_sha256"] == catalog && decision["package"] == catalog &&
            manifest["files"]["semantic-vocabulary.json"] == origin["vocabulary"]["sha256"] &&
            vocabulary["roles"].isObject(),
        "Crossed gap catalog evidence");
  if (relational_file_gap(gap)) {
    const auto receipt = checked_relational_review(reference_path(experiments,entry["gap"]),gap,task,entry);
    return {entry,gap,checked,J(),array(),vocabulary,compact_hash(receipt["producer_evidence"]),receipt};
  }
  const auto &diagnosis = gap["diagnosis"];
  check(decision["search_complete"] == diagnosis["complete_within_scope"] &&
            decision["considered"] == diagnosis["candidates"] &&
            decision["unrecognized"] == diagnosis["unrecognized"] && decision["eligible"].isArray() &&
            checked["gap_id"] == gap["gap_id"] && checked["goal_id"] == gap["goal_id"] &&
            checked["obligation_ids"] == gap["obligation_ids"] && checked["diagnosis"] == diagnosis &&
            checked["application_delivered"] == false && checked["first_failed_stage"].isString() &&
            checked["observed_status"].isString(),
        "Gap export differs from its checked decision");
  const bool desktop = gap["environment"]["artifact"] == "desktop-qt";
  J verification;
  if (desktop)
    verification = verify_desktop_action(registry, entry, gap, checked, decision, recorded_v1_provenance);
  else
    check(!checked.isMember("action") && decision["task_sha256"] == compact_hash(task),
          "File gap differs from its admitted lookup task");
  if (diagnosis["route"] == "catalog_review") {
    check(diagnosis["complete_within_scope"] == true && diagnosis["unrecognized"].empty() &&
              decision["eligible"].empty() && decision["status"] == diagnosis["kind"] &&
              checked["first_failed_stage"] == "qualified_provider_lookup" &&
              checked["observed_status"] == "construction_failure",
          "Catalog-review export lacks a checked complete miss");
    for (const auto *side : {"input", "output"})
      if (task[side].isMember("role"))
        check(vocabulary["roles"].isMember(task[side]["role"].asString()),
              "Catalog-review role is absent from the originating vocabulary");
  } else if (diagnosis["route"] == "intake" && !desktop)
    check(checked["first_failed_stage"] == "intake" && decision["status"] == diagnosis["kind"] &&
              decision["eligible"].empty(), "Intake export differs from its checked refusal");

  auto keys = array({entry["gap"]["sha256"], entry["checked"]["sha256"], entry["decision"]["sha256"],
                     catalog, origin["vocabulary"]["sha256"]});
  if (desktop) {
    auto equivalence = verification;
    // A repeat build has a distinct report. Preserve that pin per producer proof.
    if (pickup)
      equivalence.removeMember("job_report_sha256");
    keys.append(equivalence);
  }
  return {entry, gap, checked, verification, array(), vocabulary, compact_hash(keys), J()};
}

enum class SourceSelection { producer, registered_sources };
enum class SearchReplay { incremental, revalidate_v1, verify };

struct Batch {
  J summary;
  std::vector<DiscoveryModule> modules;
  std::vector<Export> exports;
  std::map<std::string, J> desktop_returns;
};

void check_envelope(const J &input) {
  check(input.isObject() && input.size() == 3 && input["schema"] == batch_schema &&
            input["module"].isString() && input["exports"].isArray() && !input["exports"].empty() &&
            input["exports"].size() <= max_exports, "Invalid verified gap batch");
}

bool desktop_job(const Path &path) {
  return path.filename().string().starts_with("job-") && path.filename().string().size() == 10;
}

Path checked_producer_root(const Path &relative) {
  const auto root = experiment_root() / relative;
  check(!relative.is_absolute() && relative != "." && !relative.empty() &&
            *relative.begin() != ".." && fs::canonical(root) == root && fs::is_directory(root),
        "Expected a producer directory inside the corpus experiments");
  return root;
}

J discover_producer_reports(const Path &configured) {
  const auto relative = configured.lexically_relative(experiment_root());
  const auto root = checked_producer_root(relative);
  std::vector<Path> reports;
  unsigned visited = 0;
  for (auto it = fs::recursive_directory_iterator(root); it != fs::recursive_directory_iterator(); ++it) {
    check(++visited <= max_pickup_entries, "Producer pickup exceeds directory entry limit");
    if (it.depth() == max_pickup_depth || desktop_job(it->path()))
      it.disable_recursion_pending();
    if (!desktop_job(it->path()) || !fs::is_directory(it->symlink_status()))
      continue;
    const auto report = it->path() / "report.json";
    const auto status = fs::symlink_status(report);
    if (status.type() == fs::file_type::not_found)
      continue;
    check(fs::is_regular_file(status) && fs::file_size(report) <= 1024 * 1024,
          "Invalid desktop producer report file");
    reports.push_back(report);
    check(reports.size() <= max_exports, "Producer pickup exceeds job report limit");
  }
  std::sort(reports.begin(), reports.end());
  auto input = object({{"root",relative.generic_string()},{"reports",array()}});
  for (const auto &report : reports) {
    const auto raw = bytes(report);
    if (parse(raw).isMember("verified_gap_batch"))
      input["reports"].append(object({{"path",report.lexically_relative(experiment_root()).generic_string()},
                                     {"sha256",sha(raw)}}));
  }
  return input;
}

std::vector<Export> checked_producer_exports(const J &registry, const J &input, J &module_name,
                                             bool recorded_v1_provenance) {
  check(input.isObject() && input.size() == 2 && input["root"].isString() && input["reports"].isArray() &&
            input["reports"].size() <= max_exports, "Invalid frozen producer pickup");
  const auto root = checked_producer_root(input["root"].asString());
  const auto experiments = experiment_root();
  std::vector<Export> rows;
  Path previous;
  for (const auto &reference : input["reports"]) {
    const auto path = reference_path(experiments, reference);
    const auto job = path.parent_path();
    const auto relative = job.lexically_relative(root);
    check(!relative.empty() && relative != "." && *relative.begin() != ".." && desktop_job(job) &&
              path.filename() == "report.json" && path == experiments / reference["path"].asString() &&
              (previous.empty() || previous < path), "Crossed or unordered desktop producer report");
    previous = path;
    const auto report = pinned_json(experiments, reference);
    const auto &pointer = report["verified_gap_batch"];
    const auto batch = job / "verified-gap-batch/batch.json";
    check(report["kind"] == "behaviour_program" && report["status"] == "failed" &&
              report["job"] == job.string() && pointer.isObject() && pointer.size() == 3 &&
              pointer["exports"].isUInt() && pointer["path"] == batch.lexically_relative(experiments).generic_string(),
          "Crossed desktop producer report or batch pointer");
    const auto batch_ref = object({{"path",pointer["path"]},{"sha256",pointer["sha256"]}});
    check(reference_path(experiments, batch_ref) == batch, "Redirected desktop producer batch");
    const auto envelope = pinned_json(experiments, batch_ref);
    check_envelope(envelope);
    if (module_name.isNull())
      module_name = envelope["module"];
    check(module_name == envelope["module"], "Producer pickup contains different discovery modules");
    const auto &entries = envelope["exports"];
    const auto &multi = report["capability_gaps"];
    const auto &single = report["capability_gap"];
    check(entries.size() == pointer["exports"].asUInt() && rows.size() + entries.size() <= max_exports &&
              ((multi.isObject() && single.isNull() && entries.size() == multi.size()) ||
               (multi.isNull() && single.isObject() && entries.size() == 1)),
          "Desktop producer batch has incomplete or excess action evidence");
    std::set<std::string> actions;
    for (const auto &entry : entries) {
      const auto checked = pinned_json(experiments, entry["checked"]);
      check(checked["action"].isString(), "Missing desktop producer action");
      const auto action = checked["action"].asString();
      check(!action.empty() && Path(action).filename() == action && actions.insert(action).second &&
                checked == (multi.isObject() ? multi[action] : single) &&
                reference_path(experiments, entry["checked"]) == job / "verified-gap-batch" / (action + ".checked.json") &&
                reference_path(experiments, entry["gap"]) == (multi.isObject()
                    ? job / "reviewed" / (action + ".gap.json") : job / "gap.json") &&
                reference_path(experiments, entry["decision"]) == job / "reviewed" / (action + ".decision.json"),
            "Crossed desktop producer action evidence");
      auto row = verified_export(registry, entry, true, recorded_v1_provenance);
      check(!row.verification.isNull() && row.verification["job_report_sha256"] == reference["sha256"],
            "Desktop producer report changed during verification");
      row.producer_proofs.append(object({{"report",reference},{"batch",batch_ref},
                                        {"evidence",row.entry},{"desktop_verification",row.verification}}));
      rows.push_back(std::move(row));
    }
  }
  return rows;
}

void select_registered_modules(const J &registry, Batch &batch) {
  const auto &policy = registry["gap_discovery_policy"];
  const auto &modules = registry["discovery_modules"];
  check(policy.isObject() && policy.size() == 3 && policy["schema"] == source_selection_schema &&
            policy["max_modules"].isUInt() && policy["max_searches"].isUInt() &&
            modules.isObject() && !modules.empty() && modules.size() <= policy["max_modules"].asUInt() &&
            batch.exports.size() - batch.desktop_returns.size() <= policy["max_searches"].asUInt() / modules.size(),
        "Registered discovery exceeds its module or search budget");
  auto pins = array();
  std::set<std::pair<std::string, std::string>> scopes;
  for (const auto &name : modules.getMemberNames()) {
    auto entry = registered_module(registry, name);
    const auto &pin = entry.registration["policy"]["sha256"];
    check(scopes.emplace(entry.source["id"].asString(), pin.asString()).second,
          "Duplicate registered discovery scope");
    pins.append(object({{"module",name},{"source",entry.source["id"]},
        {"registration_sha256",compact_hash(entry.registration)},{"policy_sha256",pin}}));
    batch.modules.push_back(std::move(entry));
  }
  batch.summary["source_selection"] = object({{"policy",policy},{"policy_sha256",compact_hash(policy)},
      {"modules",pins},{"planned_searches",Json::UInt((batch.exports.size() - batch.desktop_returns.size()) *
                                                     batch.modules.size())}});
}

Batch checked_batch(const J &registry, const J &reference, bool pickup,
                    const std::string &discovery_module, SourceSelection selection, bool recorded_v1_provenance) {
  J module_name;
  std::vector<Export> rows;
  if (pickup) {
    rows = checked_producer_exports(registry, reference, module_name, recorded_v1_provenance);
  } else {
    const auto input = pinned_json(experiment_root(), reference);
    check_envelope(input);
    module_name = input["module"];
    for (const auto &entry : input["exports"])
      rows.push_back(verified_export(registry, entry, false, recorded_v1_provenance));
  }
  Batch result{object({{"schema",pickup ? pickup_schema : batch_schema},{"input",reference},
      {"module",module_name},{"submitted",Json::UInt(rows.size())},{"duplicates",0},
      {"exports",array()},{"eligible",0}}), {}, {}, {}};
  if (selection == SourceSelection::producer && (!rows.empty() || !discovery_module.empty())) {
    if (!discovery_module.empty()) {
      check(rows.empty() || registry["discovery_modules"][module_name.asString()]["schema"] == "unllm.declaration-module-registration/1",
            "Discovery module selection requires a verified producer batch with a registered module");
      result.summary["producer_module"] = module_name;
      result.summary["module"] = discovery_module;
    }
    auto module = registered_module(registry, result.summary["module"].asString());
    check(discovery_module.empty() || module.registration["declaration_scope"] == "signed-package-headers",
          "Independent discovery selection requires a signed package header policy");
    result.summary["module_sha256"] = compact_hash(module.registration);
    result.modules.push_back(std::move(module));
  }

  std::map<std::pair<std::string, std::string>, Export> unique;
  unsigned duplicates = 0;
  for (auto &row : rows) {
    const auto key = std::make_pair(row.gap["gap_id"].asString(), row.gap["catalog_sha256"].asString());
    const auto found = unique.find(key);
    if (found == unique.end()) {
      unique.emplace(key, std::move(row));
    } else {
      check(found->second.evidence_key == row.evidence_key, "Conflicting exports for the same gap and catalog");
      if (pickup)
        found->second.producer_proofs.append(row.producer_proofs[0]);
      ++duplicates;
    }
  }
  result.summary["duplicates"] = duplicates;
  unsigned eligible = 0;
  for (auto &[key, row] : unique) {
    const auto &route = row.gap["diagnosis"]["route"];
    const bool relational = !row.relational_receipt.isNull();
    const bool allow = route == "catalog_review" && !relational;
    eligible += allow;
    auto disposition = object({{"gap_id",key.first},{"catalog_sha256",key.second},
        {"route",route},{"disposition",relational ? "pending_catalog_review" :
            allow ? "pending_shortlist" : "returned_to_" + route.asString()},
        {"evidence",row.entry},{"evidence_sha256",row.evidence_key},{"checked",row.checked}});
    if (relational)
      disposition["acquisition_receipt"] = row.relational_receipt;
    if (!row.verification.isNull())
      disposition["desktop_verification"] = row.verification;
    if (pickup)
      disposition["producer_proofs"] = row.producer_proofs;
    result.summary["exports"].append(disposition);
    if (allow)
      result.exports.push_back(std::move(row));
  }
  result.summary["eligible"] = eligible;
  return result;
}

std::string search_id(const DiscoveryModule &module, const Export &row) {
  return compact_hash(array({row.gap["gap_id"],row.gap["catalog_sha256"],
                            module.source["id"],module.registration["policy"]["sha256"]}));
}

J search_record(const DiscoveryModule &module, const Export &row, const J &packet) {
  const auto &policy = module.registration["policy"];
  const auto &ranking = packet["ranking"];
  check(packet["schema"] == "unllm.upstream-declaration-ranking/2" &&
            packet["source"]["source_id"] == module.source["id"] &&
            packet["source"]["approval"] == module.source["approval"] &&
            packet["policy_sha256"] == policy["sha256"] &&
            packet["demand_sha256"] == row.entry["gap"]["sha256"] &&
            packet["gap_id"] == row.gap["gap_id"] && packet["catalog_sha256"] == row.gap["catalog_sha256"] &&
            packet["qualification_authorized"] == false && packet["staging_authorized"] == false &&
            ranking["direct_matches"].isUInt() && ranking["ranked"].isArray() &&
            (ranking["direct_matches"].asUInt() == 0) == ranking["ranked"].empty(),
        "Ranked shortlist differs from its verified gap export");
  auto record = object({{"id",search_id(module,row)},{"family",module.name},
      {"state",ranking["ranked"].empty() ? "no_source_lead" : "pending_approval"},
      {"stream","demand-driven"},{"scope","verified_catalog_gap"},
      {"registration_sha256",compact_hash(module.registration)},{"packet_sha256",sha(dump(packet))},
      {"export_evidence_sha256",row.evidence_key},{"packet",packet}});
  if (packet.isMember("measurement_screen"))
    record["state"] = packet["measurement_screen"]["state"] == "measurement_evidence_gap"
        ? "measurement_evidence_gap" : "pending_review";
  if (row.verification["schema"] == verifier_v2 &&
      (packet["source"].isMember("public_headers") || packet["source"].isMember("public_header"))) {
    const auto &documentation = packet["upstream_documentation"];
    auto assessment = assess_file_digest_adapters(row.gap["typed_task"], row.vocabulary["roles"], ranking["ranked"], documentation);
    if (!assessment.isNull()) {
      assessment["evidence"] = object({{"gap_sha256",row.entry["gap"]["sha256"]},
          {"checked_sha256",row.entry["checked"]["sha256"]},{"checker_sha256",row.verification["checker_sha256"]},
          {"origin_vocabulary",row.entry["origin"]["vocabulary"]},{"ranking_packet_sha256",record["packet_sha256"]}});
      if (!documentation.isNull())
        assessment["evidence"]["upstream_documentation_sha256"] = sha(dump(documentation));
      record["adapter_assessment"] = std::move(assessment);
    }
  }
  return record;
}

J plan_verified_nominations(Batch verified, const J &previous = {},
                            SearchReplay replay = SearchReplay::incremental) {
  const auto experiments = experiment_root();
  std::map<std::string, const J *> searches;
  for (const auto *group : {"pending_families", "empty_searches"})
    for (const auto &record : previous[group])
      check(searches.emplace(record["id"].asString(), &record).second,
            "Duplicate prior discovery evidence");
  auto pending = array(), empty = array(), receipts = array();
  auto row_it = verified.exports.begin();
  for (auto &disposition : verified.summary["exports"]) {
    if (disposition.isMember("acquisition_receipt")) {
      receipts.append(disposition["acquisition_receipt"]);
      continue;
    }
    if (disposition["route"] != "catalog_review")
      continue;
    const auto &row = *row_it++;
    if (const auto returned = verified.desktop_returns.find(row.evidence_key); returned != verified.desktop_returns.end()) {
      disposition["disposition"] = "verified_existing_provider";
      receipts.append(returned->second);
      continue;
    }
    const auto &gap = row.entry["gap"];
    const auto gap_path = reference_path(experiments, gap);
    const auto gap_pin = gap["sha256"].asString();
    const auto measurement_schema = verified.summary.get("measurement_discovery","").asString();
    const auto measurement = !measurement_schema.empty()
        ? measurement_request(row.gap["typed_task"],row.vocabulary,
                              row.entry["origin"]["vocabulary"]["sha256"].asString()) : J();
    bool found_lead = false;
    for (const auto &module : verified.modules) {
      const auto policy_pin = module.registration["policy"]["sha256"].asString();
      const auto cached = searches.find(search_id(module, row));
      J record;
      if (cached != searches.end()) {
        auto prior = *cached->second;
        const auto &packet = prior["packet"];
        if (replay == SearchReplay::verify)
          verify_declaration_ranking(module.policy, policy_pin, gap_path, gap_pin, packet, measurement,
                                     measurement_schema);
        record = search_record(module, row, packet);
        // For the frozen v1 revalidation, only the export's proof identity changes.
        if (replay == SearchReplay::revalidate_v1)
          prior["export_evidence_sha256"] = record["export_evidence_sha256"];
        check(dump(record) == dump(prior), "Prior search differs from the updated pickup evidence");
        searches.erase(cached);
      } else {
        check(replay == SearchReplay::incremental, "Queue has no matching frozen declaration search");
        record = search_record(module, row,
            rank_upstream_declarations(module.policy, policy_pin, gap_path, gap_pin, measurement,
                                       measurement_schema));
      }
      if (record["state"] == "no_source_lead" || record["state"] == "measurement_evidence_gap")
        empty.append(std::move(record));
      else {
        found_lead = true;
        pending.append(std::move(record));
      }
    }
    if (!found_lead)
      disposition["disposition"] = measurement.isNull() ? "no_source_lead" : "measurement_evidence_gap";
  }
  check(searches.empty(), "Frozen queue contains unexpected declaration searches");
  auto nomination = object({{"gap_batch",verified.summary},{"pending_families",pending}});
  if (!empty.empty())
    nomination["empty_searches"] = std::move(empty);
  if (!receipts.empty())
    nomination["acquisition_receipts"] = std::move(receipts);
  return nomination;
}

bool observed_port_matches(const J &meaning, const J &requested, const J &port) {
  if (requested["port"] != port || requested.isMember("domain") || requested.isMember("record_framing") ||
      requested.isMember("separator_policy"))
    return false;
  for (const auto *field : {"role", "cardinality", "unit"})
    if (requested.isMember(field) &&
        (meaning[field] != requested[field] || meaning[std::string(field) + "_status"] != "observed"))
      return false;
  return !requested.isMember("unit_status") || meaning["unit_status"] == requested["unit_status"];
}

J desktop_return(const Path &package, const J &catalog_pin, const J &registration, const Export &row) {
  const auto &action = row.verification["action"];
  const auto &task = row.gap["typed_task"];
  const auto &task_pin = row.verification["lookup_task_sha256"];
  const auto experiments = experiment_root();
  const auto report = pinned_json(experiments, registration["report"]);
  const auto &selection = report["construction"]["reviewed_bindings"][action.asString()];
  if (selection.isNull() || selection["task_sha256"] != task_pin)
    return {};

  const auto job = reference_path(experiments, registration["report"]).parent_path();
  const auto recorded = [&](const std::string &name, const J &pin) {
    return object({{"path",(job / name).lexically_relative(experiments).generic_string()},{"sha256",pin}});
  };
  check(report["job"] == job.string() && report["kind"] == "behaviour_program" &&
            report["status"] == "validated" && report["language"] == "cpp" && report["validation"]["valid"] == true &&
            selection["catalog_sha256"] == catalog_pin && row.gap["catalog_sha256"] != catalog_pin &&
            task_pin == compact_hash(task),
        "Desktop selection belongs to a different reviewed catalog or task");
  const auto lookup = "reviewed/" + action.asString();
  const auto task_ref = recorded(lookup + ".task.json", row.verification["lookup_task_file_sha256"]);
  const auto decision_ref = recorded(lookup + ".decision.json", selection["decision_sha256"]);
  check(pinned_json(experiments, task_ref) == task, "Desktop selection task differs from the original export");
  const auto decision = pinned_json(experiments, decision_ref);
  check(decision["package"] == catalog_pin && decision["task_sha256"] == task_pin &&
            decision["status"] == "selected" && decision["search_complete"] == true &&
            decision["unrecognized"].isArray() && decision["unrecognized"].empty() &&
            decision["eligible"].isArray() && decision["eligible"].size() == 1 &&
            decision["eligible"][0] == selection["binding"],
        "Desktop consumer decision differs from the selected provider or catalog");

  const auto score = pinned_json(experiments, registration["scorecard"]);
  const auto trace = recorded(lookup + ".headers.d", selection["dependency_scan_sha256"]);
  const auto source = recorded("program.cpp", report["source_sha256"]);
  const auto program = recorded("program", score["program_sha256"]);
  const auto &specification = registration["specification"];
  check(score["schema"] == "unllm.desktop-record-inspector-replay/1" &&
            score["passed"] == true && score["application_delivered"] == true &&
            score["reviewed_bindings"][action.asString()] == selection &&
            score["source_sha256"] == report["source_sha256"] &&
            score["structured_spec_sha256"] == specification["sha256"] &&
            digest(reference_path(experiments, specification)) == specification["sha256"].asString() &&
            digest(reference_path(experiments, source)) == source["sha256"].asString() &&
            digest(reference_path(experiments, program)) == program["sha256"].asString() &&
            digest(reference_path(experiments, trace)) == trace["sha256"].asString(),
        "Desktop delivery evidence differs from the selected provider");

  const auto manifest = pinned_json(package, object({{"path","manifest.json"},{"sha256",catalog_pin}}));
  const auto &files = manifest["files"];
  const auto member = [&](const std::string &name) {
    return pinned_json(package, object({{"path",name},{"sha256",files[name]}}));
  };
  const auto rows = member("bundle/providers/contracts.json")["providers"];
  const auto contracts = member("contracts.json"), ports = member("semantic-ports.json");
  const auto &chosen = selection["binding"];
  const auto candidate = binding_review_summary(package, chosen, contracts, files);
  check(manifest["schema"] == "unllm.staged-acquisition/1" &&
            std::count(rows.begin(), rows.end(), chosen) == 1 && chosen["args"].isArray() && chosen["args"].empty() &&
            task["parameters"].isObject() && task["parameters"].empty() &&
            candidate["qualification"] == "ordinary-emission-tested" &&
            candidate["contract_sha256"] == selection["contract_sha256"],
        "Desktop selection does not identify an exact qualified catalog provider");
  const auto bundle = package / "bundle";
  const auto header = binding_header(bundle, chosen["header"].asString()).lexically_relative(bundle).generic_string();
  const auto identity = file_binding_identity(chosen, bundle);
  const auto &headers = selection["header_members"], &used = selection["used_headers"];
  check(selection["header"] == "reviewed/bundle/" + header &&
            headers.isObject() && used.isObject() && used[header] == selection["header_sha256"] &&
            identity["header_sha256"] == selection["header_sha256"] &&
            candidate["source"]["implementation_sha256"] == identity["header_sha256"] &&
            files["bundle/SHA256SUMS"] == selection["bundle_sha256"] &&
            digest(project_file(bundle, "SHA256SUMS")) == selection["bundle_sha256"].asString(),
        "Desktop selection header or bundle differs from the catalog");
  for (const auto &name : headers.getMemberNames())
    check(headers[name].isString() && files["bundle/" + name] == headers[name] &&
              digest(project_file(bundle, name)) == headers[name].asString(),
          "Desktop selected header member differs from the catalog: " + name);
  for (const auto &name : used.getMemberNames())
    check(used[name].isString() && headers[name] == used[name], "Desktop used header outside the reviewed closure");
  const auto components = member("bundle/components.json");
  unsigned packages_match = 0;
  for (const auto &component : components)
    if (component["id"] == chosen["brick"] && component["operation"] == chosen["effect"] &&
        component["header"] == chosen["header"] && component["packages"] == selection["packages"])
      ++packages_match;
  check(packages_match == 1, "Desktop selected link packages differ from the catalog");
  for (const auto *direction : {"input","output"}) {
    unsigned matches = 0;
    for (const auto &port : ports)
      if (port["direction"] == direction && port["provider"] == chosen["brick"] && port["binding"] == chosen["id"] &&
          port["contract_hash"] == selection["contract_sha256"] &&
          observed_port_matches(port, task[direction], chosen[direction == std::string_view("input") ? "from" : "to"]))
        ++matches;
    check(matches == 1, "Desktop selected provider lacks the exact reviewed semantic port");
  }

  auto receipt = acquisition_receipt(row.gap);
  receipt["gap_sha256"] = row.entry["gap"]["sha256"];
  receipt["disposition"] = "qualified_provider_proposed";
  receipt["reviewed_catalog_sha256"] = catalog_pin;
  receipt["proposed_catalog_sha256"] = catalog_pin;
  receipt["proposed_providers"] = array({candidate});
  receipt["consumer_decision_sha256"] = decision_ref["sha256"];
  receipt["inventory"] = gap_inventory(package, task, rows, contracts, ports, files);
  receipt["review_scope"] = "One verified desktop action and an exact previously selected binding on the reviewed catalog.";
  receipt["reason"] = "A sealed desktop selection supports the same action and typed lookup. Main owns retry and gap closure.";
  receipt["desktop_selection"] = object({{"schema","brick-miner.desktop-provider-return/1"},
      {"action",action},{"producer_export",row.entry},{"producer_proofs",row.producer_proofs},
      {"lookup_task_sha256",task_pin},{"origin_verification",row.verification},{"reviewed_binding",selection},
      {"lookup_task",task_ref},{"decision",decision_ref},{"report",registration["report"]},
      {"scorecard",registration["scorecard"]},{"specification",specification},
      {"source",source},{"program",program},{"dependency_scan",trace},
      {"logical_binding_id",identity["logical_id"]},{"binding_sha256",identity["binding_sha256"]}});
  return receipt;
}

void attach_desktop_returns(const J &registry, const Path &package, const J &pin, Batch &batch) {
  const auto &policy = registry["desktop_provider_evidence"];
  check(policy.isObject() && policy.size() == 2 && policy["schema"] == "brick-miner.desktop-provider-evidence/1" &&
            policy["reports"].isArray() && policy["reports"].size() <= 8, "Invalid desktop provider evidence registry");
  batch.summary["desktop_provider_review"] = object({{"schema",policy["schema"]},{"registry_sha256",compact_hash(policy)}});
  for (const auto &registration : policy["reports"]) {
    check(registration.isObject() && registration.size() == 4 && registration["catalog_sha256"].isString() &&
              registration["report"].isObject() && registration["scorecard"].isObject() &&
              registration["specification"].isObject(),
          "Invalid registered desktop selection");
    if (registration["catalog_sha256"] != pin)
      continue;
    for (const auto &row : batch.exports) {
      if (row.verification.isNull())
        continue;
      auto receipt = desktop_return(package, pin, registration, row);
      if (!receipt.isNull())
        check(batch.desktop_returns.emplace(row.evidence_key, std::move(receipt)).second,
              "Ambiguous registered desktop selections for this gap");
    }
  }
}

J header_comparison_coverage(const J &nomination) {
  auto results = array();
  for (const auto *group : {"pending_families", "empty_searches"})
    for (const auto &search : nomination[group]) {
      const auto &packet = search["packet"], &policy = packet["source"];
      if (!policy.isMember("public_header") && !policy.isMember("public_headers"))
        continue;
      const Path package = nomination["comparison_package"].asString();
      const auto manifest_bytes = bytes(package / "manifest.json");
      const auto &pin = nomination["comparison_manifest_sha256"];
      check(pin.isString() && sha(manifest_bytes) == pin.asString(), "Public header comparison catalog pin mismatch");
      const auto files = parse(manifest_bytes)["files"];
      const auto load_member = [&](const std::string &name) {
        check(files[name].isString(), "Missing public header comparison member: " + name);
        return pinned_json(package, object({{"path",name},{"sha256",files[name]}}));
      };
      const auto contracts = load_member("contracts.json");
      const auto raw = load_member("bundle/providers/contracts.json")["providers"];
      const auto ports = files.isMember("semantic-ports.json") ? load_member("semantic-ports.json") : array();
      const auto &task = packet["typed_task"];
      auto bindings = array();
      unsigned exact = 0;
      for (const auto &contract : contracts) {
        const auto &source = contract["source"];
        if (source["id"] != policy["source_id"] || source["archive_sha256"] != policy["package"]["sha256"] ||
            contract["qualification"]["level"] != "ordinary-emission-tested")
          continue;
        const auto &iface = contract["interface"];
        const auto row = select_binding(raw, contract["capability_id"].asString(), contract["provider_id"].asString(),
                                        iface["structural_input"].asString(), iface["structural_output"].asString());
        const auto binding = file_binding_identity(row, package / "bundle");
        const auto contract_pin = sha(dump(contract));
        check(iface["callable"] == row["call"] && source["implementation_sha256"] == binding["header_sha256"],
              "Public header comparison contract differs from its implementation");
        auto semantics = object();
        for (const auto &port : ports)
          if (port["provider"] == row["brick"] && port["binding"] == row["id"]) {
            const auto direction = port["direction"].asString();
            check((direction == "input" || direction == "output") && !semantics.isMember(direction) &&
                      port["contract_hash"] == contract_pin, "Crossed public header comparison port evidence");
            semantics[direction] = port;
          }
        const bool matches = observed_port_matches(semantics["input"], task["input"], row["from"]) &&
                             observed_port_matches(semantics["output"], task["output"], row["to"]) &&
                             iface["parameters"] == task["parameters"];
        exact += matches;
        bindings.append(object({{"binding_id",row["id"]},{"component_id",row["brick"]},{"callable",row["call"]},
            {"logical_id",binding["logical_id"]},{"binding_sha256",binding["binding_sha256"]},
            {"contract_sha256",contract_pin},{"implementation_sha256",binding["header_sha256"]},
            {"ports",semantics},{"matches_typed_provider_ports",matches}}));
      }
      results.append(object({{"gap_id",packet["gap_id"]},{"origin_catalog_sha256",packet["catalog_sha256"]},
          {"comparison_manifest_sha256",pin},{"source_id",policy["source_id"]},
          {"scope","ordinary_compatibility_bindings_from_the_same_signed_archive"},
          {"contracts_sha256",files["contracts.json"]},{"semantic_ports_sha256",files["semantic-ports.json"]},
          {"qualified_bindings",bindings},{"matching_typed_provider_ports",exact}}));
    }
  return results;
}

std::string discovery_override(const J &summary) {
  return summary.isMember("producer_module") ? summary["module"].asString() : std::string();
}

Batch checked_frozen_batch(const J &registry, const J &nomination, const J &input, bool recorded_v1 = false) {
  const auto &summary = nomination["gap_batch"];
  const auto registered = summary.isMember("source_selection");
  auto batch = checked_batch(registry, input, summary["schema"] == pickup_schema, discovery_override(summary),
      registered ? SourceSelection::registered_sources : SourceSelection::producer, recorded_v1);
  if (summary.isMember("measurement_discovery")) {
    const auto &schema = summary["measurement_discovery"];
    check(schema == measurement_screen_schema || schema == legacy_measurement_screen_schema,
          "Unknown frozen measured discovery schema");
    batch.summary["measurement_discovery"] = schema;
  }
  if (summary.isMember("desktop_provider_review")) {
    check(registered && summary["schema"] == pickup_schema, "Desktop return requires registered producer pickup");
    attach_desktop_returns(registry, nomination["comparison_package"].asString(),
        nomination["comparison_manifest_sha256"], batch);
  }
  if (registered)
    select_registered_modules(registry, batch);
  return batch;
}

J replace_gap_plan(J successor, J fields) {
  successor.removeMember("empty_searches");
  successor.removeMember("acquisition_receipts");
  for (const auto &key : fields.getMemberNames())
    successor[key] = std::move(fields[key]);
  attach_gap_comparison_coverage(successor);
  return successor;
}
} // namespace

J review_relational_file_gap(const Path &file, const std::string &pin, const Path &origin) {
  const auto gap = pinned_json(experiment_root(),file_reference(file,pin));
  const auto task = admitted_gap_task(gap);
  check(relational_file_gap(gap),"Expected a checked relational file gap");
  const auto original = local_json(file.parent_path() / "verified-gap-batch/batch.json");
  check(original["exports"].isArray() && original["exports"].size() == 1,
        "Missing sole export from the original relational file job");
  const auto &entry = original["exports"][0u];
  check(entry["origin"]["manifest"] == file_reference(origin / "manifest.json",gap["catalog_sha256"]),
        "Relational standalone review requires the exact origin catalog");
  return checked_relational_review(file,gap,task,entry);
}

J preflight_relational_gap_batch(const J &registry, const Path &batch, const std::string &pin,
                                 const Path &prepared, const std::string &prepared_pin) {
  const auto reference = file_reference(batch,pin);
  const auto verified = checked_batch(registry,reference,false,{},SourceSelection::registered_sources,false);
  auto projections = object(), deferred = object();
  for (const auto &entry : verified.summary["exports"]) {
    const auto &receipt = entry["acquisition_receipt"];
    check(receipt["disposition"] == "pending_catalog_review" && receipt["mining_authorized"] == false,
          "Relational gap preflight accepts only verified pending relational exports");
    const auto &scope = receipt["review_scope"];
    const auto &edge = receipt["reviewed_edge"];
    const auto id = receipt["gap_id"].asString();
    const auto origin = object({{"catalog_sha256",receipt["catalog_sha256"]},
        {"gap_sha256",receipt["gap_sha256"]},{"lookup_task_sha256",receipt["lookup_task_sha256"]},
        {"acquisition_receipt_sha256",sha(dump(receipt))},{"producer_evidence",receipt["producer_evidence"]},
        {"catalog_projection_sha256",edge["catalog_projection_sha256"]},
        {"qualification_records_sha256",edge["qualification_records_sha256"]},
        {"compatibility_matches",edge["compatibility_matches"]}});
    const bool projection = scope == "read_only_relation_projection";
    check(projection || scope == "existing_database_transaction","Unsupported relational acquisition scope");
    auto &demand = projection ? projections[id] : deferred[id];
    const auto required = projection ? object({{"from",edge["from"]},{"to",edge["to"]},
        {"access",edge["access"]},{"source",edge["source"]}}) :
        object({{"from",edge["from"]},{"to",edge["to"]},{"state_input",edge["state_input"]},{"contract",edge["contract"]}});
    if (demand.isNull())
      demand = object({{"gap_id",id},{"scope",scope},{"required_edge",required},
          {"confirmed_admission",receipt["confirmed_admission"]},{"origins",array()}});
    check(demand["required_edge"] == required && demand["confirmed_admission"] == receipt["confirmed_admission"],
          "Relational origins disagree on one demand");
    demand["origins"].append(origin);
    if (projection)
      demand["checked_edge"] = edge;
    else
      demand["disposition"] = "deferred_distinct_transaction";
  }
  check(projections.size() == 1,"Relational gap preflight requires one read-only projection demand");
  auto demand = *projections.begin();
  demand["retained_lead"] = projection_predecessor(registry,demand["checked_edge"],demand["origins"]);
  demand.removeMember("checked_edge");
  demand["acquisition_route"] = "adapt_retained_provider";
  demand["first_blocker"] = object({{"id","typed_row_abi_unavailable"},
      {"retained_abi","brick_data::Rows with std::vector<std::string> fields"},
      {"required","A Main-consumable row contract and ABI that preserves integer values and represents SQL NULL separately from text."},
      {"measured_limits","The legacy reader converted numeric columns to strings and refused a selected NULL after one valid row."}});
  demand["reference_needed"] = object({{"type","independent typed-row fixture oracle"},
      {"checks",array({"Read-only SQLite file and unchanged input inventory.",
          "Positive signed integer cells retain integer precision and their associated nullable text within each row.",
          "Selected NULL, empty text and nonempty text remain distinct.",
          "Identical tuples retain multiplicity, with no ordering requirement added to the admitted projection.",
          "Run standalone and ordinary reader checks on the same sealed cases, with exact edge removal."})},
      {"current_evidence","Archived exact scans selector observes text rows and does not qualify this typed projection."}});
  auto report = object({{"schema","brick-miner.relational-gap-preflight/1"},{"input",reference},
      {"status","blocked_on_typed_row_abi"},{"demand",demand},{"deferred",deferred},
      {"proposal_ready",false},{"proposal_sha256",J()},{"candidate_cap",0},{"eligible_profiles",0},
      {"source_screenings",0},{"scheduled_jobs",array()},{"reserved",false},{"candidate_attempts",0},
      {"mining_authorized",false},{"staged",false},{"activated",false}});
  if (!prepared.empty()) {
    report["prepared_candidate"] = check_prepared_projection(demand,registry,prepared,prepared_pin);
    report["status"] = "blocked_on_ordinary_typed_qualification";
    report["demand"]["acquisition_route"] = "prepared_sqlite_api_adapter";
    report["demand"]["first_blocker"] = object({{"id","typed_projection_qualification_job_unavailable"},
        {"reason","The ordinary SQLite worker profiles do not bind a prepared typed-row reader to standalone, ordinary-emission and exact-removal checks."},
        {"required","Connect the prepared trial ABI to a bounded qualification worker and Main's reviewed typed emitter route."}});
  }
  return report;
}

J plan_gap_nominations(const J &registry, const Path &batch, const std::string &pin,
                       const std::string &discovery_module) {
  const auto relative = fs::canonical(batch).lexically_relative(fs::canonical(experiment_root()));
  auto verified = checked_batch(registry, object({{"path",relative.generic_string()},{"sha256",pin}}),
                                false, discovery_module, SourceSelection::producer, false);
  verified.summary["measurement_discovery"] = measurement_screen_schema;
  return plan_verified_nominations(std::move(verified));
}

J plan_producer_gap_nominations(const J &registry, const Path &root, const std::string &discovery_module,
                                const Path &comparison, const std::string &comparison_pin) {
  const auto automatic = discovery_module.empty();
  auto batch = checked_batch(registry, discover_producer_reports(root), true, discovery_module,
      automatic ? SourceSelection::registered_sources : SourceSelection::producer, false);
  batch.summary["measurement_discovery"] = measurement_screen_schema;
  if (automatic) {
    attach_desktop_returns(registry, comparison, comparison_pin, batch);
    select_registered_modules(registry, batch);
  }
  return plan_verified_nominations(std::move(batch));
}

J plan_producer_gap_update(const J &registry, const J &previous) {
  const auto &summary = previous["gap_batch"];
  check(summary["schema"] == pickup_schema, "Pickup requires a frozen producer-root queue");
  const auto &original = summary["input"];
  const auto current = discover_producer_reports(checked_producer_root(original["root"].asString()));
  const auto &reports = current["reports"];
  for (const auto &report : original["reports"])
    check(std::find(reports.begin(), reports.end(), report) != reports.end(),
          "Frozen producer report is missing or changed: " + report["path"].asString());
  if (current == original)
    return {};
  return replace_gap_plan(previous,
      plan_verified_nominations(checked_frozen_batch(registry, previous, current), previous));
}

void attach_gap_comparison_coverage(J &nomination) {
  auto coverage = header_comparison_coverage(nomination);
  if (!coverage.empty())
    nomination["comparison_coverage"] = std::move(coverage);
}

bool has_recorded_desktop_v1_verifier(const J &registry, const J &nomination) {
  const auto &legacy = registry["gap_verifiers"]["desktop-qt-requirements"]["checker"]["sha256"];
  const auto &exports = nomination["gap_batch"]["exports"];
  return legacy.isString() && std::any_of(exports.begin(), exports.end(), [&](const auto &row) {
    const auto &proof = row["desktop_verification"];
    return proof["schema"] == verifier_v1 && proof["checker_sha256"] == legacy;
  });
}

J revalidate_desktop_v1_nominations(const J &registry, const J &previous) {
  check(has_recorded_desktop_v1_verifier(registry, previous), "Queue lacks recorded legacy verifier provenance");
  const auto &summary = previous["gap_batch"];
  return replace_gap_plan(previous, plan_verified_nominations(checked_frozen_batch(registry, previous, summary["input"]),
      previous, SearchReplay::revalidate_v1));
}

void verify_gap_nominations(const J &registry, const J &nomination) {
  const auto &summary = nomination["gap_batch"];
  const auto verified = plan_verified_nominations(checked_frozen_batch(registry, nomination, summary["input"],
      has_recorded_desktop_v1_verifier(registry, nomination)), nomination, SearchReplay::verify);
  for (const auto *field : {"gap_batch", "pending_families", "empty_searches", "acquisition_receipts"})
    check(nomination.isMember(field) == verified.isMember(field) && dump(nomination[field]) == dump(verified[field]),
          "Frozen gap batch differs from verified exports: " + std::string(field));
  const auto coverage = header_comparison_coverage(nomination);
  check(coverage.empty() ? !nomination.isMember("comparison_coverage")
                         : dump(nomination["comparison_coverage"]) == dump(coverage),
        "Frozen public header comparison coverage changed");
}
} // namespace v5
