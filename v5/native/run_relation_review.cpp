#include "run_relation_review.hpp"
#include "database.hpp"
#include "family_semantics.hpp"
#include "migration_reports.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include <algorithm>
#include <regex>
#include <set>

namespace v5 {
namespace {
constexpr auto raw_member = "bundle/providers/contracts.json";
constexpr auto cases_member = "evidence/sequence-probes.json";
constexpr auto direct_member = "evidence/standalone.json";
constexpr auto emitted_member = "evidence/integration.json";
constexpr auto client_member = "evidence/sequence-client.cpp";
constexpr auto source_member = "evidence/measure-source.json";

J ref(const Path &file) {
  return object({{"path",file.string()},{"sha256",digest(file)}});
}

Path evidence_file(const J &input, std::uintmax_t cap = 1024 * 1024) {
  static const std::regex pin("[a-f0-9]{64}");
  const auto root = runs.parent_path();
  const Path path = input["path"].asString();
  check(input.size() == 2 && path.is_absolute() && std::regex_match(input["sha256"].asString(),pin) &&
        project_file(root,path.lexically_relative(root).generic_string()) == path &&
        fs::is_regular_file(path) && fs::file_size(path) <= cap && digest(path) == input["sha256"].asString(),
        "Missing or changed run-relation evidence: " + path.string());
  return path;
}

struct Catalog {
  Path root;
  J pin, manifest;
  Path member(const std::string &name) const {
    const auto path = project_file(root,name);
    check(path == root / name && manifest["files"][name].isString() &&
          digest(path) == manifest["files"][name].asString(),"Run-relation catalog member differs: " + name);
    return path;
  }
};

Catalog open_catalog(const J &origin, NumericStageVerifier &verify_numeric, J *verified_return) {
  const Path package = origin["path"].asString();
  check_corpus(package);
  const auto file = evidence_file(object({{"path",(package / "manifest.json").string()},
                                           {"sha256",origin["sha256"]}}),16 * 1024 * 1024);
  Catalog catalog{package,origin["sha256"],load(file)};
  constexpr auto composition = "evidence/reviewed-siblings/composition.json";
  if (catalog.manifest["files"].isMember(composition)) {
    const auto reviewed = load(catalog.member(composition));
    auto handoff = verify_reviewed_sibling_catalog(package,catalog.pin.asString(),
        catalog.member("evidence/reviewed-siblings/inputs.json"),reviewed["inputs_sha256"].asString(),verify_numeric);
    if (verified_return)
      *verified_return = std::move(handoff);
  } else
    verify(package,catalog.pin.asString());
  return catalog;
}

J admitted_identity(const J &goal) {
  auto typed = goal;
  J admission;
  check(typed.removeMember("admission",&admission) && admission["kind"] == "confirmed-typed-input",
        "Run relation needs an admitted task");
  auto identity = object({{"typed_task",typed},{"goal_id",admission["goal_id"]}});
  for (const auto &field : admission.getMemberNames()) {
    if (field == "kind" || field == "goal_id")
      continue;
    auto values = strings(admission[field]);
    check(!values.empty(),"Empty admitted obligation set: " + field);
    std::sort(values.begin(),values.end());
    check(std::adjacent_find(values.begin(),values.end()) == values.end(),
          "Repeated admitted obligation: " + field);
    identity[field] = string_array(values);
  }
  return identity;
}

J checked_origin(const J &handoff, const std::string &arm, const J &identity) {
  const auto &entry = handoff["checked"][arm], &origin = handoff["catalogs"][arm];
  const auto checked_path = evidence_file(entry["receipt"]);
  const auto dir = checked_path.parent_path() / "job";
  const auto checked = load(checked_path);
  const auto gap_pin = object({{"path",(dir / "gap.json").string()},{"sha256",checked["artifacts"]["gap.json"]}});
  const auto decision_pin = object({{"path",(dir / "decision.json").string()},{"sha256",checked["artifacts"]["decision.json"]}});
  const auto gap = load(evidence_file(gap_pin)), decision = load(evidence_file(decision_pin));
  evidence_file(object({{"path",(Path(origin["path"].asString()) / "manifest.json").string()},
                        {"sha256",origin["sha256"]}}),16 * 1024 * 1024);
  for (const auto &key : identity.getMemberNames())
    check(gap[key] == identity[key],"Checked run-relation goal crossed its original obligation: " + key);
  auto normalized = identity["typed_task"];
  auto admission = identity;
  admission.removeMember("typed_task");
  admission["kind"] = "confirmed-typed-input";
  normalized["admission"] = admission;
  const auto &lookup = gap["diagnosis"]["sequence_file_lookup"];
  check(gap["schema"] == "unllm.capability-gap/1" && gap["gap_id"] == compact_hash(identity) &&
        gap["catalog_sha256"] == origin["sha256"] && gap["mining_authorized"] == false &&
        gap["gap_id"] == checked["gap_id"] && gap["diagnosis"] == checked["diagnosis"] &&
        gap["goal_id"] == checked["goal_id"] && gap["obligation_ids"] == checked["obligation_ids"] &&
        decision["package"] == origin["sha256"] && decision["task_sha256"] == compact_hash(normalized) &&
        decision["sequence_file_lookup"] == lookup && decision["eligible"] == array() &&
        decision["search_complete"] == true && decision["status"] == "missing_evidence" &&
        lookup["first_failed_stage"] == entry["stage"] && checked["first_failed_stage"] == entry["stage"] &&
        checked["observed_status"] == "construction_failure" && checked["application_delivered"] == false,
        "Checked run-relation build or catalog differs from its pinned producer artifacts");
  return object({{"catalog",origin},{"checked",entry["receipt"]},{"gap",gap_pin},
       {"decision",decision_pin},{"first_failed_stage",entry["stage"]},{"lookup",lookup}});
}

void enumerate_sequences(J &inputs, J &prefix, unsigned left) {
  inputs.append(prefix);
  if (!left)
    return;
  for (const auto *record : {"","a","z"}) {
    prefix.append(record);
    enumerate_sequences(inputs,prefix,left-1);
    J tail;
    prefix.removeIndex(prefix.size()-1,&tail);
  }
}

J expected_runs(const J &input) {
  auto out = array();
  for (Json::ArrayIndex i=0; i<input.size();) {
    const auto &first = input[i];
    check(first.isString(),"Run observation is outside byte-string records");
    out.append(first);
    do { ++i; } while (i < input.size() && input[i] == first);
  }
  return out;
}

J compare_runs(const J &inputs, const J &observed) {
  check(observed.isArray() && observed.size() == inputs.size(),"Incomplete run observation");
  unsigned differences = 0;
  J first;
  for (Json::ArrayIndex i=0; i<inputs.size(); ++i) {
    const auto expected = expected_runs(inputs[i]);
    if (expected == observed[i])
      continue;
    if (!differences++)
      first = object({{"case_index",i},{"input",inputs[i]},{"reference",expected},{"observed",observed[i]}});
  }
  return object({{"tested",inputs.size()},{"different_outputs",differences},{"first_difference",first}});
}

J archived_abi(const J &raw, const std::string &header) {
  const auto call = raw["call"].asString();
  static const std::regex names(R"(([A-Za-z_][A-Za-z0-9_]*)::([A-Za-z_][A-Za-z0-9_]*))");
  std::smatch qualified;
  check(std::regex_match(call,qualified,names) && raw["args"] == array() &&
        header.find("\nnamespace " + qualified[1].str() + " {\nusing Strings = std::vector<std::string>;\n") != header.npos,
        "Expected the pinned string-vector source ABI");
  const std::regex declaration("\\ninline Strings " + qualified[2].str() +
      R"(\(Strings [A-Za-z_][A-Za-z0-9_]*\) \{)");
  std::smatch found;
  check(std::regex_search(header,found,declaration),"Missing by-value declaration for the observed exact callable");
  return object({{"callable",call},{"raw_parameters",raw["args"]},{"arity",1},
      {"input_cpp_type","std::vector<std::string>"},{"result_cpp_type","std::vector<std::string>"},
      {"input_passing","by_value"},{"declaration",found.str().substr(1)},
      {"scope","source interface and archived C++17 use"}});
}

J source_proof(const Catalog &catalog, const J &contract, const J &raw) {
  const auto registry_path = catalog.member("sources.json");
  const auto &source = contract["source"];
  const auto archived = approved_source_entry(load(registry_path),source["id"]);
  const auto receipt = load(catalog.member(source_member));
  const Path archive = archived["archive"].asString();
  check_corpus(archive);
  check(archived["method"] == "reviewed-local-git-archive" && archived["sha256"] == source["archive_sha256"] &&
        archived["sha256"] == receipt["archive_sha256"] && archived["revision"] == source["revision"] &&
        archived["revision"] == receipt["revision"] && source["source_registry_sha256"] == digest(registry_path) &&
        digest(archive) == archived["sha256"].asString(), "Retained sequence source authority differs");
  auto members = object();
  for (const auto &name : archived["members"].getMemberNames()) {
    const auto &record = archived["members"][name];
    check(record == receipt["unchanged_members"][name] &&
          sha(archive_member(archived, record[0u].asString())) == record[1u].asString() &&
          digest(catalog.member("bundle/" + name)) == record[1u].asString(),
          "Retained sequence source, dependency or catalog bytes differ: " + name);
    members["bundle/" + name] = record[1u];
  }
  const auto header_path = binding_header(catalog.root / "bundle",raw["header"].asString());
  check(digest(header_path) == source["implementation_sha256"].asString() &&
        sha(archive_member(archived,"LICENSE")) == archived["rights"]["notice_sha256"].asString(),
        "Retained sequence implementation or notice differs");
  return object({{"id",source["id"]},{"archive",ref(archive)},{"registry",ref(registry_path)},
      {"revision",source["revision"]},{"approval",archived["approval"]},{"rights",archived["rights"]},
      {"implementation",ref(header_path)},{"member_pins",members},{"abi",archived_abi(raw,bytes(header_path))}});
}

J import_disposition(const Catalog &catalog, const J &binding, const J &source) {
  const auto id = binding["key"]["binding_id"].asString();
  const auto registry = v5_root() / "sources.json", local_batches = v5_root() / "reviewed-local-batches.json";
  const auto rules = load(registry);
  auto registrations = array(), reviewed_returns = array();
  for (const auto *list : {"reviewed_import_batches","qualified_review_batches"})
    for (const auto &name : rules[list].getMemberNames())
      for (const auto &row : reviewed_import_members(rules[list],name))
        if (row["binding_id"] == id)
          registrations.append(object({{"registry_section",list},{"batch",name}}));
  const auto local = load(local_batches)["batches"];
  for (const auto &name : local.getMemberNames())
    if (local[name]["members"].isMember(id))
      reviewed_returns.append(name);
  J refusal;
  try {
    // The staging importer starts with this read-only reconciliation before allocating a stage.
    reconcile_active_bindings(catalog.root,catalog.pin.asString(),registry,digest(registry));
  } catch (const std::exception &error) {
    refusal = error.what();
  }
  return object({{"disposition","pending_exact_import_review"},{"runtime_transfer_authorized",false},
      {"review_artifact_authorized",true},{"recorded_source_approval",source["approval"]},
      {"importer","stage_reviewed_bindings"},{"read_only_gate","reconcile_active_bindings"},
      {"read_only_gate_refusal",refusal},{"source_registry_sha256",digest(registry)},
      {"local_batch_registry_sha256",digest(local_batches)},
      {"registered_batch_references",registrations},{"reviewed_local_member_references",reviewed_returns},
      {"required_decision","Reviewed exact-binding scope on this catalog for the current relation, both ordered ports and exact lookup."}});
}
} // namespace

namespace {
J derive_current_run_relation(const Path &handoff, const std::string &pin,
                               NumericStageVerifier &verify_numeric, bool include_historical_admission,
                               J *verified_parent_return = nullptr) {
  const auto handoff_ref = object({{"path",handoff.string()},{"sha256",pin}});
  const auto packet = load(evidence_file(handoff_ref));
  check(packet["schema"] == "unllm.station-itinerary-checkpoint/1" &&
        packet["application_delivered"] == false && packet["mining_authorized"] == false &&
        packet["checked"].size() == 2,"Expected the sealed ordinary sequence failure");
  const auto &goal_ref = packet["admitted"]["goal"];
  const auto identity = admitted_identity(load(evidence_file(goal_ref)));
  const auto &task = identity["typed_task"], &operation = task["operation"];
  check(operation == object({{"kind","stable_run_representatives"},{"comparison","byte_equal"},
        {"runs","maximal_consecutive"},{"representative","first"},{"order","input"},
        {"empty_result","empty_sequence"}}) && task["parameters"] == object(),
        "No archived observation profile for this requested run relation");

  const auto historical = load(evidence_file(packet["frozen_baseline"]));
  check(historical["english"] == packet["english_result"] &&
        historical["english"]["program_emitted"] == false && historical["formal"]["program_emitted"] == false,
        "Historical station intake controls differ");
  evidence_file(packet["consumer"],64 * 1024 * 1024);
  auto origins = object();
  J selected_origin;
  for (const auto &arm : packet["checked"].getMemberNames()) {
    origins[arm] = checked_origin(packet,arm,identity);
    if (origins[arm]["first_failed_stage"] == "qualified_run_transform_lookup") {
      check(selected_origin.isNull(),"Ambiguous current run-relation selection");
      selected_origin = origins[arm];
    }
  }
  const auto &lookup = selected_origin["lookup"];
  check(lookup["reader_status"] == "reviewed_lf_framing" && lookup["required_operation"] == operation &&
        lookup["eligible_transforms"] == array(),"No checked current transform evidence gap");
  const auto catalog = open_catalog(selected_origin["catalog"],verify_numeric,verified_parent_return);
  const auto rows = load(catalog.member(raw_member))["providers"], contracts = load(catalog.member("contracts.json"));
  const auto cases = load(catalog.member(cases_member)), direct = load(catalog.member(direct_member));
  const auto ordinary = load(catalog.member(emitted_member));
  auto fixed = array(), bounded = array(), prefix = array();
  for (const auto &entry : cases)
    fixed.append(entry["records"]);
  enumerate_sequences(bounded,prefix,4);
  check(!fixed.empty() && bounded.size() == 121 && fs::is_regular_file(catalog.member(client_member)),
        "Missing fixed or bounded sequence evidence");
  auto comparisons = array(), pending = array();
  J match, contract;
  for (const auto &raw : rows) {
    if (raw["from"] != task["input"]["port"] || raw["to"] != task["output"]["port"] ||
        raw.get("args",array()) != array() || raw.isMember("when"))
      continue;
    const auto id = raw["id"].asString();
    if (!direct[id].isMember("bounded_outputs") || !cases[0u].isMember(id)) {
      pending.append(id);
      continue;
    }
    const auto it = std::find_if(contracts.begin(),contracts.end(),[&](const J &row) {
      return row["provider_id"] == raw["brick"] && row["capability_id"] == raw["effect"] &&
             row["interface"]["callable"] == raw["call"];
    });
    check(it != contracts.end(),"Sequence observations lack the current contract: " + id);
    auto binding = file_binding_identity(raw,catalog.root / "bundle");
    binding["contract_sha256"] = sha(dump(*it));
    binding["qualification"] = (*it)["qualification"]["level"];
    check(binding["header_sha256"] == (*it)["source"]["implementation_sha256"] &&
          binding["qualification"] == "ordinary-emission-tested","Observation binding or qualification differs");
    check_sequence_evidence(catalog.root,*it,raw);
    const auto fixed_comparison = compare_runs(fixed,direct[id]["fixed"]);
    const auto bounded_comparison = compare_runs(bounded,direct[id]["bounded_outputs"]);
    comparisons.append(object({{"binding",binding},{"fixed",fixed_comparison},{"bounded",bounded_comparison}}));
    if (fixed_comparison["different_outputs"].asUInt() || bounded_comparison["different_outputs"].asUInt())
      continue;
    check(match.isNull(),"Multiple archived bindings match the requested finite relation");
    match = object({{"raw",raw},{"identity",binding}});
    contract = *it;
  }
  check(!match.isNull() && comparisons.size() > 1,"Missing a discriminated run observation");
  const auto &binding = match["identity"], &raw = match["raw"];
  const auto id = raw["id"].asString();
  const auto &leads = lookup["historical_transform_leads"];
  const auto lead = std::find_if(leads.begin(),leads.end(),[&](const auto &entry) {
    return entry["identity"] == binding;
  });
  check(lead != leads.end(),"Derived exact tuple differs from the checked lookup lead");

  const auto &archived = ordinary[id];
  const auto &staged = archived["staged"], &removed = archived["removed"];
  const auto &probes = staged["probes"];
  check(staged["result"] == "passed" && archived["baseline"] == staged &&
        staged["binary_sha256"].isString() && staged["emitted_sha256"].isString() &&
        probes.size() == fixed.size() + 2 &&
        sha(dump(probes)) == contract["fingerprint"]["observations_sha256"].asString() &&
        removed["result"] == "no complete program" &&
        removed["gaps"]["r"].asString().starts_with("No provider chain for requested outcomes: "),
        "Archived ordinary qualification or exact removal differs");
  constexpr std::string_view gap_prefix = "No provider chain for requested outcomes: ";
  const auto removed_goal = parse(removed["gaps"]["r"].asString().substr(gap_prefix.size()));
  check(removed_goal.size() == 1 && removed_goal[0u]["outcome"] == raw["effect"] &&
        removed_goal[0u]["parameters"] == object(),"Archived removal crossed the requested effect");
  J boundaries = object();
  for (Json::ArrayIndex index=0; index<fixed.size(); ++index) {
    const auto &input = fixed[index], &out = direct[id]["fixed"][index];
    check(probes[index] == compact_hash(out),"Direct and ordinary output hash differ");
    if (input.empty())
      boundaries["empty_input"] = index;
    if (out.size() < input.size())
      boundaries["adjacent_duplicates_collapsed"] = index;
    std::set<std::string> seen;
    for (const auto &value : out)
      if (!seen.insert(value.asString()).second)
        boundaries["separated_returns_kept"] = index;
  }
  check(boundaries.size() == 3 && probes[fixed.size()] == "missing-input" &&
        probes[fixed.size()+1] == "destination-directory","Incomplete archived run boundary evidence");

  const auto source = source_proof(catalog,contract,raw);
  const auto ports = load(catalog.member("semantic-ports.json"));
  const auto vocabulary = load(catalog.member("semantic-vocabulary.json"));
  Database db(catalog.member("contracts.sqlite"),true);
  verify_semantic_index(db,ports);
  const auto exact = load(catalog.member(qualified_records))["records"];
  check(std::none_of(exact.begin(),exact.end(),[&](const J &record) {
          return record["binding"]["key"] == binding["key"];
        }) && db.query("SELECT logical_id FROM binding WHERE logical_id=?",{binding["logical_id"].asString()}).empty(),
        "Checked run candidate is already present in the exact qualified index");

  auto port_fact = [&](const std::string &direction) {
    const auto &need = task[direction], &current = (*lead)[direction];
    check(current["role_status"] == "unknown" && current["cardinality_status"] == "unknown" &&
          current["contract_hash"] == binding["contract_sha256"] &&
          std::count(ports.begin(),ports.end(),current) == 1 &&
          need["role"] == "ordered_text_records" && need["cardinality"] == "sequence" &&
          vocabulary["roles"].isMember("ordered_text_records") && vocabulary["cardinalities"].isMember("sequence"),
          "Current projected port or proposed sequence meaning differs: " + direction);
    return object({{"role",need["role"]},{"role_status","observed"},{"cardinality",need["cardinality"]},
                   {"cardinality_status","observed"},{"unit",J()},{"unit_status","not-applicable"}});
  };
  auto facts = object({{"input",port_fact("input")},{"output",port_fact("output")},
      {"observation_scope","Finite retained byte-record outputs; preserve encounter order among runs."},
      {"input_restriction",object({{"discharge_required",false}})}});
  const auto proposed_ports = family_semantic_ports(contract,raw,facts,"review.json#observation");
  auto artifacts = object();
  for (const auto *member : {raw_member,cases_member,direct_member,emitted_member,client_member,source_member,
                           "sources.json","contracts.json","contracts.sqlite","semantic-ports.json",
                           "semantic-vocabulary.json",qualified_records})
    artifacts[member] = catalog.manifest["files"][member];
  auto review = object({{"schema","unllm.current-run-relation-review/1"},{"status","verified_observations_pending_admission"},
      {"producer_handoff",handoff_ref},{"goal",goal_ref},{"gap_id",compact_hash(identity)},
      {"catalog",selected_origin["catalog"]},{"checked_origins",origins},{"historical_intake",packet["frozen_baseline"]},
      {"selection",match},{"contract",contract},{"implementation",source},{"artifact_sha256",artifacts},
      {"prior_order_law",(*lead)["historical_order_review"]},
      {"observation",object({{"relation",operation},{"status","observed"},{"formal_proof","unknown"},
          {"fixed_cases",fixed.size()},{"bounded_cases",bounded.size()},
          {"bounded_domain",direct[id]["domain"]},{"witness_indices",boundaries},
          {"equal_copy_provenance","Output bytes match the first representative; copies within a byte-equal run are indistinguishable."},
          {"archived_ordinary",object({{"output_type","application/json"},{"fixed_value_matches",fixed.size()},
              {"binary_sha256",staged["binary_sha256"]},{"emitted_sha256",staged["emitted_sha256"]},
              {"exact_removal",removed}})}})},
      {"current_ports",array({(*lead)["input"],(*lead)["output"]})},{"proposed_ports",proposed_ports},
      {"same_shape_comparisons",comparisons},{"same_shape_outside_observation_cohort",pending},
      {"remaining_endpoint","LF writing and preservation obligations need independent consumer evidence. Existing detached writer scope is unchanged."},
      {"new_selectable_capabilities",0},{"provider_invocations",0},{"staged",false},{"production_activation",false}});
  if (include_historical_admission)
    review["admission"] = import_disposition(catalog,binding,source);
  return review;
}
} // namespace

J review_current_run_relation(const Path &handoff, const std::string &pin,
                              NumericStageVerifier &verify_numeric) {
  return derive_current_run_relation(handoff,pin,verify_numeric,true);
}

J verify_current_run_relation_evidence(const Path &review, const std::string &pin,
                                       const Path &package, const std::string &package_pin,
                                       const std::string &selection, NumericStageVerifier &verify_numeric,
                                       J *verified_parent_return) {
  auto recorded = load(evidence_file(object({{"path",review.string()},{"sha256",pin}})));
  check(recorded["catalog"] == object({{"path",package.string()},{"sha256",package_pin}}) &&
        recorded["selection"]["identity"]["key"]["binding_id"] == selection,
        "Current-contract review crosses the retained import parent or binding");
  check(recorded["admission"]["disposition"] == "pending_exact_import_review" &&
        recorded["admission"]["runtime_transfer_authorized"] == false,
        "Expected observational review without transfer authority");
  const auto &producer = recorded["producer_handoff"];
  const auto derived = derive_current_run_relation(producer["path"].asString(),producer["sha256"].asString(),
                                                   verify_numeric,false,verified_parent_return);
  // Admission is rechecked by the importer. The archived gate result is not evidence of authority.
  recorded.removeMember("admission");
  check(dump(recorded) == dump(derived),"Current-contract review differs from the verified binding and observations");
  return derived;
}
} // namespace v5
