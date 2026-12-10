#include "reviewed_batch.hpp"
#include "bundle.hpp"
#include "category_discovery.hpp"
#include "family_batch.hpp"
#include "family_semantics.hpp"
#include "database.hpp"
#include "digest_qualification.hpp"
#include "frame_ordinary.hpp"
#include "bulk_qualification.hpp"
#include "boxed_qualification.hpp"
#include "json_program.hpp"
#include "native_file_program.hpp"
#include "upstream_documentation.hpp"
#include "sqlite_projection.hpp"
#include "regular_release.hpp"
#include "migration_reports.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include "typed_reader_import.hpp"
#include <algorithm>
#include <chrono>
#include <iterator>
#include <sys/statvfs.h>
#include <QByteArray>
#include <QTemporaryDir>

namespace v5 {
J current_contract_import_decision(const J &batches, const std::string &selection,
                                   const std::string &scope_pin) {
  auto matches = array();
  J decision;
  for (const auto &batch : batches.getMemberNames()) {
    const auto &record = batches[batch];
    const auto &members = record.isArray() ? record : record["members"];
    for (const auto &member : members) {
      if (member["binding_id"] != selection || !member.isMember("current_contract_import"))
        continue;
      const auto &grant = member["current_contract_import"];
      check(grant.isObject() && grant.size() == 2 && grant["request_sha256"].isString() &&
            (grant["decision"] == "approved" || grant["decision"] == "declined"),
            "Malformed current-contract decision in reviewed import batch: " + batch);
      if (grant["request_sha256"] != scope_pin)
        continue;
      check(decision.isNull() || decision == grant["decision"],
            "Conflicting current-contract decisions for this exact scope");
      decision = grant["decision"];
      matches.append(batch);
    }
  }
  return object({{"status",decision.isNull() ? J("missing") : decision},{"matched_batches",matches},
                 {"registry_section","reviewed_import_batches"}});
}

namespace {
constexpr auto version = "unllm.reviewed-local-batch/1";
constexpr auto selection_version = "unllm.reviewed-local-selection/1";
constexpr auto selection_member = "evidence/reviewed-local-selection.json";
constexpr auto approval_member = "evidence/reviewed-local-approval.json";
constexpr auto definitions = "bundle/providers/contracts.json";
constexpr auto queue_return_version = "unllm.reviewed-family-queue-return/1";
constexpr auto export_authorities_version = "unllm.reviewed-family-export-authorities/1";
constexpr auto conditional_version = "unllm.conditional-family-bindings/1";
constexpr auto conditional_records = "conditional-bindings.json";
constexpr auto composition_version = "unllm.reviewed-sibling-composition/1";
constexpr auto composition_member = "evidence/reviewed-siblings/composition.json";
using Rows = std::vector<Strings>;

J ascii_argument_requirement(const J &input_port) {
  return object({{"argument_index",0},{"input_port",input_port},{"predicate","ascii_byte_records"},
                 {"scope","every_byte_of_every_record"},{"failure","reject_before_consumer"}});
}

Path registry_file() { return v5_root() / "reviewed-local-batches.json"; }
Path export_authorities() { return v5_root() / "reviewed-family-exports.json"; }

struct Batch {
  J baseline, trial, selection, approval, identities, connectors;
  J exact_document;
  J semantic_review;
  std::string selection_pin, registry_pin;
  Files overlay;
  J conditional_members;
  Files conditional_overlay;
  J composition, guarded_receipt;
  J current_import, verified_parent_return;
  J cumulative_import, frame_import, bulk_import, bulk_union;
};
constexpr auto cumulative_record = "evidence/cumulative-digest-import/decision.json";
constexpr auto bulk_union_record = "evidence/bulk-frame-union/review.json";

std::string bulk_successor_record(const std::string &batch_pin) {
  check(batch_pin.size() == 64 && batch_pin.find_first_not_of("0123456789abcdef") == batch_pin.npos,
        "Invalid cumulative bulk batch identity");
  return "evidence/bulk-qualification/" + batch_pin + "/return.json";
}

bool rebuilt(const std::string &path, bool qualified_delta) {
  return path == "contracts.sqlite" || path == "coverage.json" || path == "cross-check.json" ||
         path == qualified_compatibility_coverage ||
         path == "bundle/SHA256SUMS" || path == "bundle/verification.json" ||
         path.starts_with("packs/brickcontracts/") || path.starts_with("facts/") ||
         path.starts_with("deduced/") || category_discovery_member(path) ||
         (qualified_delta && (path.starts_with("packs/qualified-bindings/") || path.starts_with("binding-facts/")));
}

void require_views(const Path &package, const J &manifest) {
  const auto &view = manifest["interfaces"];
  const auto &files = manifest["files"];
  Strings missing;
  for (const auto *path : {qualified_records, "packs/qualified-bindings/tantivy/meta.json",
                          "packs/qualified-categories/tantivy/meta.json"})
    if (!files[path].isString() || !fs::is_regular_file(package / path))
      missing.emplace_back(path);
  check(missing.empty(), "Additive preflight missing inherited qualified views: " + join(missing, ", "));
  check(view["qualified_bindings"] == qualified_binding_interface() &&
            (view["category_coverage"] == qualified_category_interface() ||
             view["category_coverage"] == qualified_category_interface(true)) &&
            view["category_discovery"] == category_discovery_interface(),
        "Additive preflight changed an inherited qualified view");
}

J by_id(const J &rows, const char *key, const J &id) {
  J found;
  for (const auto &row : rows) {
    if (row[key] != id)
      continue;
    check(found.isNull(), "Ambiguous reviewed identifier: " + id.asString());
    found = row;
  }
  return found;
}

void append_row(J &rows, const J &row, const char *key) {
  check(row[key].isString() && by_id(rows, key, row[key]).isNull(),
        "Reviewed member collides with inherited identity: " + row[key].asString());
  rows.append(row);
}

void preserve_evidence(Batch &batch, const Path &trial, const J &paths) {
  check(paths.isArray(), "Invalid reviewed evidence list");
  for (const auto &entry : paths) {
    const auto name = entry.asString();
    check(name.starts_with("evidence/") && batch.trial["files"][name].isString(),
          "Approved evidence is absent from the qualification: " + name);
    check(!batch.baseline["files"].isMember(name) ||
              batch.baseline["files"][name] == batch.trial["files"][name],
          "Approved evidence would replace inherited evidence: " + name);
    batch.overlay[name] = bytes(project_file(trial, name));
  }
}

void preserve_citation(const Batch &batch, const Path &trial, const J &reference,
                       std::map<std::string, J> &fragments) {
  const auto value = reference.asString();
  const auto pos = value.find('#');
  const auto path = value.substr(0, pos);
  check(Path(path).parent_path() == "evidence" && pos != value.npos &&
            batch.trial["files"][path].isString() && !batch.baseline["files"].isMember(path),
        "Invalid reviewed evidence citation: " + value);
  const auto id = value.substr(pos + 1);
  const auto original = load(project_file(trial, path));
  check(original.isMember(id), "Reviewed evidence fragment is absent: " + value);
  fragments[path][id] = original[id];
}

void select_overlay(Batch &batch, const Path &parent, const Path &trial, const J &proved) {
  const auto &wanted = batch.selection["members"];
  const auto &approved = batch.approval["members"];
  auto cards = load(parent / "bundle/catalog.json"), components = load(parent / "bundle/components.json"),
       ops = load(parent / definitions), contracts = load(parent / "contracts.json"),
       ports = load(parent / "semantic-ports.json");
  const auto seed_cards = load(trial / "bundle/catalog.json"), seed_components = load(trial / "bundle/components.json"),
             seed_ops = load(trial / definitions), seed_contracts = load(trial / "contracts.json"),
             seed_ports = load(trial / "semantic-ports.json");
  std::map<std::string, J> fragments;
  J conversions = array();
  std::set<std::string> providers;
  preserve_evidence(batch, trial, batch.approval["common_evidence"]);
  for (const auto &contract : seed_contracts) {
    const auto id = contract["capability_id"].asString();
    if (!wanted.isMember(id))
      continue;
    const auto &rule = approved[id], &source = contract["source"];
    const auto component = contract["provider_id"];
    const auto raw = by_id(seed_ops["providers"], "id", J(id));
    const auto binding = file_binding_identity(raw, trial / "bundle");
    auto identity = binding;
    identity["contract_sha256"] = sha(dump(contract));
    identity["qualification"] = contract["qualification"]["level"];
    check(raw["effect"] == id && raw["brick"] == component &&
              identity["contract_sha256"] == rule["contract_sha256"] &&
              identity["binding_sha256"] == rule["binding_sha256"] &&
              identity["qualification"] == "ordinary-emission-tested" &&
              std::count(proved.begin(), proved.end(), identity) == 1 &&
              source["id"] == rule["source_id"] && source["revision"] == rule["source_revision"] &&
              source["archive_sha256"] == rule["source_archive_sha256"] &&
              source["implementation_sha256"] == identity["header_sha256"],
          "Reviewed source or qualification pins differ: " + id);
    check(providers.insert(component.asString()).second && !ops["outcomes"].isMember(id) &&
              seed_ops["outcomes"][id].isObject(), "Invalid reviewed outcome: " + id);
    append_row(contracts, contract, "provider_id");
    append_row(cards, by_id(seed_cards, "id", component), "id");
    append_row(components, by_id(seed_components, "id", component), "id");
    append_row(ops["providers"], raw, "id");
    ops["outcomes"][id] = seed_ops["outcomes"][id];
    const auto header = "bundle/" + source["header"].asString();
    check(!batch.baseline["files"].isMember(header) &&
              batch.trial["files"][header] == identity["header_sha256"], "Reviewed header differs: " + id);
    batch.overlay[header] = bytes(project_file(trial, header));
    batch.identities.append(identity);
    preserve_evidence(batch, trial, rule["evidence"]);
    preserve_citation(batch, trial, contract["qualification"]["independent"], fragments);
    preserve_citation(batch, trial, contract["qualification"]["integration"], fragments);
    for (const auto &alias : rule["connectors"].getMemberNames()) {
      const auto conversion = by_id(seed_ops["providers"], "id", J(alias));
      auto expected = raw;
      expected["id"] = alias;
      expected.removeMember("effect");
      const auto hash = compact_hash(conversion);
      check(conversion == expected && rule["connectors"][alias] == hash &&
                !batch.connectors.isMember(hash), "Unapproved connector: " + alias);
      batch.connectors[hash] = alias;
      append_row(conversions, conversion, "id");
    }
  }
  check(batch.identities.size() == wanted.size(), "Approved selection is incomplete");
  for (const auto &port : seed_ports) {
    if (!providers.contains(port["provider"].asString()))
      continue;
    ports.append(port);
    for (const auto &reference : port["evidence"])
      preserve_citation(batch, trial, reference, fragments);
  }
  for (const auto &row : conversions)
    append_row(ops["providers"], row, "id");
  auto reviews = load(parent / "bundle/reviews.json");
  reviews["catalog"] = cards;
  for (const auto &[path, value] : std::map<std::string, J>{{"bundle/catalog.json", cards},
           {"bundle/components.json", components}, {definitions, ops}, {"bundle/reviews.json", reviews},
           {"contracts.json", contracts}, {"semantic-ports.json", ports}})
    batch.overlay[path] = dump(value);
  for (const auto &[path, value] : fragments)
    batch.overlay[path] = dump(value);
}

Batch prepare_numeric(const Path &parent, const Path &trial, const std::string &selection_bytes,
                      NumericStageVerifier &verify_numeric) {
  Batch batch;
  batch.selection_pin = sha(selection_bytes);
  batch.selection = parse(selection_bytes);
  const auto registry_bytes = bytes(registry_file());
  batch.registry_pin = sha(registry_bytes);
  const auto registry = parse(registry_bytes);
  const auto &selection = batch.selection;
  check(registry["schema"] == "unllm.reviewed-local-batches/1" &&
            selection.isObject() && selection.size() == 3 && selection["schema"] == selection_version &&
            selection["batch"].isString() && selection["members"].isObject() && !selection["members"].empty(),
        "Invalid reviewed local selection");
  batch.approval = registry["batches"][selection["batch"].asString()];
  check(batch.approval.isObject(), "Unapproved local batch: " + selection["batch"].asString());
  const auto &wanted = selection["members"], &approved = batch.approval["members"];
  for (const auto &id : wanted.getMemberNames()) {
    check(approved.isMember(id), "Unapproved selected member: " + id);
    check(wanted[id].isString() && wanted[id] == approved[id]["contract_sha256"],
          "Selected qualification pin differs from approval: " + id);
    for (const auto &prerequisite : approved[id]["requires"])
      check(wanted.isMember(prerequisite.asString()), "Selected member lacks an approved prerequisite: " + id);
  }
  const auto parent_pin = batch.approval["parent_sha256"].asString();
  const auto trial_pin = batch.approval["qualification_sha256"].asString();
  verify(parent, parent_pin);
  batch.baseline = load(parent / "manifest.json");
  require_views(parent, batch.baseline);
  check(batch.approval["verifier"] == "unllm.numeric-demand-stage/1", "Unsupported reviewed qualification proof");
  const auto proof = verify_numeric(trial, trial_pin);
  check(proof["parent_sha256"] == parent_pin, "Reviewed qualification belongs to another parent");
  batch.trial = load(trial / "manifest.json");
  batch.identities = array();
  batch.connectors = object();
  check(!batch.baseline["files"].isMember(selection_member) && !batch.baseline["files"].isMember(approval_member),
        "Reviewed batch metadata would replace inherited evidence");
  select_overlay(batch, parent, trial, proof["qualified_bindings"]);
  batch.overlay[selection_member] = selection_bytes;
  batch.overlay[approval_member] = dump(batch.approval);
  return batch;
}

J seal_exact_archive(const Path &target, Batch &batch, const J &exact, J manifest) {
  const auto logical = exact["logical_id"].asString();
  write(target / "payload.json",object({{"schema","unllm.staged-binding-qualifications/1"},
      {"catalog_sha256",manifest["catalog_sha256"]},{"contract_file","contract.json"},
      {"qualified_logical_id",logical},{"bindings",array({exact})}}));
  project_binding_records(target);
  verify_binding_records(target,array({exact}));
  manifest["schema"] = "unllm.binding-qualification-stage/1";
  manifest["active_manifest_sha256"] = batch.baseline["baseline_sha256"];
  manifest["binding_id"] = logical;
  manifest["files"] = tree_hashes(target);
  write(target / "manifest.json",manifest);
  const auto archive = "evidence/retained-bindings/" + logical + "/";
  for (const auto &[name,data] : read_tree(target))
    check(!batch.baseline["files"].isMember(archive + name) && batch.overlay.emplace(archive + name,data).second,
          "Repeated exact archive: " + logical);
  return object({{"binding",exact},{"contract",archive + "contract.json"},{"source_registry",archive + "sources.json"},
      {"manifest",archive + "manifest.json"},{"manifest_sha256",digest(target / "manifest.json")}});
}

J sealed_family_archive(const Path &scratch, Batch &batch, const Path &trial, const J &member,
                        const J &contract, const J &source_entry, const std::string &prefix,
                        bool digest_form = false) {
  auto exact = member["binding"];
  const auto logical = exact["logical_id"].asString();
  const auto target = scratch / logical;
  auto normalized = contract;
  const auto registry = object({{"schema","unllm.source-registry/1"},{"sources",array({source_entry})}});
  write(target / "sources.json",registry);
  normalized["source"]["source_registry_sha256"] = digest(target / "sources.json");
  write(target / "contract.json",normalized);
  validate(normalized,load(trial / "contract.schema.json"));
  exact["contract_sha256"] = digest(target / "contract.json");
  exact["qualification"] = normalized["qualification"]["level"];
  const auto header = normalized["source"]["header"].asString();
  save(target / "original" / header,bytes(project_file(trial,"bundle/" + header)));

  // Retain the original receipts and their claim paths. The detached wrapper
  // uses the same bytes at the three conventional verifier locations.
  for (const auto &name : batch.trial["files"].getMemberNames())
    if (name.starts_with(prefix + "/"))
      save(target / name,bytes(project_file(trial,name)));
  for (const auto *name : {"standalone.json","integration.json"})
    save(target / name,bytes(target / prefix / name));
  save(target / "spec.json",bytes(target / prefix / "cases.json"));
  const auto standalone = load(target / "standalone.json");
  const auto integration = load(target / "integration.json");
  const auto &arms = integration["arms"];
  const auto tested = load(target / prefix / "tested-programs.json");
  J programs;
  if (digest_form) {
    verify_digest_ordinary_member(trial / prefix,load(trial / prefix / "result.json"),
                                  load(trial / "evidence/family-batch/grant.json"));
    programs = object({{"direct",standalone["program_sha256"]},{"staged/program",tested["ordinary"]}});
  } else {
    check(tested["checked_outputs"]["standalone.json"] == digest(target / "standalone.json") &&
        tested["checked_outputs"]["integration.json"] == digest(target / "integration.json") &&
        tested["program_sha256"]["direct"] == standalone["binary_sha256"] &&
        tested["program_sha256"]["staged/program"] == arms["staged"]["binary_sha256"] &&
        arms["baseline"]["plans"] == 0 && arms["removed"]["plans"] == 0 && arms["staged"]["plans"] == 1 &&
        standalone["observations"].size() == load(target / "spec.json").size() &&
        standalone["observations"].size() == arms["staged"]["observations"].size(),
          "Saved direct or ordinary qualification was not established through the scored worker");
    programs = tested["program_sha256"];
  }
  write(target / "environment.json",object({{"standalone",standalone["build"]},
      {"emitted",arms["staged"]["build"]},{"returned_manifest_sha256",batch.approval["qualification_sha256"]}}));
  write(target / "tested-programs.json",object({{"verdict","passed"},
      {"programs_sha256",programs},{"standalone_sha256",digest(target / "standalone.json")},
      {"integration_sha256",digest(target / "integration.json")},{"spec_sha256",digest(target / "spec.json")},
      {"environment_sha256",digest(target / "environment.json")}}));
  return seal_exact_archive(target,batch,exact,object({{"catalog_sha256",batch.approval["parent_sha256"]},
      {"source_stage_sha256",batch.approval["qualification_sha256"]},
      {"scope","Reviewed structural exact binding from sealed family observations"}}));
}

struct FamilyReturnProof {
  J scored;
  std::string receipt_pin, authority_pin, return_name;
  bool semantic;
  bool conditional = false;
};

void record_conditional_member(Batch &batch, const Path &trial, const J &member,
                               const J &contract, const J &facts, const J &raw,
                               const J &component, const J &card, const J &approved_source,
                               const J &result, const std::string &prefix) {
  const auto identity = file_binding_identity(raw,trial / "bundle");
  const auto &source = result["source"], &decl = result["declaration"];
  const auto &key = identity["key"], &interface = contract["interface"];
  const auto &original = contract["source"], &restriction = facts["input_restriction"];
  const auto id = key["binding_id"].asString(), logical = identity["logical_id"].asString();
  const auto header = original["header"].asString();
  check(identity == member["binding"] && member["contract_sha256"] == sha(dump(contract)) &&
        raw["effect"] == id && raw["args"] == array() && raw["call"] == interface["callable"] &&
        key["from"] == "strings" && key["to"] == "strings" && interface["parameters"] == object() &&
        interface["structural_input"] == key["from"] && interface["structural_output"] == key["to"] &&
        contract["claims"]["postconditions"]["status"] == "observed" &&
        component["id"] == key["component_id"] && card["id"] == key["component_id"] &&
        component["operation"] == id && component["header"] == raw["header"] &&
        component["source"] == header && component["packages"].isArray() &&
        identity["header_sha256"] == original["implementation_sha256"] &&
        digest(project_file(trial,prefix + "/adapter.hpp")) == identity["header_sha256"].asString(),
        "Restricted contract or component differs from the measured callable");
  check(restriction["domain"] == "ascii_byte_records" && restriction["discharge_required"] == true &&
        restriction["invalid_input_behavior"] == "unobserved_in_the_frozen_case_set",
        "Unsupported conditional input proof");
  check(source["runtime_state"] == "matched" && source["id"] == original["id"] &&
        source["sha256"] == original["archive_sha256"] && source["version"] == original["revision"],
        "Missing restricted source identity");
  for (const auto &name : approved_source.getMemberNames())
    check(source[name] == approved_source[name],"Restricted source grant differs: " + name);
  check(!approved_source.isNull() && original["source_registry_sha256"] ==
        batch.trial["files"]["evidence/family-batch/grant.json"] &&
        source["member_sha256"][decl["member"].asString()] == decl["header_sha256"],
        "Restricted declaration or source registry differs");
  const auto direct = load(project_file(trial,prefix + "/standalone.json"));
  const auto ordinary = load(project_file(trial,prefix + "/integration.json"))["arms"]["staged"];
  const auto tested = load(project_file(trial,prefix + "/tested-programs.json"));
  check(tested["program_sha256"]["direct"] == direct["binary_sha256"] &&
        tested["program_sha256"]["staged/program"] == ordinary["binary_sha256"] &&
        tested["checked_outputs"]["standalone.json"] == facts["witness_sha256"]["standalone.json"] &&
        tested["checked_outputs"]["integration.json"] == facts["witness_sha256"]["integration.json"],
        "Restricted program identity crossed the measured observations");
  const auto declaration_path = decl["member"].asString();
  for (const auto &build : {direct["build"],ordinary["build"]}) {
    check(build["compiler_sha256"].isString() &&
          build["system_headers"]["/" + declaration_path] == decl["header_sha256"],
          "Restricted declaration is outside the measured build");
    for (const auto &runtime : source["runtime"]) {
      const auto path = runtime.asString(), pin = source["member_sha256"][path].asString();
      const auto &libraries = build["resolved_libraries"];
      check(!pin.empty() && std::any_of(libraries.begin(),libraries.end(),[&](const J &library) {
        return library["path"] == "/" + path && library["sha256"] == pin;
      }),"Restricted runtime is outside the measured build: " + path);
    }
  }
  const auto archive = "conditional/" + logical + "/";
  const auto contract_path = archive + "contract.json";
  batch.conditional_overlay.emplace(contract_path,dump(contract));
  batch.conditional_overlay.emplace(archive + header,bytes(project_file(trial,"bundle/" + header)));
  auto witnesses = object();
  for (const auto &name : facts["witness_sha256"].getMemberNames())
    witnesses[prefix + "/" + name] = facts["witness_sha256"][name];
  auto closure = object();
  for (const auto &path : batch.trial["files"].getMemberNames())
    if (path.starts_with(prefix + "/") && !witnesses.isMember(path)) {
      const auto detached = archive + path.substr(prefix.size()+1);
      batch.conditional_overlay.emplace(detached,bytes(project_file(trial,path)));
      closure[detached] = batch.trial["files"][path];
    }
  batch.conditional_members.append(object({{"disposition","requires_argument_proof"},{"key",key},
      {"logical_id",logical},{"binding",raw},{"binding_sha256",identity["binding_sha256"]},
      {"implementation",object({{"path",archive + header},{"sha256",identity["header_sha256"]}})},
      {"contract",contract_path},{"producer_contract_sha256",member["contract_sha256"]},
      {"component",component},{"card",card},{"source",source},{"declaration",decl},{"closure",closure},
      {"abi",object({{"call",identity["call"]},{"argument_count",1},{"input_port",key["from"]},
          {"output_port",key["to"]},{"parameter_cpp_type","const std::vector<std::string>&"},
          {"return_cpp_type","std::vector<std::string>"},{"compiler_sha256",direct["build"]["compiler_sha256"]},
          {"direct_build_sha256",sha(dump(direct["build"]))},{"ordinary_build_sha256",sha(dump(ordinary["build"]))},
          {"program_sha256",tested["program_sha256"]}})},
      {"input",facts["input"]},{"output",facts["output"]},{"output_role_definition",facts["output_role_definition"]},
      {"observation_scope",facts["observation_scope"]},{"restriction",restriction},{"witnesses",witnesses},
      {"required_argument_proof",ascii_argument_requirement(key["from"])},
      {"additional_limits","The ASCII predicate proves only byte range. Length and allocation bounds, framing, destination effects and any narrower domain need separate evidence."}}));
}

Batch prepare_family_return(const Path &parent, const Path &trial, const FamilyReturnProof &approval) {
  const auto &[scored,receipt_pin,pin,return_name,semantic,conditional] = approval;
  const auto parent_pin = scored["parent_sha256"].asString();
  const auto trial_pin = scored["stage"]["manifest_sha256"].asString();
  const auto proof = verify_scoped_family_stage(trial,trial_pin,parent_pin);
  verify(parent,parent_pin);
  check(scored["stage"]["verified_capabilities"] == proof,
        "Returned family stage differs from the sealed scored receipt");
  Batch batch;
  batch.baseline = load(parent / "manifest.json");
  batch.trial = load(trial / "manifest.json");
  require_views(parent,batch.baseline);
  const auto review = load(trial / "evidence/family-batch/qualification.json");
  const auto frozen = load(trial / "evidence/family-batch/grant.json");
  check(review["members"] == scored["stage"]["members"] && review["parent_sha256"] == parent_pin,
        "Family stage members differ from the exhaustion receipt");
  batch.selection = object({{"schema",selection_version},{"batch",return_name},{"members",object()}});
  batch.approval = object({{"verifier",family_stage_interface},{"authority_sha256",pin},
      {"scored_receipt_sha256",receipt_pin},{"parent_sha256",parent_pin},{"qualification_sha256",trial_pin},
      {"scope","Structural exact-effect admission of tested broad-domain providers only. Semantic lookup needs independently supported role, unit and domain facts."},
      {"members",object()},{"pending",object()}});
  batch.identities = array();
  batch.connectors = object();
  batch.exact_document = load(parent / qualified_records);
  auto registry = load(parent / qualified_registry);
  const auto old_raw = load(parent / definitions);
  const auto trial_raw = load(trial / definitions);
  const auto trial_contracts = load(trial / "contracts.json");
  const auto source_ports = load(trial / "semantic-ports.json");
  auto compatibility_contracts = load(parent / "contracts.json");
  auto compatibility_ports = load(parent / "semantic-ports.json");
  auto vocabulary = load(parent / "semantic-vocabulary.json");
  const auto digest_batch = !frozen["digest_ordinary"].isNull();
  if (digest_batch) {
    check(semantic && !conditional && frozen["digest_ordinary"]["approval_sha256"] == pin,
          "Bounded digest import requires its exact scoped authority");
    auto paths = array({"evidence/family-batch/grant.json"});
    for (const auto &name : frozen["digest_ordinary"]["capsule"].getMemberNames())
      paths.append("evidence/family-batch/digest-capsule/" + name);
    preserve_evidence(batch,trial,paths);
  }
  if (semantic) {
    batch.semantic_review = object({{"schema",family_semantics_version}});
    batch.approval["scope"] = "Exact and semantic selection of evidence-reviewed sequence positions. Restricted transforms need input refinement discharge.";
    if (digest_batch)
      batch.approval["scope"] = "Exact bounded record-map selection only with the consumer's argument-zero byte-limit discharge.";
  }
  auto cards = load(parent / "bundle/catalog.json"), components = load(parent / "bundle/components.json"), ops = old_raw;
  const auto trial_cards = load(trial / "bundle/catalog.json"), trial_components = load(trial / "bundle/components.json");
  const auto scratch_path = runs / "v5-family-exact-evidence-XXXXXX";
  check_corpus(scratch_path);
  QTemporaryDir scratch(QString::fromStdString(scratch_path.string()));
  check(scratch.isValid(),"Expected a private exact qualification scratch directory");
  for (const auto &member : review["members"]) {
    const auto id = member["capability"].asString(), prefix = "evidence/family-batch/" + id;
    const auto &key = member["binding"]["key"];
    const auto c = by_id(trial_contracts,"capability_id",id);
    const auto result = load(project_file(trial,prefix + "/result.json"));
    const auto &form = result["declaration"]["form"];
    J facts;
    if (semantic) {
      facts = derive_family_semantics(project_file(trial,prefix));
      for (const auto &name : facts["witness_sha256"].getMemberNames()) {
        const auto path = prefix + "/" + name;
        check(batch.trial["files"][path] == facts["witness_sha256"][name],
              "Witness is outside the scored manifest");
        batch.overlay[path] = bytes(project_file(trial,path));
      }
    }
    if (form == "bytearray-transform") {
      check(c["claims"]["preconditions"]["status"] == "declared" &&
            c["claims"]["preconditions"]["detail"] == "Uses ASCII bytes within each record.",
            "Unsupported form of restricted record precondition");
      batch.approval["pending"][id] = object({{"status","unsupported_exact_input_domain"},
          {"binding",key},{"contract_sha256",member["contract_sha256"]},
          {"detail","Adapter requires ASCII byte records. The exact-row consumer checks structural ports and observed properties without discharging an ASCII input refinement."}});
      if (semantic)
        batch.semantic_review[id] = object({{"disposition","pending_input_refinement"},
            {"key",key},{"producer_contract_sha256",member["contract_sha256"]},{"facts",facts}});
      if (conditional)
        record_conditional_member(batch,trial,member,c,facts,by_id(trial_raw["providers"],"id",id),
                                  by_id(trial_components,"id",key["component_id"]),
                                  by_id(trial_cards,"id",key["component_id"]),
                                  by_id(frozen["packages"],"id",c["source"]["id"]),result,prefix);
      continue;
    }
    const bool digest_form = digest_batch && form == digest_ordinary_form;
    check((digest_form && key["from"] == "strings" && key["to"] == "strings") ||
          (form == "two-iterator-position" && key["from"] == "strings" && key["to"] == "integers" &&
           c["claims"]["preconditions"]["detail"] == "Uses a finite ordered sequence of stored byte strings."),
          "No reviewed broad-domain exact-binding profile for the returned declaration");
    const auto raw = by_id(trial_raw["providers"],"id",id);
    const auto component = key["component_id"];
    check(raw["effect"] == id && raw["args"] == array() && raw["brick"] == component &&
          file_binding_identity(raw,trial / "bundle") == member["binding"] &&
          member["contract_sha256"] == sha(dump(c)) &&
          c["interface"]["parameters"] == object() && c["claims"]["postconditions"]["status"] == "observed",
          "Family return contract, claim or raw binding differs");
    for (const auto direction : {"input","output"}) {
      const auto row = [&](const J &port) {
        return port["provider"] == component && port["binding"] == id && port["direction"] == direction &&
            port["contract_hash"] == member["contract_sha256"] && port["role_status"] == "unknown" &&
            port["unit_status"] == "unknown" && port["cardinality_status"] == "unknown";
      };
      check(std::count_if(source_ports.begin(),source_ports.end(),row) == 1,
            "Expected unknown semantic fields on the exact-effect-only route");
    }
    const auto &original = c["source"];
    const auto authorized = by_id(frozen["packages"],"id",original["id"]);
    check(authorized["sha256"] == original["archive_sha256"] && authorized["version"] == original["revision"] &&
          original["source_registry_sha256"] == batch.trial["files"]["evidence/family-batch/grant.json"],
          "Scored source identity differs from the frozen grant");
    const auto source = object({{"id",authorized["id"]},{"sha256",authorized["sha256"]},
        {"revision",authorized["version"]},{"approved_source",authorized},{"authority_sha256",pin}});
    const auto prior = by_id(registry["sources"],"id",source["id"]);
    if (prior.isNull())
      registry["sources"].append(source);
    else
      check(prior == source,"The exact return would revise an inherited source approval");
    const auto entry = sealed_family_archive(scratch.path().toStdString(),batch,trial,member,c,source,prefix,digest_form);
    const auto &identity = entry["binding"];
    batch.exact_document["records"].append(entry);
    batch.identities.append(identity);
    batch.selection["members"][id] = identity["contract_sha256"];
    batch.approval["members"][id] = object({{"binding",identity},{"qualification_manifest_sha256",entry["manifest_sha256"]},
        {"producer_contract_sha256",member["contract_sha256"]},{"semantic_route","exact-effect only; general role and unit selection pending"}});
    if (semantic) {
      const auto normalized = parse(batch.overlay.at(entry["contract"].asString()));
      extend_family_vocabulary(vocabulary,facts);
      append_row(compatibility_contracts,normalized,"provider_id");
      for (const auto &port : family_semantic_ports(normalized,raw,facts))
        compatibility_ports.append(port);
      check(batch.overlay.at(entry["contract"].asString()) == dump(normalized) &&
            identity["contract_sha256"] == sha(dump(normalized)),
            "Exact and semantic views would disagree on canonical contract");
      batch.semantic_review[id] = object({{"disposition","selectable"},{"binding",raw},
          {"contract_sha256",identity["contract_sha256"]},{"producer_contract_sha256",member["contract_sha256"]},{"facts",facts}});
      batch.approval["members"][id]["semantic_route"] = "reviewed semantic ports and exact effect";
    }
    append_row(ops["providers"],raw,"id");
    check(ops["outcomes"][id].isNull(),"Returned effect would revise an inherited outcome");
    ops["outcomes"][id] = trial_raw["outcomes"][id];
    append_row(cards,by_id(trial_cards,"id",component),"id");
    auto executable_component = by_id(trial_components,"id",component);
    if (digest_form)
      executable_component["packages"] = array({"libcrypto"});
    append_row(components,executable_component,"id");
    const auto header = "bundle/" + c["source"]["header"].asString();
    check(!batch.baseline["files"].isMember(header),"Returned archive would replace an inherited header");
    batch.overlay[header] = bytes(project_file(trial,header));
  }
  check(!batch.identities.empty() && batch.identities.size() + batch.approval["pending"].size() == proof.size(),
        "Reviewed family return did not account for the complete scored membership");
  auto reviews = load(parent / "bundle/reviews.json");
  reviews["catalog"] = cards;
  if (semantic) {
    batch.overlay["contracts.json"] = dump(compatibility_contracts);
    batch.overlay["semantic-ports.json"] = dump(compatibility_ports);
    batch.overlay["semantic-vocabulary.json"] = dump(vocabulary);
    batch.overlay[reviewed_family_semantics] = dump(batch.semantic_review);
    batch.approval["semantic_evidence_sha256"] = sha(batch.overlay.at(reviewed_family_semantics));
  }
  const auto registry_file = "evidence/reviewed-local-family-registry.json";
  auto review_registry = object({{"schema","unllm.reviewed-local-batches/1"},
      {"batches",object({{return_name,batch.approval}})}});
  batch.registry_pin = sha(dump(review_registry));
  batch.selection_pin = sha(dump(batch.selection));
  for (const auto &[name,value] : std::map<std::string,J>{{"bundle/catalog.json",cards},{"bundle/components.json",components},
      {definitions,ops},{"bundle/reviews.json",reviews},{qualified_registry,registry},
      {qualified_records,batch.exact_document},{registry_file,review_registry},
      {selection_member,batch.selection},{approval_member,batch.approval}})
    batch.overlay[name] = dump(value);
  return batch;
}

J expected_manifest(const Batch &batch, const std::string &bundle_pin, bool historical,
                    bool historical_coverage = false) {
  auto manifest = batch.baseline;
  manifest.removeMember("files");
  manifest["bundle_sha256"] = bundle_pin;
  manifest["status"] = "local additive staged review";
  auto &views = manifest["interfaces"];
  views["category_coverage"] = qualified_category_interface(historical_coverage);
  if (batch.overlay.contains("boxed-formulas.json"))
    views["boxed_formulas"]=object({{"version","unllm.boxed-formula-bindings/1"},{"records","boxed-formulas.json"}});
  if (batch.overlay.contains("standard-programs.json"))
    views["standard_programs"]=object({{"version","unllm.standard-program-bindings/1"},{"records","standard-programs.json"}});
  if (!batch.current_import.isNull()) {
    views["current_contract_import"] = object({{"version",batch.current_import["schema"]},
        {"parent_sha256",batch.current_import["requested_scope"]["parent_sha256"]},
        {"request_sha256",batch.selection_pin},{"record",current_import_record}});
  } else if (!batch.bulk_union.isNull()) {
    views[bulk_union_view] = object({{"version","unllm.bulk-frame-union/1"},{"record",bulk_union_record},
        {"proposal_sha256",batch.selection_pin},{"base_sha256",batch.approval["parent_sha256"]}});
  } else if (!batch.bulk_import.isNull()) {
    const bool successor = views.isMember(bulk_union_view) || views.isMember(bulk_successor_view);
    const auto record = successor ? bulk_successor_record(batch.selection_pin) : std::string(bulk_record);
    views[successor ? bulk_successor_view : bulk_view] = object({{"version","unllm.bulk-qualification-catalog/1"},{"record",record},
        {"parent_sha256",batch.approval["parent_sha256"]},{"batch_sha256",batch.selection_pin}});
  } else if (!batch.frame_import.isNull()) {
    views[frame_view] = object({{"version",frame_profile},{"record",frame_record},
        {"parent_sha256",batch.approval["parent_sha256"]},{"decision_sha256",batch.selection_pin}});
  } else if (!batch.cumulative_import.isNull()) {
    views["cumulative_digest_import"] = object({{"version","unllm.cumulative-digest-import/1"},
        {"record",cumulative_record},{"decision_sha256",batch.selection_pin},
        {"parent_sha256",batch.approval["parent_sha256"]},{"source_sha256",batch.approval["qualification_sha256"]},
        {"queue",batch.approval["queue"]}});
  } else if (historical) {
    views["numeric_demand"] = batch.trial["interfaces"]["numeric_demand"];
    views["numeric_demand_additive"] = object({{"version", "unllm.numeric-demand-additive/1"},
        {"parent_sha256", batch.approval["parent_sha256"]},
        {"qualification_trial_sha256", batch.approval["qualification_sha256"]}});
  } else {
    views["reviewed_local_batch"] = object({{"version", version},
        {"approval_registry_sha256", batch.registry_pin}, {"selection_sha256", batch.selection_pin},
        {"parent_sha256", batch.approval["parent_sha256"]}, {"qualification_sha256", batch.approval["qualification_sha256"]}});
  }
  if (!batch.semantic_review.isNull())
    views["family_semantic_observations"] = object({{"version",family_semantics_version},
        {"evidence",reviewed_family_semantics},{"ports","semantic-ports.json"}});
  return manifest;
}

// These metadata fields are generated by the native format indexer from the
// actual types, outcomes and binding rows, which are compared separately.
J registration(J value) {
  for (const auto *field : {"base_outcomes", "entry_outcomes", "format_terms"})
    value.removeMember(field);
  return value;
}

Rows additive_rows(Database &before, Database &after, const std::string &query) {
  auto old_rows = before.query(query), new_rows = after.query(query);
  std::sort(old_rows.begin(), old_rows.end());
  std::sort(new_rows.begin(), new_rows.end());
  check(std::includes(new_rows.begin(), new_rows.end(), old_rows.begin(), old_rows.end()),
        "Reviewed batch dropped or changed inherited rows: " + query);
  Rows delta;
  std::set_difference(new_rows.begin(), new_rows.end(), old_rows.begin(), old_rows.end(), std::back_inserter(delta));
  return delta;
}

J excluded(const Path &package, Database &db) {
  std::set<std::string> admitted;
  for (const auto &row : db.query("SELECT binding_sha256 FROM binding_category"))
    admitted.insert(row[0]);
  const auto raw = load(package / definitions)["providers"];
  auto ids = object();
  for (const auto &row : raw) {
    const auto pin = compact_hash(row);
    if (!admitted.contains(pin))
      ids[pin] = row["id"];
  }
  check(ids.size() + admitted.size() == raw.size(), "Excluded and qualified raw rows do not reconcile");
  return ids;
}

J memberships(const Path &parent, const Path &package, const Batch &batch) {
  Database before(parent / "contracts.sqlite", true), after(package / "contracts.sqlite", true);
  const auto has_exact = !batch.exact_document.isNull();
  const auto has_new_compatibility = !has_exact || (!batch.semantic_review.isNull() && batch.current_import.isNull());
  Rows expected, expected_exact;
  for (const auto &row : batch.identities) {
    const auto &key = row["key"];
    if (has_exact)
      expected_exact.push_back({row["logical_id"].asString(),key["component_id"].asString(),key["binding_id"].asString(),
          key["from"].asString(),key["to"].asString(),row["binding_sha256"].asString(),row["effect"].asString(),
          row["call"].asString(),row["header"].asString(),row["header_sha256"].asString(),
          row["contract_sha256"].asString(),row["qualification"].asString()});
    if (has_new_compatibility)
      expected.push_back({row["effect"].asString(),key["component_id"].asString(),row["contract_sha256"].asString()});
  }
  std::sort(expected.begin(), expected.end());
  std::sort(expected_exact.begin(),expected_exact.end());
  check(additive_rows(before, after, "SELECT capability,provider,contract_hash FROM provider") == expected &&
            additive_rows(before, after, "SELECT * FROM binding") == expected_exact &&
            additive_rows(before, after, "SELECT * FROM category_class_identity").empty() &&
            additive_rows(before, after, "SELECT * FROM category_class_membership").empty(),
        "Unexpected reviewed binding or class delta");
  const auto additions = additive_rows(before, after,
      "SELECT m.category,m.view,b.binding_id,m.logical_id,m.binding_sha256,m.contract_sha256 "
      "FROM category_membership m JOIN binding_category b USING(view,logical_id)");
  J changes = array();
  for (const auto &row : additions) {
    check(((has_exact && row[1] == "opt-in") || (has_new_compatibility && row[1] == "compatibility")) &&
          batch.selection["members"][row[2]] == row[5],
          "Membership exposes an unselected binding");
    changes.append(object({{"category", row[0]}, {"view", row[1]}, {"binding", row[2]},
        {"logical_id", row[3]}, {"binding_sha256", row[4]}, {"contract_sha256", row[5]}}));
  }
  const auto previous = excluded(parent, before), current = excluded(package, after);
  auto expected_exclusions = previous;
  for (const auto &pin : batch.connectors.getMemberNames())
    expected_exclusions[pin] = batch.connectors[pin];
  check(current == expected_exclusions, "Reviewed batch changed inherited exclusions");
  const auto measure = [](Database &db, const J &coverage, const J &exclusions) {
    auto counts = coverage["exact_binding_scope"];
    for (const auto *relation : {"category_membership", "category_class_membership"})
      counts[relation] = Json::UInt64(std::stoull(db.query(std::string("SELECT count(*) FROM ") + relation)[0][0]));
    counts["excluded_raw_rows"] = exclusions.size();
    return counts;
  };
  return object({{"before", measure(before, load(parent / "coverage.json"), previous)},
      {"after", measure(after, load(package / "coverage.json"), current)},
      {"row_memberships_added", changes}, {"inherited_exclusions", previous},
      {"new_uncounted_connectors", batch.connectors}});
}

J readback(const Path &parent, const Path &package, const std::string &pin, Batch batch,
           NumericStageVerifier *historical_verifier = nullptr) {
  const bool historical = historical_verifier != nullptr;
  check(digest(package / "manifest.json") == pin, "Reviewed batch manifest pin differs");
  auto manifest = load(package / "manifest.json");
  require_views(package, manifest);
  const auto category = manifest["interfaces"]["category_coverage"];
  const bool historical_coverage = historical && category == qualified_category_interface(true);
  check(historical_coverage || category == qualified_category_interface(),
        "Reviewed batch requires current compatibility coverage");
  const auto files = manifest["files"];
  manifest.removeMember("files");
  auto actual = tree_hashes(package);
  actual.removeMember("manifest.json");
  const auto bundle_pin = digest(package / "bundle/SHA256SUMS");
  check(actual == files && manifest == expected_manifest(batch, bundle_pin, historical, historical_coverage),
        "Reviewed batch inventory or inherited release metadata differs");
  if (historical) {
    batch.overlay.erase(selection_member);
    batch.overlay.erase(approval_member);
  }
  const auto &inherited = batch.baseline["files"];
  const bool rebuilt_exact = !batch.exact_document.isNull();
  for (const auto &path : inherited.getMemberNames())
    if (!batch.overlay.contains(path) && !rebuilt(path,rebuilt_exact))
      check(files[path] == inherited[path], "Changed inherited package member: " + path);
  for (const auto &[path, data] : batch.overlay)
    if (path == definitions)
      check(registration(load(package / path)) == registration(parse(data)), "Unselected or changed raw registration");
    else
      check(files[path] == sha(data), "Reviewed batch member differs: " + path);
  for (const auto &path : files.getMemberNames())
    check(inherited.isMember(path) || batch.overlay.contains(path) || rebuilt(path,rebuilt_exact),
          "Unrelated package member: " + path);
  run({"sha256sum", "--quiet", "--strict", "--check", "SHA256SUMS"}, {.cwd = package / "bundle"});

  const auto entries = load(package / qualified_records)["records"];
  auto exact = array();
  for (const auto &entry : entries)
    exact.append(entry["binding"]);
  verify_exact_binding_table(package / "contracts.sqlite", exact);
  Database db(package / "contracts.sqlite", true);
  verify_semantic_index(db, load(package / "semantic-ports.json"));
  if (!batch.current_import.isNull()) {
    const auto &entry = batch.current_import["exact_entry"];
    const auto &binding = entry["binding"];
    const auto id = binding["key"]["binding_id"].asString();
    const auto contract = load(project_file(package,entry["contract"].asString()));
    auto selected = array();
    for (const auto &port : load(package / "semantic-ports.json"))
      if (port["binding"] == id && port["contract_hash"] == binding["contract_sha256"])
        selected.append(port);
    // The composed parent was authenticated with the original verifier for
    // each sibling, including the numeric-specific role and unit witnesses.
    // Preserve those rows verbatim and validate the newly observed ports here.
    check_semantic_ports(package,selected,array({contract}),load(package / definitions)["providers"]);
  } else if (!batch.cumulative_import.isNull() || !batch.frame_import.isNull() || !batch.bulk_import.isNull() ||
             !batch.bulk_union.isNull()) {
    const auto identities = batch.selection["members"];
    auto ports = array(), contracts = array();
    for (const auto &row : load(package / "contracts.json"))
      if (identities[row["capability_id"].asString()] == sha(dump(row)))
        contracts.append(row);
    for (const auto &row : load(package / "semantic-ports.json"))
      if (identities[row["binding"].asString()] == row["contract_hash"])
        ports.append(row);
    check(contracts.size() == batch.identities.size(),"Cumulative semantic contracts are incomplete");
    check_semantic_ports(package,ports,contracts,load(package / definitions)["providers"]);
  } else if (!batch.semantic_review.isNull())
    check_semantic_ports(package,load(package / "semantic-ports.json"),load(package / "contracts.json"),
                         load(package / definitions)["providers"]);
  verify_qualified_categories(package, load(parent / qualified_parent), entries,
                              category, category_discovery_interface());
  auto membership_proof = memberships(parent, package, batch);
  if (!batch.composition.isNull() || !batch.current_import.isNull()) {
    const auto contingent = load(package / conditional_records);
    const auto &restricted = contingent["members"];
    const auto ordinary = load(package / definitions)["providers"];
    const auto sql = db.query("SELECT binding_id FROM binding_category ORDER BY binding_id");
    auto conditional_ids = array();
    for (const auto &member : restricted) {
      const auto &key = member["key"];
      const auto id = key["binding_id"].asString();
      check(member["disposition"] == "requires_argument_proof" &&
                member["required_argument_proof"] == ascii_argument_requirement(key["from"]) &&
                by_id(ordinary,"id",id).isNull() && by_id(ordinary,"brick",key["component_id"]).isNull() &&
                std::find(sql.begin(),sql.end(),Strings{id}) == sql.end(),
            "Conditional sibling became ordinary or changed its argument proof: " + id);
      conditional_ids.append(id);
    }
    if (!batch.current_import.isNull()) {
      check(membership_proof["before"]["distinct_row_capabilities"] == membership_proof["after"]["distinct_row_capabilities"] &&
            membership_proof["before"]["compatibility_row_bindings"] == membership_proof["after"]["compatibility_row_bindings"],
            "Retained import changed distinct or compatibility counts");
      return object({{"schema","unllm.current-contract-import-result/1"},{"status","verified"},
          {"manifest_sha256",pin},{"record_sha256",files[current_import_record]},
          {"request_sha256",batch.selection_pin},{"members",batch.identities},
          {"memberships",membership_proof},{"conditional_binding_ids",conditional_ids},
          {"conditional_return",composed_conditional_transfer_disposition(parent,
              batch.current_import["requested_scope"]["parent_sha256"].asString(),package,pin,batch.verified_parent_return)},
          {"semantic_ports_sha256",files["semantic-ports.json"]},{"new_distinct_capabilities",0}});
    }
    auto result = batch.guarded_receipt;
    result["manifest_sha256"] = pin;
    result["composition"] = batch.composition;
    result["composition_sha256"] = files[composition_member];
    result["numeric_members"] = batch.identities;
    result["numeric_memberships"] = membership_proof;
    result["conditional_binding_ids"] = conditional_ids;
    return result;
  }
  if (historical) {
    membership_proof["new_uncounted_connector"] = membership_proof["new_uncounted_connectors"];
    membership_proof.removeMember("new_uncounted_connectors");
    return object({{"schema", "unllm.numeric-demand-additive/1"}, {"manifest_sha256", pin},
        {"parent_sha256", batch.approval["parent_sha256"]},
        {"qualification_trial_sha256", batch.approval["qualification_sha256"]},
        {"demand", historical_verifier(package, pin)}, {"memberships", membership_proof}});
  }
  auto receipt = object({{"schema", version}, {"manifest_sha256", pin}, {"selection_sha256", batch.selection_pin},
      {"parent_sha256", batch.approval["parent_sha256"]}, {"qualification_sha256", batch.approval["qualification_sha256"]},
      {"members", batch.identities}, {"memberships", membership_proof}});
  if (rebuilt_exact) {
    receipt["authority_sha256"] = batch.approval["authority_sha256"];
    receipt["pending"] = batch.approval["pending"];
    receipt["admission_scope"] = batch.approval["scope"];
  }
  if (!batch.semantic_review.isNull()) {
    receipt["semantic_evidence_sha256"] = batch.approval["semantic_evidence_sha256"];
    receipt["semantic_vocabulary_sha256"] = files["semantic-vocabulary.json"];
    receipt["semantic_ports_sha256"] = files["semantic-ports.json"];
  }
  return receipt;
}

std::string selection_input(const Path &file, const std::string &pin) {
  const auto input = bytes(file);
  check(sha(input) == pin, "Reviewed selection pin differs");
  return input;
}

Path stage_in(const Path &parent, const Batch &batch, const Path &work,
              NumericStageVerifier *historical_verifier = nullptr) {
  const bool historical = historical_verifier != nullptr;
  const auto package = work / ".package";
  const auto start = std::chrono::steady_clock::now();
  try {
    fs::copy(parent, package, fs::copy_options::recursive);
    for (const auto &[path, data] : batch.overlay)
      if (!historical || (path != selection_member && path != approval_member))
        save(package / path, data);
    auto bundle_pin = batch.baseline["bundle_sha256"].asString();
    if (batch.current_import.isNull()) {
      run({main_repo / "build/native/brick-index-formats", package / definitions});
      write(package / definitions, load(package / definitions));
      auto bundle = read_tree(package / "bundle");
      bundle_pin = seal(bundle);
      for (const auto *path : {"SHA256SUMS", "verification.json"})
        save(package / "bundle" / path, bundle.at(path));
    }
    if (batch.exact_document.isNull())
      rebuild_additive_projections(package,work / "tantivy-query");
    else {
      rebuild_review_projections(package,work / "tantivy-query");
      const auto discovery = category_discovery_interface(), exact = qualified_binding_interface();
      for (const auto &view : {discovery,exact})
        for (const auto *field : {"lexical_pack","facts","rules"})
          fs::remove_all(package / view[field].asString());
      build_qualified_projections(package,work,batch.exact_document);
    }

    auto manifest = expected_manifest(batch, bundle_pin, historical);
    fs::remove(package / "manifest.json");
    manifest["files"] = tree_hashes(package);
    write(package / "manifest.json", manifest);
    const auto pin = digest(package / "manifest.json");
    auto receipt = readback(parent, package, pin, batch, historical_verifier);
    receipt["live_compatibility_review"] = review_projected_contracts(package, work);
    receipt["live_qualified_review"] = review_qualified_projections(package, work);
    receipt["provider_edits"] = 0;
    receipt["oracle_edits"] = 0;
    receipt["new_qualifications_this_run"] = 0;
    receipt["production_activation"] = false;
    receipt["local_stage_seconds"] =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (!batch.current_import.isNull()) {
      check(digest(parent / "manifest.json") == batch.current_import["requested_scope"]["parent_sha256"].asString() &&
            digest(batch.current_import["authority"]["registry"]["path"].asString()) ==
                batch.current_import["authority"]["registry"]["sha256"].asString(),
            "Retained import parent or authority changed before publication");
      for (const auto *name : {"qualified-query","tantivy-query","category-query"})
        fs::remove(work / name);
    }
    write(work / "receipt.json", receipt);
    run({"sync", "-f", work});
    fs::rename(package, work / "package");
    run({"sync", "-f", work});
    return work / "package";
  } catch (const std::exception &error) {
    write(work / "failure.json", object({{"reason", error.what()}, {"selection_sha256", batch.selection_pin},
                                        {"sealed", false}}));
    run({"sync", "-f", work});
    throw;
  }
}

Path stage(const Path &parent, const Batch &batch, NumericStageVerifier *historical_verifier = nullptr) {
  return stage_in(parent,batch,fresh_run("v5-reviewed-local-batch"),historical_verifier);
}

// These catalogs stored a single corpus-wide probe file and observation files
// keyed by operation. Keep those exact names inside the detached wrapper.
J archive_current_contract(const Path &parent, const Path &target, Batch &batch,
                           const J &contract, const J &binding, const J &observation) {
  const auto id = binding["key"]["binding_id"].asString();
  const auto &pins = batch.baseline["files"], &source = contract["source"];
  const auto copy = [&](const std::string &name, const Path &destination) {
    const auto data = bytes(project_file(parent,name));
    check(sha(data) == pins[name].asString(),"Current contract artifact differs: " + name);
    save(target / destination,data);
  };
  const auto find_evidence = [&](const J &pin, const std::string &extension) {
    Strings matches;
    for (const auto &name : pins.getMemberNames())
      if (pins[name] == pin && Path(name).parent_path() == "evidence" && Path(name).extension() == extension)
        matches.push_back(name);
    check(matches.size() == 1,"Current contract needs one pinned " + extension + " evidence member");
    return matches.front();
  };
  const auto fragment_member = [&](const J &reference) {
    const auto ref = reference.asString();
    const auto offset = ref.find('#');
    check(offset != ref.npos && ref.substr(offset + 1) == id,
          "Qualification fragment crosses the selected binding");
    return ref.substr(0,offset);
  };
  const auto independent = fragment_member(contract["qualification"]["independent"]);
  const auto integration = fragment_member(contract["qualification"]["integration"]);
  const auto &postconditions = contract["claims"]["postconditions"];
  check(independent != integration && postconditions["status"] == "observed" &&
        postconditions["evidence"] == array({contract["qualification"]["independent"],contract["qualification"]["integration"]}),
        "Current contract needs original independent and ordinary postcondition references");
  for (const auto &claim : contract["claims"])
    for (const auto &reference : claim["evidence"]) {
      const auto ref = reference.asString();
      const auto offset = ref.find('#');
      const auto name = ref.substr(0,offset);
      check(Path(name).parent_path() == "evidence", "Retained claim outside original evidence");
      copy(name,name);
      if (offset != ref.npos)
        check(load(target / name).isMember(ref.substr(offset + 1)),"Missing original contract evidence fragment");
    }
  const auto direct = load(target / independent)[id], ordinary = load(target / integration)[id];
  const auto &staged = ordinary["staged"], &tested = observation["archived_ordinary"];
  check(observation["status"] == "observed" && observation["formal_proof"] == "unknown" &&
        direct["binding_digest"] == binding["binding_sha256"] &&
        direct["oracle_sha256"] == contract["fingerprint"]["suite_sha256"] &&
        sha(dump(staged["probes"])) == contract["fingerprint"]["observations_sha256"].asString() &&
        direct["fixed"].isArray() && !direct["fixed"].empty() && direct["fixed"].size() == observation["fixed_cases"].asUInt() &&
        direct["bounded_outputs"].isArray() && !direct["bounded_outputs"].empty() &&
        direct["bounded_outputs"].size() == observation["bounded_cases"].asUInt() &&
        direct["domain"] == observation["bounded_domain"] &&
        tested["fixed_value_matches"].asUInt() == direct["fixed"].size() &&
        staged["binary_sha256"].isString() && staged["binary_sha256"] == tested["binary_sha256"] &&
        staged["emitted_sha256"] == tested["emitted_sha256"] && staged["result"] == "passed" &&
        ordinary["baseline"] == staged && ordinary["removed"] == tested["exact_removal"] &&
        ordinary["removed"]["result"] == "no complete program",
        "Current contract observations or ordinary removal disagree with sealed evidence");
  const auto &probes = staged["probes"], &fixed = direct["fixed"];
  check(probes.isArray() && probes.size() == fixed.size() + 2 &&
        probes[fixed.size()] == "missing-input" && probes[fixed.size() + 1] == "destination-directory",
        "Current contract lost its archived file boundary observations");
  for (Json::ArrayIndex i = 0; i < fixed.size(); ++i)
    check(probes[i].asString() == compact_hash(fixed[i]),"Standalone and ordinary observations differ");
  const auto cases = find_evidence(direct["oracle_sha256"],".json");
  const auto client = find_evidence(direct["client_sha256"],".cpp");
  copy(cases,cases);
  copy(client,client);
  copy(cases,"spec.json");
  copy(independent,"standalone.json");
  copy(integration,"integration.json");
  copy("sources.json","sources.json");
  check(source["source_registry_sha256"] == pins["sources.json"],"Changed original contract source registry");
  const auto approved = approved_source_entry(load(target / "sources.json"),source["id"]);
  const auto header = source["header"].asString();
  const Path archive = approved["archive"].asString();
  check_corpus(archive);
  check(approved["revision"] == source["revision"] && approved["sha256"] == source["archive_sha256"] &&
        digest(archive) == approved["sha256"].asString() && approved["members"][header][1] == binding["header_sha256"],
        "Changed original source archive or declared header");
  for (const auto &name : approved["members"].getMemberNames()) {
    const auto &member = approved["members"][name];
    check(pins["bundle/" + name] == member[1] &&
          sha(run({"tar","-xOf",archive,"--",member[0].asString()})) == member[1].asString(),
          "Changed original dependency: " + name);
    copy("bundle/" + name,Path("original") / name);
  }
  const auto notice = run({"tar","-xOf",archive,"--","LICENSE"});
  check(sha(notice) == approved["rights"]["notice_sha256"].asString(),"Changed original license notice");
  save(target / "notices/project-LICENSE",notice);
  auto registry = load(parent / qualified_registry);
  const auto prior = by_id(registry["sources"],"id",source["id"]);
  if (prior.isNull()) {
    registry["sources"].append(approved);
    batch.overlay[qualified_registry] = dump(registry);
  } else
    check(prior == approved,"The retained import would revise an inherited source approval");
  write(target / "contract.json",contract);
  check(digest(target / "contract.json") == binding["contract_sha256"].asString(),"Original contract encoding differs");
  write(target / "environment.json",object({{"scope","archived development environment"},
      {"ordinary_packages",staged["packages"]},{"archived_parent_sha256",batch.current_import["requested_scope"]["parent_sha256"]}}));
  write(target / "tested-programs.json",object({{"verdict","passed"},
      {"programs_sha256",object({{"staged",staged["binary_sha256"]}})},
      {"standalone_sha256",digest(target / "standalone.json")},{"integration_sha256",digest(target / "integration.json")},
      {"environment_sha256",digest(target / "environment.json")},{"spec_sha256",digest(target / "spec.json")}}));
  return seal_exact_archive(target,batch,binding,object({
      {"catalog_sha256",batch.current_import["requested_scope"]["parent_sha256"]},
      {"current_review_sha256",batch.current_import["requested_scope"]["current_review_sha256"]},
      {"scope","Archived finite observations of the exact retained binding"}}));
}

Batch prepare_saved_family_return(const Path &parent, const Path &trial, const Path &direction,
                                  const std::string &pin) {
  constexpr auto receipt_pin = "cd29a25b5bedd7c4cd8b6b20c3610f707c2db7bf433092a7ad3922e6e5950def";
  constexpr auto exact_pin = "daccb3fecb0e7f2366abc5db08ce0834f6ed52b836c8c085544cb3f2190bd209";
  constexpr auto semantic_pin = "500b74f277769eb73882e72025110103a28686a92bd74ee1b01794cd0cf990d9";
  const auto experiments = volume / "unllm/experiments";
  const auto exact = experiments / "v5-first-family-batch-TyJVs2G6/public/miner-qualified-return-direction.txt";
  const auto semantic_direction = experiments / "v5-semantic-selection-o2fzr5ok/public/miner-assignment.txt";
  const bool semantic = direction == semantic_direction && pin == semantic_pin;
  check(((direction == exact && pin == exact_pin) || semantic) &&
        fs::is_regular_file(direction) && !fs::is_symlink(direction) && digest(direction) == pin,
        "Legacy reviewed family return authority differs");
  const auto scored_file = trial.parent_path().parent_path().parent_path() / "scored-receipt.json";
  const auto content = bytes(scored_file);
  check(sha(content) == receipt_pin,"Legacy family scoring receipt changed");
  const auto scored = parse(content);
  check(scored["stage"]["package"] == trial.string(),"Expected the original sealed family stage");
  return prepare_family_return(parent,trial,{scored,receipt_pin,pin,"first-scored-family-return",semantic});
}

std::string authority_input(const Path &file) {
  check(fs::is_regular_file(file) && !fs::is_symlink(file) && fs::file_size(file) <= 1024 * 1024,
        "Missing, unsafe or oversized reviewed family evidence: " + file.string());
  return bytes(file);
}

J export_policy(const std::string &input) {
  const auto policy = parse(input);
  const bool conditional = policy.isMember("conditional_scopes");
  check(policy["schema"] == export_authorities_version && policy.size() == (conditional ? 3u : 2u) &&
        policy["scopes"].isObject() && (!conditional || policy["conditional_scopes"].isObject()),
        "Invalid reviewed family export authority registry");
  return policy;
}

std::string scope_digest(const std::string &freeze_pin, const J &grant) {
  return sha(dump(object({{freeze_pin,grant}})));
}

Files export_evidence(const Path &dir, const J &pins, bool migrated, bool replay) {
  check(fs::is_directory(dir) && !fs::is_symlink(dir),"Missing or unsafe family export evidence directory");
  Strings expected{"acquisition-approval.txt","acquisition-scope.txt",
                   "export-decision.txt","preflight.txt","ready.txt","release.txt"};
  if (migrated)
    append(expected,{"completion.json","migration-direction.txt"});
  if (replay)
    expected.emplace_back("terminal-replay-direction.txt");
  check(pins.isObject() && pins.size() == expected.size(),"Invalid operator export evidence fields");
  Files found;
  for (const auto &member : expected) {
    const auto text = authority_input(dir / member);
    check(pins[member] == sha(text),"Reviewed family evidence pin differs: " + member);
    found.emplace(member,text);
  }
  return found;
}

void require_readonly(const Path &path) {
  struct statvfs mount{};
  check(statvfs(path.c_str(),&mount) == 0 && (mount.f_flag & ST_RDONLY) != 0,
        "Archived coordinator evidence must be mounted read-only");
}

J coordinator_custody(const Path &work, const J &batch, const J &authority) {
  const auto name = authority["reservation"].asString();
  check(authority.size() == 2 && !name.empty() && Path(name).filename() == name,
        "Expected a coordinator-owned reservation in the configured run root");
  const auto reservation_path = runs / name;
  const auto reservation_bytes = authority_input(reservation_path);
  const auto reservation = parse(reservation_bytes);
  const Path scope = reservation["queue_root"].asString();
  check(scope.parent_path() == runs && fs::canonical(scope) == scope,
        "Coordinator reservation points outside its trusted run root");
  const auto source = scope / "scored", request_path = scope / "request.json";
  const auto request_bytes = authority_input(request_path);
  const auto request = parse(request_bytes);
  const auto identity = object({{"parent",batch["parent"]},{"parent_sha256",batch["parent_sha256"]},
      {"freeze_sha256",batch["freeze_sha256"]},{"ready_sha256",batch["ready_sha256"]},
      {"release_sha256",batch["release_sha256"]}});
  check(reservation["identity"] == identity && request["identity"] == identity &&
        request["started_at"] == batch["started_at"],
        "Coordinator custody crossed the approved pre-run reservation");
  for (const auto &member : {"queue.sqlite","batch.json"}) {
    check(!fs::is_symlink(source / member) && !fs::is_symlink(work / member) &&
          fs::equivalent(source / member,work / member),
          "Queue is outside coordinator custody: " + std::string(member));
  }
  check(fs::equivalent(source,work) && !fs::exists(work / "queue.sqlite-wal") &&
        !fs::exists(work / "queue.sqlite-journal"),"Expected a committed coordinator ledger");
  if (authority["mode"] == "sealed-replay")
    for (const auto &path : {work,work / "queue.sqlite",work / "batch.json",source,source / "queue.sqlite",
                             source / "batch.json",reservation_path,request_path})
      require_readonly(path);
  return object({{"mode",authority["mode"]},{"reservation_sha256",sha(reservation_bytes)},
                 {"request_sha256",sha(request_bytes)}});
}

J observe_family_completion(const Path &work, const Path &trial, const J &batch, const J &result,
                            const J &custody, const std::string &scope_pin) {
  const auto ledger = verified_terminal_family_ledger(work,batch);
  if (custody["mode"] == "live")
    check(ledger["reviewed_export_scope_sha256"] == scope_pin,
          "Coordinator ledger lacks the original prospective export grant");
  const auto manifest_pin = digest(trial / "manifest.json");
  const auto proof = verify_scoped_family_stage(trial,manifest_pin,batch["parent_sha256"].asString());
  const auto archived = load(trial / "evidence/family-batch/qualification.json");
  check(result["manifest_sha256"] == manifest_pin && result["production_activation"] == false &&
        result["qualification_attempts"].isUInt() && result["qualification_attempts"].asUInt() == batch["candidates"].size() &&
        result["members"].size() == proof.size(),
        "Family stage result crossed its completed qualification");
  auto summary = result;
  summary.removeMember("manifest_sha256");
  check(dump(summary) == dump(archived),"Family stage and archived qualification summary differ");
  auto pending = object(), qualified = array();
  for (const auto &name : batch["candidates"].getMemberNames()) {
    const auto dir = work / name;
    const auto record = load(dir / "result.json");
    if (record["disposition"] != "ordinary-qualified") {
      pending[name] = record;
      continue;
    }
    const auto id = record["capability"].asString();
    check(record["declaration"] == batch["candidates"][name] && record["profile"]["preparation_control"] != true &&
          !id.empty() && Path(id).filename() == id,"Scored result crossed its frozen declaration");
    if (std::count(qualified.begin(),qualified.end(),J(id))) {
      pending[name] = object({{"disposition","alternative_provider"},{"capability",id}});
      continue;
    }
    const auto section = trial / "evidence/family-batch" / id;
    for (const auto *member : {"result.json","adapter.hpp","client.cpp","cases.json","typed-goal.json",
                               "provenance.json","standalone.json","integration.json","tested-programs.json","inference.json"})
      check(digest(dir / member) == digest(section / member),"Staged evidence differs from committed job: " + name);
    check(tree_hashes(dir / "notices") == tree_hashes(section / "notices"),"Staged source notices differ");
    const auto tests = load(dir / "cases.json");
    const auto test_pin = load(dir / "tested-programs.json");
    const auto direct = load(dir / "standalone.json"), integration = load(dir / "integration.json");
    const auto &emitted = integration["arms"]["staged"];
    check(test_pin["config_sha256"] == ledger["config_sha256"] && test_pin["phase"] == name &&
          test_pin["checked_outputs"]["standalone.json"] == digest(dir / "standalone.json") &&
          test_pin["checked_outputs"]["integration.json"] == digest(dir / "integration.json") &&
          test_pin["program_sha256"]["direct"] == direct["binary_sha256"] &&
          test_pin["program_sha256"]["staged/program"] == emitted["binary_sha256"],
          "Coordinated direct or ordinary test receipt does not bind the program");
    for (Json::ArrayIndex i = 0; i < tests.size(); ++i) {
      const auto ordinary = tests[i]["reject"].asBool() ? "rejected before output" : compact_hash(tests[i]["json"]);
      check(emitted["observations"][i] == ordinary,"Ordinary observation differs from the independent expected result");
    }
    qualified.append(id);
  }
  check(qualified == proof && pending == result["pending"],"Family terminal result omitted a committed disposition");
  const auto &frozen = batch["freeze"];
  return object({{"schema","unllm.scoped-family-completion/1"},{"status","exhausted"},
      {"freeze_sha256",batch["freeze_sha256"]},{"release_sha256",batch["release_sha256"]},
      {"parent_sha256",batch["parent_sha256"]},{"worker_revision",frozen["worker_revision"]},
      {"worker_sha256",frozen["environment"]["worker"]},{"queue",ledger},{"custody",custody},
      {"operator_scope_sha256",scope_pin},
      {"stage",object({{"manifest_sha256",manifest_pin},{"verified_capabilities",proof},
                       {"members",result["members"]},{"pending",pending}})},
      {"production_activation",false}});
}

J queue_return_handoff(const Path &dir, const Path &published, const Path &parent,
                       const Batch &batch, const J &origin) {
  const auto receipt_file = dir / "receipt.json";
  check(fs::is_regular_file(receipt_file) && !fs::is_symlink(receipt_file) &&
        fs::is_directory(dir / "package") && !fs::is_symlink(dir / "package"),
        "Missing or unsafe reviewed return package or receipt");
  const auto content = bytes(receipt_file);
  const auto receipt = parse(content);
  const auto pin = receipt["manifest_sha256"].asString();
  const auto verified = readback(parent,dir / "package",pin,batch);
  for (const auto &key : verified.getMemberNames())
    check(dump(verified[key]) == dump(receipt[key]),"Reviewed queue return receipt changed: " + key);
  return object({{"schema",queue_return_version},{"status","verified"},
      {"package",(published / "package").string()},{"manifest_sha256",pin},
      {"receipt",(published / "receipt.json").string()},{"receipt_sha256",sha(content)},
      {"semantic_ports_sha256",verified["semantic_ports_sha256"]},
      {"semantic_vocabulary_sha256",verified["semantic_vocabulary_sha256"]},
      {"semantic_evidence_sha256",verified["semantic_evidence_sha256"]},
      {"members",verified["members"]},{"memberships",verified["memberships"]},
      {"pending",verified["pending"]},{"origin",origin},
      {"acquisition_attempts_this_return",0},{"new_qualifications_this_return",0},
      {"production_activation",false}});
}

Files conditional_evidence(const Path &dir, const J &pins) {
  Files found;
  check(pins.isObject() && pins.size() == 3,"Invalid conditional export authority");
  require_readonly(dir);
  for (const auto *name : {"conditional-direction.txt","predecessor-handoff.json","consumer-example.json"}) {
    const auto input = authority_input(dir / name);
    require_readonly(dir / name);
    check(pins[name] == sha(input),"Conditional authority pin differs: " + std::string(name));
    found.emplace(name,input);
  }
  return found;
}

void check_conditional_example(const J &example, const J &prior, const Batch &batch) {
  const auto &guard = example["guard"], &pending = example["pending"];
  check(example["schema"] == "unllm.record-domain-edge-review/1" &&
        example["catalog_sha256"] == prior["manifest_sha256"] &&
        example["producer_receipt_sha256"] == prior["receipt_sha256"] && pending.isArray() &&
        batch.conditional_members.size() == batch.approval["pending"].size() &&
        pending.size() == batch.conditional_members.size() && !pending.empty(),
        "Consumer proof example differs from the reviewed conditional cohort");
  for (const auto &row : batch.conditional_members) {
    const auto record = by_id(pending,"logical_id",row["logical_id"]);
    const auto &requirement = row["required_argument_proof"], &argument = record["argument_domain"];
    check(record["key"] == row["key"] && record["binding"] == row["binding"] &&
          record["binding_sha256"] == row["binding_sha256"] &&
          record["producer_contract_sha256"] == row["producer_contract_sha256"] &&
          record["restriction"] == row["restriction"] && record["witnesses"] == row["witnesses"] &&
          record["binding_admission"]["admitted"] == false && record["binding_admission"]["executed"] == false &&
          argument["argument_index"] == requirement["argument_index"] &&
          argument["input_port"] == requirement["input_port"] &&
          guard["predicate"] == requirement["predicate"] && guard["scope"] == requirement["scope"] &&
          guard["failure"] == requirement["failure"],"Consumer example crossed a callable, contract or argument requirement");
  }
}

J conditional_return(const Path &published, const Path &parent, const Path &evidence,
                     const J &pins, const std::string &policy_input, const J &origin,
                     const std::string &completion, Batch &batch) {
  require_readonly(export_authorities());
  const auto inputs = conditional_evidence(evidence,pins);
  const auto prior = parse(inputs.at("predecessor-handoff.json"));
  const auto &prior_origin = prior["origin"];
  const Path prior_package = prior["package"].asString(), prior_receipt = prior["receipt"].asString();
  auto stable_origin = origin;
  for (const auto *field : {"scored_receipt","scored_package","parent","authority","operator_registry"})
    stable_origin.removeMember(field);
  for (const auto &field : stable_origin.getMemberNames())
    check(prior_origin[field] == stable_origin[field],"Conditional predecessor crossed completion: " + field);
  check(prior["status"] == "verified" && prior["schema"] == queue_return_version &&
        prior_receipt == prior_package.parent_path() / "receipt.json" &&
        digest(prior_receipt) == prior["receipt_sha256"].asString() && prior["production_activation"] == false,
        "Conditional predecessor handoff or review receipt differs");
  const auto verified = readback(parent,prior_package,prior["manifest_sha256"].asString(),batch);
  const auto stored = load(prior_receipt);
  for (const auto &field : verified.getMemberNames())
    check(dump(verified[field]) == dump(stored[field]),"Conditional predecessor receipt differs: " + field);
  check_conditional_example(parse(inputs.at("consumer-example.json")),prior,batch);

  J manifest = load(prior_package / "manifest.json");
  const J inherited = manifest["files"];
  check(!manifest["interfaces"].isMember("conditional_bindings"),"Conditional predecessor already has an opt-in view");
  for (const auto &member : batch.conditional_members)
    for (const auto &path : member["witnesses"].getMemberNames())
      check(inherited[path] == member["witnesses"][path],"Conditional witness differs from the predecessor");
  const auto view = object({{"schema",conditional_version},{"document",conditional_records},
      {"predecessor_manifest_sha256",prior["manifest_sha256"]},{"predecessor_receipt_sha256",prior["receipt_sha256"]},
      {"completion_sha256",origin["scored_receipt_sha256"]},{"qualification_sha256",origin["qualification_sha256"]},
      {"authority_sha256",pins["conditional-direction.txt"]},{"operator_scope_sha256",origin["operator_scope_sha256"]},
      {"ordinary_lookup","excluded"}});
  auto document = view;
  document["members"] = batch.conditional_members;
  document["consumer_interface_example"] = object({{"sha256",pins["consumer-example.json"]},
      {"scope","interface_example_only"},{"discharges_call_requirements",false}});
  check(batch.conditional_overlay.emplace(conditional_records,dump(document)).second,
        "Repeated conditional bindings projection");
  manifest["interfaces"]["conditional_bindings"] = view;
  for (const auto &[path,data] : batch.conditional_overlay) {
    check(!inherited.isMember(path),"Conditional return would replace an inherited file: " + path);
    manifest["files"][path] = sha(data);
  }
  const auto manifest_pin = sha(dump(manifest)), document_pin = sha(dump(document));
  const auto receipt = object({{"schema","unllm.conditional-family-return-receipt/1"},{"status","verified"},
      {"manifest_sha256",manifest_pin},{"conditional_bindings_sha256",document_pin},{"lineage",view},
      {"predecessor_handoff_sha256",pins["predecessor-handoff.json"]},
      {"inherited_files",inherited.size()},{"conditional_members",batch.conditional_members.size()},
      {"ordinary_members",verified["members"]},{"acquisition_attempts_this_return",0},
      {"provider_executions_this_return",0},{"new_qualifications_this_return",0},{"production_activation",false}});
  const auto handoff = object({{"schema","unllm.conditional-family-queue-return/1"},{"status","verified"},
      {"package",(published / "package").string()},{"manifest_sha256",manifest_pin},
      {"receipt",(published / "receipt.json").string()},{"receipt_sha256",sha(dump(receipt))},
      {"conditional_bindings",(published / "package" / conditional_records).string()},
      {"conditional_bindings_sha256",document_pin},{"origin",origin}});
  const auto verify_output = [&](const Path &dir) {
    auto actual = tree_hashes(dir / "package");
    actual.removeMember("manifest.json");
    check(actual == manifest["files"] && bytes(dir / "package/manifest.json") == dump(manifest),
          "Conditional package differs from the derived callable, contract, proof requirement or inherited files");
    check(authority_input(dir / "receipt.json") == dump(receipt) &&
          authority_input(dir / "handoff.json") == dump(handoff) &&
          authority_input(dir / "completion.json") == completion,
          "Conditional handoff, receipt or completion differs from the derived review");
  };
  if (fs::exists(published)) {
    verify_output(published);
    return handoff;
  }
  check_queue_space(published.parent_path(),load(v5_root() / "sources.json")["queue_policy"]["limits"]);
  auto pending = published;
  pending += ".partial";
  check(!fs::is_symlink(pending),"Unsafe pending conditional return directory");
  if (fs::exists(pending))
    fs::rename(pending,fresh_run("v5-interrupted-conditional-return") / "unfinished");
  check(fs::create_directory(pending),"Cannot reserve conditional return directory");
  fs::copy(prior_package,pending / "package",fs::copy_options::recursive);
  for (const auto &[path,data] : batch.conditional_overlay)
    save(pending / "package" / path,data);
  write(pending / "package/manifest.json",manifest);
  write(pending / "receipt.json",receipt);
  write(pending / "handoff.json",handoff);
  save(pending / "completion.json",completion);
  verify_output(pending);
  check(authority_input(export_authorities()) == policy_input && conditional_evidence(evidence,pins) == inputs,
        "Conditional authority changed before publication");
  run({"sync","-f",pending});
  fs::rename(pending,published);
  run({"sync","-f",published.parent_path()});
  return handoff;
}

struct SiblingCatalog {
  Path guarded_package;
  J guarded_handoff;
  Batch batch;
};

SiblingCatalog prepare_sibling_catalog(const Path &plan, const std::string &pin,
                                       NumericStageVerifier &verify_numeric) {
  check_corpus(plan);
  const auto spec = parse(selection_input(plan,pin));
  check(spec["schema"] == "unllm.reviewed-sibling-inputs/1" && spec.size() == 4 &&
        spec["parent"].size() == 2 && spec["numeric"].size() == 3 && spec["guarded"].size() == 2,
        "Invalid reviewed sibling inputs");
  const auto &numeric = spec["numeric"], &guarded = spec["guarded"];
  const Path parent = spec["parent"]["path"].asString(), input = numeric["package"]["path"].asString(),
             trial = numeric["qualification"].asString(), selection = numeric["selection"]["path"].asString(),
             checkpoint = guarded["checkpoint"].asString();
  for (const auto &path : {parent,input,trial,checkpoint})
    check_corpus(path);
  const auto original_parent_pin = spec["parent"]["sha256"].asString();

  auto batch = prepare_numeric(parent,trial,selection_input(selection,numeric["selection"]["sha256"].asString()),
                               verify_numeric);
  check(batch.approval["parent_sha256"] == original_parent_pin,"Numeric grant crossed the shared original parent");
  const auto numeric_readback = readback(parent,input,numeric["package"]["sha256"].asString(),batch);

  auto returned = checkpoint;
  returned += "-conditional-reviewed-return";
  require_readonly(returned);
  const auto guarded_bytes = selection_input(returned / "handoff.json",guarded["handoff_sha256"].asString());
  const auto guarded_handoff = parse(guarded_bytes);
  check(guarded_handoff["schema"] == "unllm.conditional-family-queue-return/1" &&
        guarded_handoff["origin"]["parent_sha256"] == original_parent_pin,
        "Guarded grant crossed the shared original parent");
  check(dump(reviewed_family_completion(checkpoint,load(checkpoint / "batch.json"),false,true)) == dump(guarded_handoff),
        "Guarded sibling diverged from its verified coordinator return");
  const auto guarded_package = returned / "package", guarded_receipt_path = returned / "receipt.json";
  const auto guarded_receipt = selection_input(guarded_receipt_path,guarded_handoff["receipt_sha256"].asString());
  batch.guarded_receipt = parse(guarded_receipt);

  // The two original verifiers have already applied their own parent and grant.
  // Use the guarded sibling as the physical seed, retaining the numeric selector's canonical paths.
  const auto numeric_members = batch.identities;
  batch.baseline = load(guarded_package / "manifest.json");
  batch.overlay.clear();
  batch.identities = array();
  batch.connectors = object();
  select_overlay(batch,guarded_package,trial,numeric_members);
  check(batch.identities == numeric_members,"Sibling composition revised an approved numeric binding");
  batch.overlay[selection_member] = bytes(project_file(input,selection_member));
  batch.overlay[approval_member] = bytes(project_file(input,approval_member));

  auto provenance = object();
  const auto retain = [&](const std::string &name, const std::string &content) {
    const auto path = "evidence/reviewed-siblings/" + name;
    check(!batch.baseline["files"].isMember(path) && batch.overlay.emplace(path,content).second,
          "Sibling composition would replace prior review evidence: " + path);
    provenance[path] = sha(content);
  };
  retain("inputs.json",bytes(plan));
  retain("numeric-manifest.json",bytes(input / "manifest.json"));
  retain("numeric-readback.json",dump(numeric_readback));
  retain("guarded-manifest.json",bytes(guarded_package / "manifest.json"));
  retain("guarded-handoff.json",guarded_bytes);
  retain("guarded-receipt.json",guarded_receipt);
  retain("guarded-approval.json",bytes(project_file(guarded_package,approval_member)));
  retain("guarded-selection.json",bytes(project_file(guarded_package,selection_member)));
  batch.composition = object({{"schema",composition_version},{"inputs_sha256",pin},
      {"parent_sha256",original_parent_pin},{"numeric_manifest_sha256",numeric["package"]["sha256"]},
      {"guarded_manifest_sha256",guarded_handoff["manifest_sha256"]},
      {"guarded_handoff_sha256",guarded["handoff_sha256"]},{"evidence",provenance},
      {"unconditional_returned_members",numeric_members.size() + batch.guarded_receipt["ordinary_members"].size()},
      {"conditional_returned_members",batch.guarded_receipt["conditional_members"]},
      {"new_distinct_capabilities",0},{"production_activation",false}});
  check(!batch.baseline["files"].isMember(composition_member) &&
        batch.overlay.emplace(composition_member,dump(batch.composition)).second,
        "Sibling composition evidence would replace an inherited member");
  return {guarded_package,guarded_handoff,std::move(batch)};
}

J sibling_handoff(const Path &package, const J &verified, const SiblingCatalog &catalog) {
  const auto receipt_path = package.parent_path() / "receipt.json";
  const auto stored = load(receipt_path);
  for (const auto &field : verified.getMemberNames())
    check(dump(verified[field]) == dump(stored[field]),"Composed receipt differs: " + field);
  auto handoff = catalog.guarded_handoff;
  handoff["package"] = package.string();
  handoff["manifest_sha256"] = verified["manifest_sha256"];
  handoff["receipt"] = receipt_path.string();
  handoff["receipt_sha256"] = digest(receipt_path);
  handoff["conditional_bindings"] = (package / conditional_records).string();
  handoff["composition"] = (package / composition_member).string();
  handoff["composition_sha256"] = verified["composition_sha256"];
  return handoff;
}

Batch legacy_batch(const Path &parent, const std::string &parent_pin,
                   const Path &trial, const std::string &trial_pin, NumericStageVerifier &verify_numeric) {
  const auto registry = load(registry_file());
  const auto id = registry["legacy_numeric_batch"].asString();
  const auto &rule = registry["batches"][id];
  check(rule["parent_sha256"] == parent_pin && rule["qualification_sha256"] == trial_pin,
        "Legacy numeric inputs differ from approval");
  J members = object();
  for (const auto &member : rule["members"].getMemberNames())
    members[member] = rule["members"][member]["contract_sha256"];
  const auto selection = object({{"schema", selection_version}, {"batch", id}, {"members", members}});
  return prepare_numeric(parent,trial,dump(selection),verify_numeric);
}
} // namespace

Path stage_reviewed_local_batch(const Path &parent, const Path &trial,
                                const Path &selection, const std::string &selection_pin,
                                NumericStageVerifier &verify_numeric) {
  return stage(parent,prepare_numeric(parent,trial,selection_input(selection,selection_pin),verify_numeric));
}

J verify_reviewed_local_batch(const Path &package, const std::string &pin,
                              const Path &parent, const Path &trial,
                              const Path &selection, const std::string &selection_pin,
                              NumericStageVerifier &verify_numeric) {
  return readback(parent,package,pin,prepare_numeric(parent,trial,selection_input(selection,selection_pin),verify_numeric));
}

J stage_reviewed_sibling_catalog(const Path &plan, const std::string &pin,
                                 NumericStageVerifier &verify_numeric) {
  const auto combined = prepare_sibling_catalog(plan,pin,verify_numeric);
  const auto package = stage_in(combined.guarded_package,combined.batch,fresh_run("v5-reviewed-sibling-catalog"));
  const auto result = readback(combined.guarded_package,package,digest(package / "manifest.json"),combined.batch);
  const auto handoff = sibling_handoff(package,result,combined);
  write(package.parent_path() / "handoff.json",handoff);
  run({"sync","-f",package.parent_path()});
  return handoff;
}

J verify_reviewed_sibling_catalog(const Path &package, const std::string &pin,
                                  const Path &plan, const std::string &plan_pin,
                                  NumericStageVerifier &verify_numeric) {
  const auto combined = prepare_sibling_catalog(plan,plan_pin,verify_numeric);
  const auto result = readback(combined.guarded_package,package,pin,combined.batch);
  const auto handoff = sibling_handoff(package,result,combined);
  check(bytes(package.parent_path() / "handoff.json") == dump(handoff),"Stored sibling catalog handoff differs");
  return handoff;
}

J composed_conditional_transfer_disposition(const Path &parent, const std::string &parent_pin,
                                            const Path &package, const std::string &package_pin,
                                            const J &verified_parent_return) {
  const auto parent_bytes = selection_input(parent / "manifest.json",parent_pin);
  const auto inherited = parse(parent_bytes);
  const auto target = parse(selection_input(package / "manifest.json",package_pin));
  const auto &import = target["interfaces"]["current_contract_import"];
  const auto &view = inherited["interfaces"]["conditional_bindings"];
  const auto member_bytes = [&](const std::string &name) {
    const auto pin = inherited["files"][name].asString();
    check(target["files"][name] == pin,"Conditional transfer changed inherited pin: " + name);
    auto data = selection_input(project_file(package,name),pin);
    check(digest(project_file(parent,name)) == pin,"Conditional transfer parent artifact changed: " + name);
    return data;
  };
  check(parent_pin != package_pin && import["version"] == "unllm.current-contract-import/1" &&
        import["record"] == current_import_record && import["parent_sha256"] == parent_pin &&
        view == target["interfaces"]["conditional_bindings"] &&
        view["schema"] == conditional_version && view["document"] == conditional_records &&
        view["ordinary_lookup"] == "excluded","Conditional transfer crossed the source or successor catalog");
  const auto record_pin = target["files"][current_import_record].asString();
  const auto record = parse(selection_input(project_file(package,current_import_record),record_pin));
  const auto &request = record["requested_scope"];
  check(record["authority"]["status"] == "approved" &&
        record["request_sha256"] == import["request_sha256"] &&
        compact_hash(request) == record["request_sha256"].asString() &&
        request["parent_sha256"] == parent_pin && request["composition_sha256"] == inherited["files"][composition_member] &&
        selection_input(project_file(package,"evidence/current-contract-import/parent-manifest.json"),parent_pin) == parent_bytes,
        "Conditional transfer does not join to the exact retained import");
  const auto document = parse(member_bytes(conditional_records));
  for (const auto &key : view.getMemberNames())
    check(document[key] == view[key],"Conditional document differs from its inherited lineage");
  auto members = array();
  for (const auto &member : document["members"]) {
    const auto &proof = member["required_argument_proof"], &key = member["key"];
    check(member["disposition"] == "requires_argument_proof" &&
          proof == ascii_argument_requirement(key["from"]),
          "Inherited conditional member lost its argument-zero proof");
    for (const auto &name : member["witnesses"].getMemberNames())
      check(sha(member_bytes(name)) == member["witnesses"][name].asString(),"Inherited conditional witness changed");
    const auto &implementation = member["implementation"];
    check(sha(member_bytes(implementation["path"].asString())) == implementation["sha256"].asString() &&
          sha(member_bytes(member["contract"].asString())) == member["producer_contract_sha256"].asString(),
          "Inherited conditional contract or implementation changed");
    members.append(object({{"key",key},{"logical_id",member["logical_id"]},{"binding_sha256",member["binding_sha256"]},
        {"contract_sha256",member["producer_contract_sha256"]},{"implementation",implementation},
        {"required_argument_proof",proof}}));
  }
  check(!members.empty(),"Conditional transfer requires an inherited guarded cohort");
  J source;
  if (!verified_parent_return.isNull()) {
    const auto &handoff = verified_parent_return;
    const auto handoff_path = parent.parent_path() / "handoff.json", receipt_path = parent.parent_path() / "receipt.json";
    check(handoff["schema"] == "unllm.conditional-family-queue-return/1" && handoff["status"] == "verified" &&
          handoff["package"] == parent.string() && handoff["manifest_sha256"] == parent_pin &&
          handoff["receipt"] == receipt_path.string() &&
          handoff["conditional_bindings_sha256"] == inherited["files"][conditional_records] &&
          handoff["composition_sha256"] == inherited["files"][composition_member],
          "Verified conditional source return crosses the import parent");
    const auto source_bytes = bytes(handoff_path);
    check(source_bytes == dump(handoff),"Verified conditional source handoff changed");
    const auto receipt = parse(selection_input(receipt_path,handoff["receipt_sha256"].asString()));
    check(receipt["schema"] == "unllm.conditional-family-return-receipt/1" && receipt["status"] == "verified" &&
          receipt["manifest_sha256"] == parent_pin && receipt["lineage"] == view &&
          receipt["conditional_members"].asUInt() == members.size() && receipt["production_activation"] == false,
          "Conditional source receipt differs from its inherited guarded scope");
    source = object({{"handoff",handoff_path.string()},{"handoff_sha256",sha(source_bytes)},
                     {"receipt",receipt_path.string()},{"receipt_sha256",handoff["receipt_sha256"]}});
  }
  const auto scope = object({{"schema","unllm.conditional-successor-transfer-scope/1"},
      {"permission","isolated_guarded_successor_return"},{"parent_sha256",parent_pin},{"successor_sha256",package_pin},
      {"source_return",source},{"composition_sha256",request["composition_sha256"]},
      {"import_request_sha256",record["request_sha256"]},{"import_record_sha256",record_pin},
      {"conditional_document_sha256",inherited["files"][conditional_records]},{"lineage",view},{"members",members}});
  // Frozen family authority and the exact ordinary import decision do not
  // authorize a conditional return to a new target. Preserve the source
  // release and record the decision needed for this successor.
  return object({{"schema","unllm.conditional-successor-transfer-disposition/1"},
      {"status","pending_conditional_transfer_approval"},
      {"missing",source.isNull() ? array({"verified_conditional_return_for_parent","exact_successor_transfer_decision"}) :
                                   array({"exact_successor_transfer_decision"})},
      {"request",scope},{"request_sha256",compact_hash(scope)},{"ordinary_lookup","excluded"},
      {"conditional_handoff_issued",false},{"production_activation",false}});
}

Path publish_composed_retained_import(const Path &parent, const J &preflight,
                                      const std::string &registry_bytes, const J &verified_parent_return) {
  const auto &scope = preflight["requested_scope"], &binding = scope["binding"],
             &observation = preflight["observed_relation"], &authority = preflight["authority"];
  const auto pin = preflight["requested_scope_sha256"].asString();
  const auto id = binding["key"]["binding_id"].asString();
  const auto registry = parse(registry_bytes);
  const auto decision = current_contract_import_decision(registry["reviewed_import_batches"],id,pin);
  auto recorded = authority;
  recorded.removeMember("registry");
  check(registry["schema"] == "unllm.source-registry/1" &&
        sha(registry_bytes) == authority["registry"]["sha256"].asString() &&
        decision == recorded && decision["status"] == "approved" &&
        scope["schema"] == "unllm.current-contract-import-scope/1" &&
        scope["permission"] == "isolated_exact_binding_import" && compact_hash(scope) == pin &&
        scope["current_review_sha256"] == preflight["current_review"]["sha256"] &&
        scope["goal_sha256"] == preflight["goal"]["sha256"] &&
        scope["observation_sha256"] == compact_hash(observation) &&
        scope["ordered_ports_sha256"] == compact_hash(preflight["proposed_ports"]),
        "Retained publisher requires the exact approved scope and observations");
  const auto review_bytes = selection_input(preflight["current_review"]["path"].asString(),
                                             scope["current_review_sha256"].asString());
  const auto review = parse(review_bytes);
  check(review["catalog"] == preflight["catalog"] && review["goal"] == preflight["goal"] &&
        review["gap_id"] == scope["gap_id"] && review["selection"]["identity"] == binding &&
        dump(review["observation"]) == dump(observation) && review["current_ports"] == preflight["current_ports"] &&
        review["proposed_ports"] == preflight["proposed_ports"],
        "Current contract review crossed its exact scope");
  Batch batch;
  batch.verified_parent_return = verified_parent_return;
  const auto parent_bytes = selection_input(parent / "manifest.json",scope["parent_sha256"].asString());
  batch.baseline = parse(parent_bytes);
  auto actual = tree_hashes(parent);
  actual.removeMember("manifest.json");
  const auto &parent_files = batch.baseline["files"];
  check(actual == parent_files && scope["composition_sha256"] == parent_files[composition_member] &&
        preflight["catalog"] == object({{"path",parent.string()},{"sha256",scope["parent_sha256"]}}),
        "Retained publisher requires the exact verified composed parent");
  require_views(parent,batch.baseline);
  const auto &contract = review["contract"];
  const auto &interface = contract["interface"];
  validate(contract,load(parent / "contract.schema.json"));
  const auto raw = by_id(load(parent / definitions)["providers"],"id",id);
  auto exact = file_binding_identity(raw,parent / "bundle");
  exact["contract_sha256"] = sha(dump(contract));
  exact["qualification"] = contract["qualification"]["level"];
  check(exact == binding && exact["qualification"] == "ordinary-emission-tested" &&
        raw["effect"] == contract["capability_id"] && raw["brick"] == contract["provider_id"] &&
        raw["call"] == interface["callable"] && raw["from"] == interface["structural_input"] &&
        raw["to"] == interface["structural_output"] && !raw.isMember("when") &&
        interface["parameters"] == object() && (raw["args"].isNull() || raw["args"] == array()) &&
        binding["header_sha256"] == contract["source"]["implementation_sha256"] &&
        std::count_if(review["proposed_ports"].begin(),review["proposed_ports"].end(),
                     [&](const J &port) { return port["contract_hash"] == binding["contract_sha256"]; }) == 2,
        "Current contract differs from the installed parameter-free ordinary binding");
  const auto contracts = load(parent / "contracts.json");
  check(std::count(contracts.begin(),contracts.end(),contract) == 1,
        "Retained import requires one inherited compatibility contract");
  auto ports = load(parent / "semantic-ports.json");
  batch.exact_document = load(parent / qualified_records);
  batch.semantic_review = load(parent / reviewed_family_semantics);
  check(batch.semantic_review["schema"] == family_semantics_version && !batch.semantic_review.isMember(id) &&
        !batch.baseline["interfaces"].isMember("current_contract_import"),
        "Retained import would replace a prior review or conditional binding");
  const auto conditional = load(parent / conditional_records);
  for (const auto &member : conditional["members"])
    check(member["key"]["binding_id"] != id,"Conditional binding cannot enter the ordinary retained route");
  for (const auto &entry : batch.exact_document["records"])
    check(entry["binding"]["logical_id"] != binding["logical_id"],"Retained binding already has exact admission");
  const auto &relation = observation["relation"];
  check(relation["kind"].isString() && !relation["kind"].asString().empty(),
        "Retained observations lack a typed relation");
  auto facts = object({{"operator",relation["kind"]},{"relation",relation},{"observation_scope","bounded_observations"},
      {"observation",observation},{"input_restriction",object({{"status","declared"},
          {"domain","finite_ordered_byte_records"},{"discharge_required",false}})}});
  check(raw["from"] == "strings" && raw["to"] == "strings" &&
        interface["semantic_input"] == "ordered string records" &&
        contract["claims"]["preconditions"]["status"] == "declared" &&
        contract["claims"]["preconditions"]["detail"] == "An in-memory vector of strings is available to the callable.",
        "Current import has no broad-domain sequence profile for these ports");
  for (const auto *direction : {"input","output"}) {
    auto old_port = by_id(review["current_ports"],"direction",direction);
    auto proposed = by_id(review["proposed_ports"],"direction",direction);
    check(old_port["binding"] == id && old_port["contract_hash"] == binding["contract_sha256"] &&
          old_port["role_status"] == "unknown" && old_port["cardinality_status"] == "unknown" &&
          proposed["binding"] == id && proposed["provider"] == raw["brick"] &&
          proposed["role"] == "ordered_text_records" && proposed["role_status"] == "observed" &&
          proposed["cardinality"] == "sequence" && proposed["cardinality_status"] == "observed" &&
          proposed["unit"].isNull() && proposed["unit_status"] == "not-applicable" &&
          std::count(ports.begin(),ports.end(),old_port) == 1,
          "Retained sequence ports differ from the observed and inherited scope");
    for (const auto *field : {"provider","binding","direction","contract_hash","detail","evidence"})
      proposed.removeMember(field);
    facts[direction] = proposed;
  }
  const auto installed = family_semantic_ports(contract,raw,facts);
  for (auto &port : ports)
    if (port["binding"] == id && port["contract_hash"] == binding["contract_sha256"])
      port = by_id(installed,"direction",port["direction"]);
  batch.identities = array({binding});
  batch.connectors = object();
  batch.selection["members"][id] = binding["contract_sha256"];
  batch.selection_pin = pin;
  batch.current_import = object({{"schema","unllm.current-contract-import/1"},{"requested_scope",scope},
      {"request_sha256",pin},{"authority",authority},{"review","evidence/current-contract-import/review.json"},
      {"registry","evidence/current-contract-import/registry.json"},{"binding",binding},{"observation",observation},
      {"facts",facts},{"original_postcondition_evidence",contract["claims"]["postconditions"]["evidence"]}});
  batch.semantic_review[id] = object({{"disposition","selectable"},{"binding",raw},
      {"contract_sha256",binding["contract_sha256"]},{"retained_import",current_import_record},{"facts",facts}});
  const auto work = fresh_run("v5-composed-retained-import");
  check_queue_space(work,registry["queue_policy"]["limits"]);
  QTemporaryDir scratch(QString::fromStdString((work / "archive-XXXXXX").string()));
  check(scratch.isValid(),"Expected a private retained evidence build directory");
  const auto entry = archive_current_contract(parent,scratch.path().toStdString(),batch,contract,binding,observation);
  check(scratch.remove(),"Could not release disposable retained evidence build directory");
  batch.current_import["exact_entry"] = entry;
  batch.exact_document["records"].append(entry);
  batch.overlay[qualified_records] = dump(batch.exact_document);
  batch.overlay[reviewed_family_semantics] = dump(batch.semantic_review);
  batch.overlay["semantic-ports.json"] = dump(ports);
  batch.overlay[current_import_record] = dump(batch.current_import);
  batch.overlay["evidence/current-contract-import/review.json"] = review_bytes;
  batch.overlay["evidence/current-contract-import/registry.json"] = registry_bytes;
  batch.overlay["evidence/current-contract-import/parent-manifest.json"] = parent_bytes;
  return stage_in(parent,batch,work) / "manifest.json";
}

J return_composed_conditional(const Path &parent, const std::string &parent_pin,
                              const Path &package, const std::string &package_pin,
                              const Path &decision_path, const std::string &decision_pin,
                              NumericStageVerifier &verify_numeric) {
  check_corpus(parent);
  check_corpus(package);
  const auto policy_path = v5_root() / "reviewed-conditional-transfers.json";
  require_readonly(policy_path);
  require_readonly(parent);
  require_readonly(package.parent_path());
  require_readonly(decision_path);
  const auto policy_bytes = authority_input(policy_path), decision_bytes = authority_input(decision_path);
  const auto policy = parse(policy_bytes), decision = parse(decision_bytes);
  const auto request_pin = decision["request_sha256"].asString();
  check(policy["schema"] == "unllm.conditional-transfer-authorities/1" &&
        policy.size() == 2 && policy["decisions"].isObject() &&
        sha(decision_bytes) == decision_pin && policy["decisions"][request_pin] == decision_pin &&
        decision["decision"] == "approved" && decision["permission"] == "isolated_guarded_successor_return" &&
        decision["ordinary_lookup"] == "excluded" && decision["production_activation"] == false &&
        compact_hash(decision["request"]) == request_pin,
        "No trusted exact conditional successor decision");

  const auto parent_manifest = parse(selection_input(parent / "manifest.json",parent_pin));
  constexpr auto plan_member = "evidence/reviewed-siblings/inputs.json";
  const auto source = verify_reviewed_sibling_catalog(parent,parent_pin,project_file(parent,plan_member),
      parent_manifest["files"][plan_member].asString(),verify_numeric);
  const auto disposition = composed_conditional_transfer_disposition(parent,parent_pin,package,package_pin,source);
  check(disposition["request_sha256"] == request_pin &&
        dump(disposition["request"]) == dump(decision["request"]) &&
        disposition["missing"] == array({"exact_successor_transfer_decision"}),
        "Conditional successor decision crosses the verified source, import or target");
  const auto import_path = package.parent_path() / "receipt.json";
  const auto &import_ref = decision["verified_import_receipt"];
  check(import_ref["path"] == import_path.string(),"Conditional decision names a different retained import receipt");
  const auto import_bytes = selection_input(import_path,import_ref["sha256"].asString());
  const auto import = parse(import_bytes);
  check(import["schema"] == "unllm.current-contract-import-result/1" && import["status"] == "verified" &&
        import["manifest_sha256"] == package_pin && import["production_activation"] == false &&
        dump(import["conditional_return"]) == dump(disposition) &&
        import["record_sha256"] == disposition["request"]["import_record_sha256"],
        "Conditional successor lacks its independently verified exact import");
  const auto target_bytes = selection_input(package / "manifest.json",package_pin);
  const auto files = parse(target_bytes)["files"];
  const auto verify_inventory = [&](const Path &root) {
    auto actual = tree_hashes(root);
    actual.removeMember("manifest.json");
    check(actual == files && bytes(root / "manifest.json") == target_bytes,
          "Conditional successor inventory differs from the verified exact import");
  };
  verify_inventory(package);
  const auto &scope = disposition["request"];
  const auto work = fresh_run("v5-guarded-successor-return");
  const auto staged = work / ".return", published = work / "reviewed";
  const auto returned_package = published / "package", returned_receipt = published / "receipt.json";
  fs::create_directory(staged);
  fs::copy(package,staged / "package",fs::copy_options::recursive);
  verify_inventory(staged / "package");
  const auto receipt = object({{"schema","unllm.conditional-family-return-receipt/1"},{"status","verified"},
      {"manifest_sha256",package_pin},{"conditional_bindings_sha256",scope["conditional_document_sha256"]},
      {"lineage",scope["lineage"]},{"conditional_members",scope["members"].size()},
      {"source_return",scope["source_return"]},{"transfer_request_sha256",request_pin},
      {"decision_sha256",decision_pin},{"decision_registry_sha256",sha(policy_bytes)},
      {"verified_import_receipt_sha256",import_ref["sha256"]},{"production_activation",false}});
  const auto handoff = object({{"schema","unllm.conditional-family-queue-return/1"},{"status","verified"},
      {"package",returned_package.string()},{"manifest_sha256",package_pin},
      {"receipt",returned_receipt.string()},{"receipt_sha256",sha(dump(receipt))},
      {"conditional_bindings",(returned_package / conditional_records).string()},
      {"conditional_bindings_sha256",scope["conditional_document_sha256"]},{"origin",source["origin"]},
      {"transfer_request_sha256",request_pin},{"decision_sha256",decision_pin},{"production_activation",false}});
  write(staged / "receipt.json",receipt);
  write(staged / "handoff.json",handoff);
  save(staged / "decision.json",decision_bytes);
  save(staged / "exact-import-receipt.json",import_bytes);
  check(authority_input(policy_path) == policy_bytes && authority_input(decision_path) == decision_bytes &&
        bytes(import_path) == import_bytes,"Conditional return evidence changed before publication");
  run({"sync","-f",staged});
  fs::rename(staged,published);
  run({"sync","-f",work});
  return handoff;
}

Path stage_reviewed_family_return(const Path &parent, const Path &trial,
                                 const Path &direction, const std::string &direction_pin) {
  return stage(parent,prepare_saved_family_return(parent,trial,direction,direction_pin));
}

J verify_reviewed_family_return(const Path &package, const std::string &pin, const Path &parent,
                               const Path &trial, const Path &direction, const std::string &direction_pin) {
  return readback(parent,package,pin,prepare_saved_family_return(parent,trial,direction,direction_pin));
}

namespace {
Batch prepare_digest_export(const Path &parent, const Path &trial, const std::string &trial_pin) {
  const auto review_path = trial / "evidence/family-batch/qualification.json";
  const auto review = load(review_path);
  const auto grant = load(trial / "evidence/family-batch/grant.json");
  const auto &authority = grant["digest_ordinary"]["approval_sha256"];
  const auto parent_pin = review["parent_sha256"].asString();
  const auto qualified = verify_scoped_family_stage(trial,trial_pin,parent_pin);
  check(authority.isString() && !authority.asString().empty() &&
        load(trial / "evidence/family-batch/digest-capsule/ordinary-decision.json")["baseline"]["path"] == parent.string(),
        "Expected an approved digest stage and its original parent");
  const auto evidence = object({{"parent_sha256",parent_pin},{"stage",object({{"manifest_sha256",trial_pin},
      {"verified_capabilities",qualified},{"members",review["members"]}})}});
  return prepare_family_return(parent,trial,{evidence,digest(review_path),authority.asString(),
                                          "bounded-record-digests",true});
}
} // namespace

J reviewed_digest_export(const Path &parent, const Path &trial, const std::string &trial_pin,
                         const Path &package, const std::string &pin) {
  const auto batch = prepare_digest_export(parent,trial,trial_pin);
  if (!package.empty())
    return readback(parent,package,pin,batch);
  const auto work = fresh_run("v5-reviewed-bounded-digests");
  const auto staged = stage_in(parent,batch,work);
  for (const auto *name : {"qualified-query","tantivy-query","category-query"})
    fs::remove(work / name);
  return object({{"package",object({{"path",staged.string()},{"sha256",digest(staged / "manifest.json")}})},
      {"receipt",object({{"path",(work / "receipt.json").string()},{"sha256",digest(work / "receipt.json")}})},
      {"qualification",object({{"path",trial.string()},{"sha256",trial_pin}})},{"production_activation",false}});
}

namespace {
struct CumulativeDigest {
  Batch delta;
  Path parent;
  J authority, guarded, typed;
};

Path pinned_return_file(const J &ref) {
  const Path path = ref["path"].asString();
  const auto relative = path.lexically_relative(runs.parent_path());
  check(!relative.empty() && *relative.begin() != ".." && fs::is_regular_file(path) && fs::canonical(path) == path &&
        digest(path) == ref["sha256"].asString(),"Changed or crossed cumulative import evidence: " + path.string());
  return path;
}

J checked_local_inventory(const J &ref) {
  const Path root = ref["path"].asString();
  check_corpus(root);
  check(fs::canonical(root) == root,"Cumulative catalog path crosses a symlink");
  const auto manifest = parse(selection_input(root / "manifest.json",ref["sha256"].asString()));
  auto actual = tree_hashes(root);
  actual.removeMember("manifest.json");
  check(actual == manifest["files"] && manifest["schema"] == "unllm.staged-acquisition/1" &&
        digest(root / "bundle/SHA256SUMS") == manifest["bundle_sha256"].asString(),
        "Cumulative catalog inventory or bundle seal differs");
  return manifest;
}

void check_typed_lookup(const Path &package, const std::string &pin, const J &typed) {
  auto query = load(pinned_return_file(typed["query"]));
  check(lookup_reviewed_typed_reader(package,pin,query) == array({typed["record"]}),
        "Cumulative catalog changed the typed SQLite reader");
  query["scope"].removeMember("concurrent_writers");
  check(lookup_reviewed_typed_reader(package,pin,query).empty(),
        "Cumulative catalog accepted a widened SQLite request");
}

J check_guarded_members(const Path &package, const J &manifest, const J &guarded_manifest) {
  const auto &files = manifest["files"], &original = guarded_manifest["files"];
  const auto &view = manifest["interfaces"]["conditional_bindings"];
  const auto preserve = [&](const std::string &file, const J &pin) {
    check(pin.isString() && files[file] == pin && original[file] == pin &&
          digest(project_file(package,file)) == pin.asString(),"Cumulative child changed guarded evidence: " + file);
  };
  check(view == guarded_manifest["interfaces"]["conditional_bindings"] &&
        view["ordinary_lookup"] == "excluded","Cumulative child changed conditional lineage");
  preserve(conditional_records,original[conditional_records]);
  const auto doc = load(package / conditional_records);
  auto ids = array();
  const auto raw = load(package / definitions)["providers"];
  for (const auto &member : doc["members"]) {
    const auto &key = member["key"], &impl = member["implementation"];
    check(member["disposition"] == "requires_argument_proof" &&
          member["required_argument_proof"] == ascii_argument_requirement(key["from"]) &&
          by_id(raw,"id",key["binding_id"]).isNull() && by_id(raw,"brick",key["component_id"]).isNull(),
          "Cumulative child broadened a guarded provider");
    preserve(impl["path"].asString(),impl["sha256"]);
    preserve(member["contract"].asString(),member["producer_contract_sha256"]);
    for (const auto *field : {"witnesses","closure"})
      for (const auto &name : member[field].getMemberNames())
        preserve(name,member[field][name]);
    ids.append(key["binding_id"]);
  }
  check(ids.size() == 3,"Cumulative transfer requires the three exact guarded members");
  return ids;
}

CumulativeDigest prepare_cumulative_digest(const J &authority, const Path &work, const J &queue_batch) {
  const auto decision_path = pinned_return_file(authority);
  const auto decision_text = bytes(decision_path);
  const auto decision = parse(decision_text);
  check(decision["schema"] == "unllm.evaluator-local-cumulative-import/1" &&
        decision["decision"] == "approved" && decision["production_activation"] == false,
        "Cumulative import is outside approved local scope");
  const auto digest_return = load(pinned_return_file(decision["digest_return"]));
  const auto typed = load(pinned_return_file(decision["typed_reader_return"]));
  const auto guarded = load(pinned_return_file(decision["guarded_source_return"]));
  const auto prior_export = load(pinned_return_file(decision["digest_export_receipt"]));
  check(digest_return["package"] == decision["digest_source"] && typed["catalog"] == decision["target_parent"] &&
        guarded["manifest_sha256"] == decision["verified_guarded_source_manifest"] &&
        guarded["manifest_sha256"] == typed["base"]["sha256"] &&
        prior_export["manifest_sha256"] == digest_return["package"]["sha256"] &&
        prior_export["production_activation"] == false && typed["status"] == "verified" && guarded["status"] == "verified",
        "Cumulative grant crosses the accepted digest, typed or guarded return");

  const auto archived_guard = load(pinned_return_file(guarded["handoff"]));
  const auto guard_receipt = load(pinned_return_file(object({{"path",guarded["receipt"]},{"sha256",guarded["receipt_sha256"]}})));
  check(archived_guard["package"] == guarded["catalog"]["path"] && archived_guard["manifest_sha256"] == guarded["manifest_sha256"] &&
        archived_guard["receipt_sha256"] == guarded["receipt_sha256"] && archived_guard["decision_sha256"] == guarded["decision_sha256"] &&
        guard_receipt["manifest_sha256"] == guarded["manifest_sha256"] && guard_receipt["status"] == "verified" &&
        guard_receipt["lineage"]["ordinary_lookup"] == "excluded" && guard_receipt["production_activation"] == false,
        "Guarded source receipt or child binding differs");
  const auto guarded_manifest = checked_local_inventory(guarded["catalog"]);
  const auto parent_manifest = checked_local_inventory(typed["catalog"]);
  const Path parent = typed["catalog"]["path"].asString();
  auto typed_core = parent_manifest;
  auto guard_core = guarded_manifest;
  typed_core.removeMember("files");
  guard_core.removeMember("files");
  typed_core["interfaces"].removeMember("qualified_typed_readers");
  check(typed_core == guard_core,"Typed parent does not inherit the accepted guarded catalog");
  const auto &typed_files = parent_manifest["files"], &guarded_files = guarded_manifest["files"];
  for (const auto &name : guarded_files.getMemberNames())
    check(typed_files[name] == guarded_files[name],"Typed parent changed an accepted guarded member: " + name);
  for (const auto &name : typed_files.getMemberNames())
    check(guarded_files.isMember(name) || name.starts_with("evidence/typed-readers/") ||
          name == "qualified-typed-readers.json" || name == "qualified-typed-readers.sqlite",
          "Unexpected typed parent addition: " + name);
  check_typed_lookup(parent,typed["catalog"]["sha256"].asString(),typed);

  const Path original_parent = digest_return["baseline"]["path"].asString();
  const Path qualification = digest_return["qualification"]["path"].asString();
  const Path digest_source = digest_return["package"]["path"].asString();
  const auto original = prepare_digest_export(original_parent,qualification,digest_return["qualification"]["sha256"].asString());
  const auto source = readback(original_parent,digest_source,digest_return["package"]["sha256"].asString(),original);
  check(source["members"] == prior_export["members"] &&
        dump(source["memberships"]) == dump(prior_export["memberships"]),
        "Digest export receipt crossed the verified exact source");
  const auto freeze = load(qualification / "evidence/family-batch/grant.json");
  const auto ledger = verified_terminal_family_ledger(work,queue_batch);
  check(dump(ledger) == dump(freeze["digest_ordinary"]["terminal_ledger"]),
        "Cumulative digest return is outside the original terminal queue");
  const auto qualified = load(qualification / "evidence/family-batch/qualification.json");
  auto approved = array();
  for (const auto &row : qualified["members"])
    approved.append(object({{"capability",row["capability"]},{"contract_sha256",row["contract_sha256"]},
                            {"scope_sha256",row["scope_sha256"]}}));
  check(approved == decision["qualified_members"] && approved.size() == source["members"].size(),
        "Cumulative digest selection differs from the reviewed member set");

  auto delta = original;
  delta.baseline = parent_manifest;
  delta.cumulative_import = decision;
  delta.selection_pin = authority["sha256"].asString();
  delta.approval["parent_sha256"] = typed["catalog"]["sha256"];
  delta.approval["qualification_sha256"] = digest_return["package"]["sha256"];
  delta.approval["authority_sha256"] = authority["sha256"];
  delta.approval["scope"] = decision["scope"];
  delta.approval["queue"] = work.string();
  delta.overlay.erase(selection_member);
  delta.overlay.erase(approval_member);
  delta.overlay.erase("evidence/reviewed-local-family-registry.json");
  delta.overlay[cumulative_record] = decision_text;
  delta.overlay["evidence/cumulative-digest-import/source-export.json"] = bytes(Path(decision["digest_export_receipt"]["path"].asString()));
  delta.overlay["evidence/cumulative-digest-import/parent-manifest.json"] = bytes(parent / "manifest.json");
  delta.overlay["evidence/cumulative-digest-import/source-manifest.json"] = bytes(digest_source / "manifest.json");

  auto cards = load(parent / "bundle/catalog.json"), components = load(parent / "bundle/components.json"),
       raw = load(parent / definitions), contracts = load(parent / "contracts.json"),
       ports = load(parent / "semantic-ports.json"), registry = load(parent / qualified_registry),
       vocabulary = load(parent / "semantic-vocabulary.json");
  const auto additions = load(digest_source / definitions), source_cards = load(digest_source / "bundle/catalog.json"),
       source_components = load(digest_source / "bundle/components.json"), source_contracts = load(digest_source / "contracts.json"),
       source_ports = load(digest_source / "semantic-ports.json"),
       source_registry = load(digest_source / qualified_registry);
  delta.exact_document = load(parent / qualified_records);
  delta.semantic_review = load(parent / reviewed_family_semantics);
  const auto new_semantics = original.semantic_review;
  auto archived = load(digest_source / qualified_records)["records"];
  for (const auto &member : delta.identities) {
    const auto id = member["key"]["binding_id"], component = member["key"]["component_id"];
    const auto name = id.asString();
    append_row(cards,by_id(source_cards,"id",component),"id");
    append_row(components,by_id(source_components,"id",component),"id");
    append_row(raw["providers"],by_id(additions["providers"],"id",id),"id");
    check(!raw["outcomes"].isMember(name) && !delta.semantic_review.isMember(name),
          "Digest import collides with a parent semantic binding");
    raw["outcomes"][name] = additions["outcomes"][name];
    const auto contract = by_id(source_contracts,"provider_id",component);
    append_row(contracts,contract,"provider_id");
    for (const auto &port : source_ports)
      if (port["binding"] == id && port["contract_hash"] == member["contract_sha256"])
        ports.append(port);
    const auto entry = std::find_if(archived.begin(),archived.end(),[&](const J &row){return row["binding"] == member;});
    check(entry != archived.end(),"Missing exact digest archive in reviewed source");
    delta.exact_document["records"].append(*entry);
    const auto source_id = contract["source"]["id"];
    const auto source_row = by_id(source_registry["sources"],"id",source_id);
    const auto prior = by_id(registry["sources"],"id",source_id);
    if (prior.isNull())
      append_row(registry["sources"],source_row,"id");
    else
      check(prior == source_row,"Digest import would replace an inherited source");
    delta.semantic_review[name] = new_semantics[name];
    extend_family_vocabulary(vocabulary,new_semantics[name]["facts"]);
  }
  auto reviews = load(parent / "bundle/reviews.json");
  reviews["catalog"] = cards;
  for (const auto &[name,value] : std::map<std::string,J>{{"bundle/catalog.json",cards},{"bundle/components.json",components},
      {definitions,raw},{"bundle/reviews.json",reviews},{"contracts.json",contracts},{"semantic-ports.json",ports},
      {"semantic-vocabulary.json",vocabulary},{qualified_registry,registry},{qualified_records,delta.exact_document},
      {reviewed_family_semantics,delta.semantic_review}})
    delta.overlay[name] = dump(value);
  delta.approval["semantic_evidence_sha256"] = sha(dump(delta.semantic_review));
  for (const auto &[name,data] : delta.overlay)
    if (parent_manifest["files"].isMember(name) && parent_manifest["files"][name] != sha(data)) {
      check(name == definitions || name == "bundle/catalog.json" || name == "bundle/components.json" ||
            name == "bundle/reviews.json" || name == "contracts.json" || name == "semantic-ports.json" ||
            name == "semantic-vocabulary.json" || name == qualified_registry ||
            name == qualified_records || name == reviewed_family_semantics,
            "Digest import would replace an inherited witness: " + name);
    }
  return {delta,parent,authority,guarded,typed};
}

J cumulative_digest_completion(const Path &work, const J &queue_batch, bool publish, bool terminal) {
  const auto registry = family_launch_registry();
  const auto proposal = queue_batch["proposal_sha256"].asString();
  const auto authority = registry["cumulative_digest_returns"][proposal];
  if (authority.isNull() || !terminal)
    return {};
  check(queue_batch["development_controls"] == false,
        "Cumulative return requires a terminal approved digest queue");
  const auto plan = prepare_cumulative_digest(authority,work,queue_batch);
  const auto destination = runs / ("v5-cumulative-digest-" + authority["sha256"].asString());
  check_corpus(destination);
  const auto verify_child = [&](const Path &directory, bool sealing) {
    const auto package = directory / "package", final_package = destination / "package";
    const auto pin = digest(package / "manifest.json");
    const auto verified = readback(plan.parent,package,pin,plan.delta);
    const auto manifest = load(package / "manifest.json");
    check_typed_lookup(package,pin,plan.typed);
    const auto guard_manifest = load(Path(plan.guarded["catalog"]["path"].asString()) / "manifest.json");
    const auto guard_ids = check_guarded_members(package,manifest,guard_manifest);
    const auto view = manifest["interfaces"]["conditional_bindings"];
    const auto conditional_pin = manifest["files"][conditional_records];
    const auto guarded_receipt = object({{"schema","unllm.conditional-family-return-receipt/1"},{"status","verified"},
        {"manifest_sha256",pin},{"conditional_bindings_sha256",conditional_pin},{"lineage",view},
        {"conditional_members",guard_ids.size()},{"source_return",plan.guarded["handoff"]},
        {"decision_sha256",authority["sha256"]},{"production_activation",false}});
    const auto guarded_handoff = object({{"schema","unllm.conditional-family-queue-return/1"},{"status","verified"},
        {"package",final_package.string()},{"manifest_sha256",pin},{"receipt",(destination / "receipt.json").string()},
        {"receipt_sha256",sha(dump(guarded_receipt))},{"conditional_bindings",(final_package / conditional_records).string()},
        {"conditional_bindings_sha256",conditional_pin},{"origin",plan.guarded["origin"]},
        {"decision_sha256",authority["sha256"]},{"production_activation",false}});
    const auto review_bytes = bytes(directory / "catalog-review.json");
    const auto stage = parse(review_bytes);
    check(stage["members"] == verified["members"] && stage["manifest_sha256"] == pin &&
          dump(stage["memberships"]) == dump(verified["memberships"]) && stage["production_activation"] == false,
          "Cumulative receipt differs from reviewed stage");
    const auto handoff = object({{"schema","unllm.cumulative-digest-queue-return/1"},{"status","verified"},
        {"catalog",object({{"path",final_package.string()},{"sha256",pin}})},{"parent",plan.typed["catalog"]},
        {"authority",authority},{"source",plan.delta.cumulative_import["digest_source"]},
        {"catalog_review",object({{"path",(destination / "catalog-review.json").string()},{"sha256",sha(review_bytes)}})},
        {"conditional_return",object({{"path",(destination / "conditional-handoff.json").string()},
            {"sha256",sha(dump(guarded_handoff))}})},
        {"conditional_receipt",object({{"path",(destination / "receipt.json").string()},
            {"sha256",sha(dump(guarded_receipt))}})},
        {"typed_reader",plan.typed["record"]},{"typed_query",plan.typed["query"]},
        {"guarded_bindings",guard_ids},{"members",verified["members"]},
        {"queue",work.string()},{"candidate_attempts_this_export",0},{"production_activation",false}});
    for (const auto &[name,data] : std::map<std::string,J>{{"receipt.json",guarded_receipt},
        {"conditional-handoff.json",guarded_handoff},{"handoff.json",handoff}})
      if (sealing)
        write(directory / name,data);
      else
        check(bytes(directory / name) == dump(data),"Cumulative return witness changed: " + name);
    return handoff;
  };
  check(!fs::is_symlink(destination),"Unsafe cumulative return path");
  if (fs::exists(destination))
    return verify_child(destination,false);
  if (!publish)
    return object({{"status","awaiting_reviewed_export"},{"authority",authority}});
  const auto pending = fresh_run("v5-cumulative-digest-staging");
  stage_in(plan.parent,plan.delta,pending);
  fs::rename(pending / "receipt.json",pending / "catalog-review.json");
  const auto handoff = verify_child(pending,true);
  for (const auto *name : {"qualified-query","tantivy-query","category-query"})
    fs::remove(pending / name);
  (void)pinned_return_file(authority);
  run({"sync","-f",pending});
  fs::rename(pending,destination);
  run({"sync","-f",destination});
  return handoff;
}
} // namespace

namespace {
void verify_frame_values(const J &source, const J &tests, const J &report, const J &job) {
  const auto &seen = report["observations"];
  check(dump(tests) == dump(frame_ordinary_cases(source,job)) &&
        seen.size() == tests.size() && report["ordinary_complete"] == 1 &&
        report["baseline_complete"] == 0 && report["exact_removal_complete"] == 0 &&
        report["call"] == job["task"]["call"],"Frame ordinary evidence is incomplete");
  for (Json::ArrayIndex i = 0; i < tests.size(); ++i) {
    const auto &test = tests[i], &observation = seen[i];
    const auto bytes = QByteArray::fromHex(QByteArray::fromStdString(test["hex"].asString()));
    check(observation["name"] == test["name"] && observation["input_sha256"] == sha(bytes.toStdString()) &&
          (test["refuse"].asBool() ?
           observation["exit"] == 1 && observation["destination_preserved"] == true :
           observation["exit"] == 0 && dump(observation["value"]) == dump(test["expected"])),
          "Frame ordinary result differs from its frozen oracle");
  }
}

J frame_contract(const Path &draft, const J &review, const J &job, const J &raw, const Path &archive) {
  const auto &source = review["source"], &task = job["task"];
  const std::string header = "headers/" + raw["header"].asString();
  auto claims = object();
  const auto claim = [&](const char *field, const char *status,const J &detail, const J &evidence) {
    claims[field] = object({{"status",status},{"detail",detail},{"evidence",evidence}});
  };
  for (const auto *field : {"formal_predicates","mathematical_properties","invariants","state_protocol",
                           "concurrency","thread_affinity","specification_question"})
    claim(field,"unknown","No separately established claim in this scope.",array());
  claim("preconditions","declared","Local byte input of at most 4096 bytes; skippable first frame excluded.",array({"scope.json"}));
  claim("refinements","observed","Numeric payload appears only with the known tag.",array({"integration.json","scope.json"}));
  claim("ownership","declared","Input is read into caller-owned bounded storage; output is a new metadata document.",array({"scope.json"}));
  claim("upstream_usage","declared",job["symbol"],array({"scope.json"}));
  claim("postconditions","observed",task["meaning"],array({"standalone.json","integration.json"}));
  claim("effects","observed","Guard controls preserved the existing destination or left it absent.",array({"integration.json"}));
  constexpr auto level = "ordinary-emission-tested";
  return object({{"schema","unllm.brick-contract/1"},{"vocabulary","unllm.brick-vocabulary/1"},
      {"capability_id",task["id"]},{"provider_id",raw["brick"]},{"legacy_brick",raw["brick"]},
      {"description",task["meaning"]},{"primary_family","files_storage"},
      {"facets",object({{"technical_hierarchy",array({"files_storage"})},
          {"application",array({"compressed file inspection"})},{"construction_role",array({"transform"})},
          {"abstraction",array({"first standard frame"})},{"implementation_form",array({"public API invocation adapter"})},
          {"platform",array({"Linux x86_64"})},{"dependencies",array({"signed Zstandard 1.5.7-2","Qt6Core","C++20"})},
          {"resources",array({"4096 input bytes maximum"})},{"license",array({"BSD-3-Clause OR GPL-2.0-only"})},
          {"qualification",array({level})}})},
      {"interface",object({{"callable",raw["call"]},{"structural_input",raw["from"]},{"structural_output",raw["to"]},
          {"semantic_input","Bounded standard Zstandard frame bytes"},{"semantic_output",task["meaning"]},
          {"parameters",object()}})},
      {"claims",claims},{"source",object({{"id","zstd"},{"revision","1.5.7-2"},{"archive_sha256",source["package"]["sha256"]},
          {"implementation_sha256",digest(draft / header)},{"header",header},
          {"source_registry_sha256",digest(archive / "sources.json")}})},
      {"fingerprint",object({{"suite_sha256",digest(archive / "spec.json")},
          {"observations_sha256",digest(archive / "integration.json")},{"scope","Pinned signed runtime, independent byte oracle and normal emitted program"}})},
      {"property_signature",array({"effects","postconditions","refinements"})},
      {"qualification",object({{"level",level},{"independent","standalone.json"},{"integration","integration.json"},
          {"scope","Local tagged metadata and isolated additive review; no decompression or payload validation"}})}});
}

void verify_frame_authority(const J &review) {
  const auto &ref = review["decision"];
  const auto grant = reviewed_release_decision(pinned_projection_input(ref),ref["sha256"].asString(),
      "frame_ordinary_qualification","unllm.evaluator-frame-ordinary-qualification-decision/1");
  const auto proposal = load(pinned_projection_input(grant["proposal"]));
  check(review["schema"] == frame_profile && review["parent"] == grant["parent"] &&
        review["proposal"] == grant["proposal"] && review["terminal_evidence"] == grant["terminal_evidence"] &&
        review["contract"] == grant["contract"] && review["source"] == proposal["source"] &&
        review["jobs"].size() == grant["members"].size() && review["production_activation"] == false,
        "Frame stage crossed its approved source, parent or resource scope");
  const auto terminal = load(pinned_projection_input(grant["terminal_evidence"]));
  for (Json::ArrayIndex i = 0; i < review["jobs"].size(); ++i) {
    const auto &job = review["jobs"][i], &terminal_job = terminal["operations"][i];
    check(job["job"] == grant["members"][i] && terminal_job["job"] == job["job"] &&
          job["standalone"] == terminal_job["result"] && job["declaration"] == terminal_job["candidate"],
          "Frame stage exchanged a standalone qualification");
    (void)pinned_projection_input(job["standalone"]);
  }
}

void preserved_frame_interfaces(const Path &parent, const Path &package, const J &manifest,
                                const J &baseline, const std::string &pin) {
  const auto original = load(parent.parent_path() / "handoff.json");
  const auto query = load(pinned_return_file(original["typed_query"]));
  check(original["catalog"]["path"] == parent.string() &&
        original["catalog"]["sha256"] == digest(parent / "manifest.json") &&
        lookup_reviewed_typed_reader(package,pin,query) == array({original["typed_reader"]}),
        "Frame qualification changed the existing typed SQLite view");
  (void)check_guarded_members(package,manifest,baseline);
}

J rebind_guard(const Path &pending, const Path &package, const std::string &pin, const J &previous,
               const J &receipt_reference, const J &decision_pin) {
  auto guard = load(pinned_return_file(previous));
  auto receipt = load(pinned_return_file(receipt_reference));
  check(guard["receipt_sha256"] == receipt_reference["sha256"] &&
        guard["receipt"] == receipt_reference["path"] && guard["manifest_sha256"] == receipt["manifest_sha256"],
        "Conditional return did not bind its exact prior receipt");
  const auto directory = package.parent_path();
  receipt["manifest_sha256"] = pin;
  receipt["source_return"] = previous;
  receipt["decision_sha256"] = decision_pin;
  guard["package"] = package.string();
  guard["manifest_sha256"] = pin;
  guard["receipt"] = (directory / "receipt.json").string();
  guard["receipt_sha256"] = sha(dump(receipt));
  guard["decision_sha256"] = decision_pin;
  guard["conditional_bindings"] = (package / conditional_records).string();
  write(pending / "receipt.json",receipt);
  write(pending / "conditional-handoff.json",guard);
  return object({{"path",(directory / "conditional-handoff.json").string()},{"sha256",sha(dump(guard))}});
}

J frame_guard(const Path &parent, const Path &pending, const Path &package, const std::string &pin, const J &review) {
  const auto previous = load(parent.parent_path() / "handoff.json");
  return rebind_guard(pending,package,pin,previous["conditional_return"],previous["conditional_receipt"],
                      review["decision"]["sha256"]);
}
} // namespace

J publish_frame_ordinary(const Path &parent, const Path &work, const J &review) {
  verify_frame_authority(review);
  const Path prepared = review["prepared"].asString(), draft = prepared / "bundle";
  const auto &source = review["source"];
  Batch batch;
  batch.baseline = load(parent / "manifest.json");
  require_views(parent,batch.baseline);
  batch.frame_import = review;
  batch.identities = array();
  batch.connectors = object();
  batch.selection["members"] = object();
  batch.selection_pin = review["decision"]["sha256"].asString();
  batch.semantic_review = load(parent / reviewed_family_semantics);
  batch.approval = object({{"parent_sha256",review["parent"]["sha256"]},
      {"qualification_sha256",review["terminal_evidence"]["sha256"]},{"authority_sha256",batch.selection_pin},
      {"semantic_evidence_sha256",digest(parent / reviewed_family_semantics)},{"scope",review["contract"]}});
  auto registry = load(parent / qualified_registry);
  batch.exact_document = load(parent / qualified_records);
  auto contracts = load(parent / "contracts.json"), ports = load(parent / "semantic-ports.json");
  const auto source_entry = object({{"id","zstd"},{"revision","1.5.7-2"},{"sha256",source["package"]["sha256"]},
      {"signer",source["signer"]},{"license","BSD-3-Clause OR GPL-2.0-only"},
      {"scope","reviewed local standard-frame metadata only"}});
  append_row(registry["sources"],source_entry,"id");
  const auto stage = work / "stage";
  const auto pending = fresh_run("v5-frame-ordinary-publication");
  const auto archives = pending / "proof";
  for (const auto &job : review["jobs"]) {
    const auto id = job["task"]["id"].asString(), name = job["job"].asString();
    const auto checked = prepared / name;
    const auto archive = archives / name;
    const auto integration = load(checked / "integration.json");
    const auto tests = load(checked / "cases.json");
    verify_frame_values(source,tests,integration,job);
    const auto &raw = integration["raw"];
    auto exact = file_binding_identity(raw,draft);
    check(exact["header_sha256"] == integration["header_sha256"] &&
          integration["runtime_sha256"] == source["runtime"]["sha256"],"Frame emitter crossed header or runtime identity");
    const auto header = "headers/" + exact["header"].asString();
    save(archive / "original" / header,bytes(draft / header));
    save(archive / "LICENSE",bytes(pinned_projection_input(source["license"])));
    write(archive / "sources.json",object({{"schema","unllm.source-registry/1"},{"sources",array({source_entry})}}));
    for (const auto *file : {"standalone.json","integration.json","resolved-runtime.txt","goal.json"})
      save(archive / file,bytes(checked / file));
    for (const auto *file : {"main.cpp","component.hpp"})
      save(archive / "emission" / file,bytes(checked / "ordinary" / file));
    save(archive / "spec.json",bytes(checked / "cases.json"));
    write(archive / "environment.json",object({{"toolchain",review["toolchain"]},{"runtime",source["runtime"]},
        {"closure",source["dependency_pins"]},{"signed_header",source["archive_header"]}}));
    write(archive / "scope.json",object({{"schema",frame_profile},{"declaration",job["declaration"]},
        {"contract",review["contract"]},{"unit",job["unit"]},{"field",job["field"]},{"raw",raw},
        {"native_source",source},{"decision",review["decision"]}}));
    write(archive / "tested-programs.json",object({{"verdict","passed"},{"programs_sha256",object({
        {"direct",load(archive / "standalone.json")["program_sha256"]},{"ordinary",integration["program_sha256"]}})},
        {"integration_sha256",digest(archive / "integration.json")},{"standalone_sha256",digest(archive / "standalone.json")},
        {"environment_sha256",digest(archive / "environment.json")},{"spec_sha256",digest(archive / "spec.json")}}));
    const auto contract = frame_contract(draft,review,job,raw,archive);
    validate(contract,load(parent / "contract.schema.json"));
    write(archive / "contract.json",contract);
    exact["contract_sha256"] = digest(archive / "contract.json");
    exact["qualification"] = contract["qualification"]["level"];
    const auto entry = seal_exact_archive(archive,batch,exact,object({
        {"catalog_sha256",review["parent"]["sha256"]},{"source_stage_sha256",review["terminal_evidence"]["sha256"]},
        {"scope",frame_profile}}));
    batch.exact_document["records"].append(entry);
    batch.identities.append(exact);
    batch.selection["members"][id] = exact["contract_sha256"];
    contracts.append(contract);
    for (const auto &port : semantic_ports(contract,raw,J()))
      ports.append(port);
    batch.overlay["bundle/" + header] = bytes(draft / header);
    batch.frame_import["members"].append(entry);
  }
  for (const auto *member : {"catalog.json","components.json","providers/contracts.json","reviews.json"})
    batch.overlay["bundle/" + std::string(member)] = bytes(draft / member);
  batch.overlay[qualified_registry] = dump(registry);
  batch.overlay[qualified_records] = dump(batch.exact_document);
  batch.overlay["contracts.json"] = dump(contracts);
  batch.overlay["semantic-ports.json"] = dump(ports);
  batch.overlay[frame_record] = dump(batch.frame_import);
  stage_in(parent,batch,pending);
  fs::rename(pending / "receipt.json",pending / "catalog-review.json");
  const auto package = stage / "package", built = pending / "package";
  const auto manifest = load(built / "manifest.json");
  const auto pin = digest(built / "manifest.json");
  preserved_frame_interfaces(parent,built,manifest,batch.baseline,pin);
  for (const auto *helper : {"qualified-query","tantivy-query","category-query"})
    fs::remove(pending / helper);
  const auto guard = frame_guard(parent,pending,package,pin,review);
  const auto handoff = object({{"schema","unllm.frame-metadata-return/1"},{"status","verified"},
      {"catalog",object({{"path",package.string()},{"sha256",pin}})},
      {"parent",review["parent"]},{"decision",review["decision"]},{"members",batch.frame_import["members"]},
      {"ordinary_review",object({{"path",(package / frame_record).string()},{"sha256",manifest["files"][frame_record]}})},
      {"conditional_return",guard},{"attempts_this_invocation",batch.identities.size()},
      {"standalone_replays",0},{"production_activation",false}});
  write(pending / "handoff.json",handoff);
  fs::remove_all(archives);
  run({"sync","-f",pending});
  fs::rename(pending,stage);
  run({"sync","-f",stage});
  return handoff;
}

J verify_frame_ordinary_catalog(const Path &package, const J &manifest) {
  const auto review = load(project_file(package,frame_record));
  verify_frame_authority(review);
  const auto parent = Path(review["parent"]["path"].asString());
  const auto baseline = checked_local_inventory(review["parent"]);
  const auto view = manifest["interfaces"][frame_view];
  check(view == object({{"version",frame_profile},{"record",frame_record},{"parent_sha256",review["parent"]["sha256"]},
      {"decision_sha256",review["decision"]["sha256"]}}) &&
      review["jobs"].size() == review["members"].size(),"Invalid frame ordinary interface");
  auto interfaces = manifest["interfaces"];
  interfaces.removeMember(frame_view);
  check(interfaces == baseline["interfaces"],"Frame package changed inherited interfaces");
  const auto &files = manifest["files"];
  const auto &inherited = baseline["files"];
  const std::set<std::string> registrations{definitions,"bundle/catalog.json","bundle/components.json","bundle/reviews.json",
      "contracts.json","semantic-ports.json",qualified_records,qualified_registry};
  for (const auto &file : inherited.getMemberNames())
    if (!registrations.contains(file) && !rebuilt(file,true))
      check(files[file] == inherited[file],"Frame package changed inherited evidence: " + file);
  const auto intact = [&](const char *name, size_t additions) {
    auto current = load(package / name);
    const auto old = load(parent / name);
    check(current.isArray() && current.size() == old.size() + additions,
          "Frame package has an inconsistent catalog delta: " + std::string(name));
    current.resize(old.size());
    check(dump(current) == dump(old),"Frame package changed inherited rows: " + std::string(name));
  };
  intact("bundle/catalog.json",review["jobs"].size());
  intact("bundle/components.json",review["jobs"].size());
  intact("contracts.json",review["jobs"].size());
  intact("semantic-ports.json",2*review["jobs"].size());
  auto exact = load(parent / qualified_records);
  J ids = array();
  for (const auto &contract : load(parent / "contracts.json"))
    ids.append(contract["capability_id"]);
  for (const auto &contract : load(parent / "class-contracts.json"))
    ids.append(contract["provider_id"]);
  const auto defs = load(package / definitions);
  auto prior = registration(defs);
  const auto old = registration(load(parent / definitions));
  check(prior["providers"].size() == old["providers"].size() + review["jobs"].size(),
        "Frame package did not add exactly its approved raw bindings");
  auto records = array();
  for (Json::ArrayIndex i=0; i<review["jobs"].size(); ++i) {
    const auto &job = review["jobs"][i], &entry = review["members"][i], &binding = entry["binding"];
    const auto id = job["task"]["id"].asString();
    const auto contract_path = project_file(package,entry["contract"].asString());
    const auto archive = contract_path.parent_path();
    const auto contract = load(contract_path);
    const auto report = load(archive / "integration.json");
    verify_frame_values(review["source"],load(archive / "spec.json"),report,job);
    auto raw = file_binding_identity(by_id(defs["providers"],"id",id),package / "bundle");
    raw["contract_sha256"] = digest(contract_path);
    raw["qualification"] = "ordinary-emission-tested";
    check(raw == binding && contract["capability_id"] == id &&
          contract["source"]["implementation_sha256"] == raw["header_sha256"] && raw["call"] == job["task"]["call"] &&
          load(archive / "scope.json")["contract"] == review["contract"] &&
          load(archive / "scope.json")["unit"] == job["unit"] &&
          digest(archive / "standalone.json") == job["standalone"]["sha256"].asString() &&
          report["runtime_sha256"] == review["source"]["runtime"]["sha256"],
          "Frame archived qualification does not match its exact raw/header/contract identity");
    const auto local_manifest = load(archive / "manifest.json");
    auto actual = tree_hashes(archive);
    actual.removeMember("manifest.json");
    check(entry["manifest_sha256"] == digest(archive / "manifest.json") &&
          local_manifest["files"] == actual && local_manifest["binding_id"] == binding["logical_id"] &&
          local_manifest["catalog_sha256"] == review["parent"]["sha256"],
          "Frame archive seal does not match its exact binding and approved parent");
    validate(contract,load(package / "contract.schema.json"));
    verify_binding_records(archive,array({binding}));
    exact["records"].append(entry);
    ids.append(id);
    prior["outcomes"].removeMember(id);
  }
  prior["providers"].resize(old["providers"].size());
  check(dump(prior) == dump(old),"Frame package changed unselected provider registrations");
  check(dump(exact) == dump(load(package / qualified_records)),"Frame package changed inherited exact bindings");
  for (const auto &entry : exact["records"])
    records.append(entry["binding"]);
  verify_exact_binding_table(package / "contracts.sqlite",records);
  verify_qualified_categories(package,load(parent / qualified_parent),exact["records"],
      qualified_category_interface(),category_discovery_interface());
  const auto pin = digest(package / "manifest.json");
  preserved_frame_interfaces(parent,package,manifest,baseline,pin);
  return ids;
}
namespace {
J bulk_source_row(const J &source) {
  return object({{"id",source["package"]},{"revision",source["version"]},{"sha256",source["archive"]["sha256"]},
      {"signer",source["signer"]},{"license",source["licenses"]},{"scope","isolated signed corpus batch"}});
}

J standard_program_rows(const Path &package) {
  if (!fs::is_regular_file(package/"standard-programs.json")) return array();
  const auto projection=load(package/"standard-programs.json");
  check(projection["schema"]=="unllm.standard-program-bindings/1" && projection["bindings"].isArray(),
        "Expected standard program binding projection");
  return projection["bindings"];
}

J standard_program_row(const J &candidate,const J &binding) {
  auto row=candidate["standard_program"];
  for (const auto *key : {"logical_id","binding_sha256","contract_sha256"})
    row[key]=binding[key];
  return row;
}

std::string standard_runtime_file(const J &candidate,const std::string &name) {
  const auto &runtime=candidate["standard_program"]["runtime"];
  const auto &shared=runtime["shared_files"];
  if (std::ranges::any_of(shared,[&](const J &entry){return entry==name;}))
    return "bundle/runtime/standard-libraries/"+runtime["files"][name].asString()+"/"+name;
  return "bundle/runtime/standard-programs/"+runtime["files"]["part.so"].asString()+"/"+name;
}

J bulk_contract(const J &candidate,const J &identity,const J &record,const J &direct,
                const Path &proof,const std::string &file) {
  auto claims=object();
  const auto claim = [&](const char *name,const char *status,const J &description,const J &evidence) {
    claims[name]=object({{"status",status},{"detail",description},{"evidence",evidence}});
  };
  for (const auto *field : {"formal_predicates","mathematical_properties","invariants","state_protocol",
                            "concurrency","thread_affinity","specification_question"})
    claim(field,"unknown","No separately established claim in the bounded profile.",array());
  const bool unicode=candidate["profile"]["id"] == "unicode-binary";
  const bool mpfr=candidate["profile"]["id"] == "mpfr-rounded";
  const bool stdlib=candidate["profile"]["id"] == stdlib_bulk_profile;
  const bool gsl=candidate["profile"]["id"] == gsl_bulk_profile;
  const bool boxed=candidate["profile"]["id"] == boxed_profile;
  const bool native_file=candidate["profile"]["id"] == native_file_profile;
  const bool program=boxed || native_file || candidate["profile"]["id"] == json_program_profile ||
      candidate["profile"]["id"] == corpus_program_profile;
  const bool native=candidate["profile"]["id"] == "native-abi-batch" || stdlib || gsl;
  const bool numeric=mpfr || candidate["profile"]["id"] == "gmp-integer";
  const auto method=candidate["profile"]["method"].asString();
  const bool owned_sequence=method=="stdlib_sequence" && candidate["profile"]["layout"]["name"]!="includes";
  const auto category=boxed || numeric || gsl || method=="math" || method=="complex" ? "mathematics_science" : unicode || native ? "algorithms" : "files_storage";
  const auto &source=candidate["source"];
  const auto &native_description=candidate["declaration"]["profile"];
  std::string stdlib_observations;
  if (stdlib) {
    std::set<std::string> parts;
    for (const auto &row : candidate["native_cases"])
      for (const auto &value : row["expected"])
        parts.insert(value["path"].asString()+" ("+value["kind"].asString()+")");
    stdlib_observations=join(Strings(parts.begin(),parts.end()),", ");
    check(!stdlib_observations.empty(),"STL contract lacks independent observable roles");
  }
  const auto numeric_input = [&] {
    if (mpfr) {
      Strings roles;
      for (const auto &role : native_description["operand_roles"])
        roles.push_back(role["manual_name"].asString()+" ("+role["domain"].asString()+")");
      return "JSON object at most 512 bytes with ordered finite dyadic operands, precision 2 through 32 and one of five "
          "reviewed rounding modes. Ordered roles are "+join(roles,", ")+". The callable requires a wide thread-local "
          "exponent environment and rejects inputs outside its expression domain.";
    }
    return "JSON array of canonical decimal strings, at most 128 bytes. Ordered input roles are " +
        join(strings(native_description["input_roles"]),", ") + ". Input domains are " + join(strings(native_description["input_domains"]),", ") +
        ". The callable guard is " + native_description["eligibility_guard"].asString() + ".";
  };
  const auto numeric_output = [&] {
    if (mpfr)
      return std::string("Returns one exact normalized dyadic encoding of the rounded result and the signed inexact direction. ")+
          native_description["normalized_supplier_claim"].asString();
    const auto rounding = native_description["rounding"].asString();
    return "Ordered JSON array of canonical decimal strings. The result roles are " +
        join(strings(native_description["result_roles"]),", ") + "." +
        (rounding.empty() ? std::string{} : " The rounding rule is " + rounding + ".");
  };
  claim("preconditions","declared",program ? candidate["profile"]["scope"].asString() :
        owned_sequence ? "At most 64 requests per file. "+candidate["profile"]["scope"].asString() :
        stdlib ? "At most 64 invocation records with ordered arguments, up to three owned array slots of 64 cells, "
        "checked iterator extents, defined reads, operation-specific prerequisites and fixed callback semantics. "
        "Byte-string arguments use exact hexadecimal octets. "+candidate["profile"]["scope"].asString() :
        native ? "A bounded JSON array of invocation arguments. "+candidate["profile"]["scope"].asString() :
        numeric ? numeric_input() :
        unicode ? "One Unicode scalar as a JSON integer, at most 64 input bytes." :
        "At most 4096 input bytes with a fixed checksum seed.",array({"scope.json"}));
  claim("postconditions","observed",candidate["description"],array({"standalone.json","integration.json"}));
  claim("refinements","observed",native_file ? "Ordered output values matched the independently pinned native file cases." :
        boxed ? "The signed program descriptor matched independent typed rows with a bounded binary64 comparison." :
        program ? "The extracted entry matched the independently pinned byte relation on the measured inputs." :
        stdlib ? "The frozen signed assertions cover these ordered projections: "+stdlib_observations+"." :
        gsl ? "Returns finite binary64 values as exact bit strings. The scored tuples match the independent "
              "reference tolerance and original signed tolerance when an upstream numerical assertion is present." :
        native ? "Each ordered result matched its independent signed reference under the declared comparator." :
        numeric ? numeric_output() :
        unicode ? "Returns the independent Unicode 17.0 binary property value as JSON boolean." :
        "Returns the independently calculated unsigned 32-bit checksum as JSON integer.",array({"standalone.json","integration.json"}));
  claim("effects","observed",native ? "The frozen cases preserved the source input and produced a separate ordered output." :
        "Out-of-scope inputs preserved the existing output in observed refusal controls.",array({"integration.json"}));
  claim("ownership","declared","Each invocation owns transient input storage and publishes a separate output.",array({"scope.json"}));
  if (owned_sequence)
    claim("state_protocol","declared","Each request owns a fresh sequence. Each successful call advances its logical generation. "
          "Offsets are resolved against the current receiver within that request, before the call.",array({"scope.json"}));
  if (mpfr)
    claim("state_protocol","declared","The adapter uses distinct initialized result and operand cells, requires thread-local state "
          "and restores the incoming MPFR flags on exit.",array({"scope.json","original/"+file}));
  claim("upstream_usage","declared",candidate["declaration"]["symbol"],array({"scope.json"}));
  J application;
  if (native_file) {
    const auto &signature = candidate["standard_program"]["signature"];
    // The exact upstream name stays in the scoped evidence and program projection.
    // Operators and namespaced identifiers do not name application categories.
    application = signature["schema"] == "unllm.relational-sql-signature/1"
        ? (signature["kind"] == "aggregate" ? "SQL aggregate operations" : "SQL scalar operations")
        : "Standard program operations";
  } else if (program && !boxed)
    application = candidate["semantics"]["operation"];
  constexpr auto level="ordinary-emission-tested";
  return object({{"schema","unllm.brick-contract/1"},{"vocabulary","unllm.brick-vocabulary/1"},
      {"capability_id",candidate["operation"]},{"provider_id",record["brick"]},{"legacy_brick",record["brick"]},
      {"description",candidate["description"]},{"primary_family",category},
      {"facets",object({{"technical_hierarchy",array({category,boxed ? "spreadsheet_formulas" : program ? "file_transformations" : native ? method : mpfr ? "rounded_arithmetic" : numeric ? "integer_arithmetic" : unicode ? "text_processing" : "checksums"})},
          {"application",array({boxed ? candidate["boxed"]["operation"] : program ? application : native ? "Native "+method+" operations" : mpfr ? "Rounded numeric computations" : numeric ? "Integer computations" : unicode ? "Unicode classification" : "file checksums"})},
          {"construction_role",array({"transform"})},{"abstraction",array({native ? "bounded native invocation batch" : mpfr ? "bounded dyadic operands" : numeric ? "bounded integer operands" : unicode ? "Unicode scalar" : "byte file"})},
          {"implementation_form",array({program ? "extracted program source module" : "generated public API invocation adapter"})},{"platform",array({"Linux x86_64"})},
          {"dependencies",mpfr ? array({source["package"],"gmp","Qt6Core"}) : array({source["package"],"Qt6Core"})},{"resources",array({"bounded file input"})},
          {"license",source["licenses"]},{"qualification",array({level})}})},
      {"interface",object({{"callable",record["call"]},{"structural_input",record["from"]},{"structural_output",record["to"]},
          {"semantic_input",boxed ? "Ordered bounded typed spreadsheet arguments by row" :
              program ? candidate["semantics"]["input_role"].asString() :
              owned_sequence ? "A fresh owned integer sequence and ordered generation-bound mutation arguments and projections" :
              stdlib ? "Ordered JSON arguments, checked array slots and requested projections" :
              gsl ? "Ordered reviewed argument tuples using lowercase binary64 bit strings and exact integer arguments" :
              native ? "JSON array of bounded "+method+" call arguments" : mpfr ? "bounded dyadic operands, precision and rounding as JSON object" : numeric ? "bounded signed-64 decimal-string operands as JSON array" : unicode ? "JSON Unicode scalar" : "bounded byte file"},
          {"semantic_output",boxed ? "Ordered independently checked scalar or spreadsheet error results" :
              program ? candidate["semantics"]["output_role"].asString() :
              stdlib ? "Ordered JSON projections including "+stdlib_observations :
              gsl ? "Ordered finite binary64 results encoded as lowercase bit strings" :
              native ? "ordered JSON array of native "+method+" results" : mpfr ? "rounded dyadic result and signed inexact direction as JSON object" : numeric ? "ordered decimal-string results as JSON array" : unicode ? "JSON Boolean property" : "JSON unsigned checksum"},{"parameters",object()}})},
      {"claims",claims},{"source",object({{"id",source["package"]},{"revision",source["version"]},
          {"archive_sha256",source["archive"]["sha256"]},{"implementation_sha256",identity["header_sha256"]},
          {"header",file},{"source_registry_sha256",digest(proof / "sources.json")}})},
      {"fingerprint",object({{"suite_sha256",digest(proof / "spec.json")},{"observations_sha256",direct["behavior_sha256"]},
                             {"scope","Independent bounded behavior profile and ordinary exact emission"}})},
      {"property_signature",array({"effects","postconditions","refinements"})},
      {"qualification",object({{"level",level},{"independent","standalone.json"},{"integration","integration.json"},
                                {"scope",program ? "Local additive stage for the pinned signed program source" :
                                                   "Local additive stage for the pinned signed runtime"}})}});
}

void bulk_preserved(const Path &parent,const Path &child,const J &manifest) {
  const auto old=load(parent / "manifest.json");
  (void)check_guarded_members(child,manifest,old);
  const auto handoff=load(parent.parent_path() / "handoff.json");
  const auto query=load(pinned_return_file(handoff["typed_query"]));
  const auto prior=lookup_reviewed_typed_reader(parent,digest(parent / "manifest.json"),query);
  check(prior.size() == 1 && prior == lookup_reviewed_typed_reader(child,digest(child / "manifest.json"),query),
        "Bulk catalog changed the inherited typed SQLite scope");
}
} // namespace

J publish_bulk_catalog(const Path &work,const J &summary,const J &queue) {
  const auto destination=work.parent_path() / "reviewed";
  const Path parent=queue["parent"].asString();
  const auto parent_pin=queue["parent_sha256"].asString();
  const auto &selected=summary["selected"];
  if (fs::exists(destination / "handoff.json")) {
    const auto old=load(destination / "handoff.json");
    check(dump(old["summary"]) == dump(summary) && old["production_activation"] == false,"Bulk terminal report changed on replay");
    const auto catalog=old["catalog"];
    (void)verify(catalog["path"].asString(),catalog["sha256"].asString());
    return old;
  }
  if (selected.empty())
    return object({{"schema","unllm.bulk-qualification-return/1"},{"summary",summary},
        {"catalog",object({{"path",parent.string()},{"sha256",parent_pin}})},{"net_new_selectable",0},
        {"disposition","no_eligible_additions"},{"production_activation",false}});
  (void)verify(parent,parent_pin);
  Batch batch;
  batch.baseline=load(parent / "manifest.json");
  require_views(parent,batch.baseline);
  const bool successor = batch.baseline["interfaces"].isMember(bulk_union_view) ||
                         batch.baseline["interfaces"].isMember(bulk_successor_view);
  batch.exact_document=load(parent / qualified_records);
  batch.semantic_review=load(parent / reviewed_family_semantics);
  batch.identities=array();
  batch.connectors=object();
  batch.selection["members"]=object();
  batch.selection_pin=queue["proposal_sha256"].asString();
  batch.approval=object({{"parent_sha256",parent_pin},{"authority_sha256",queue["release_sha256"]},
      {"qualification_sha256",digest(work / "queue.sqlite")},{"semantic_evidence_sha256",digest(parent / reviewed_family_semantics)},
      {"scope","Approved local offline cumulative bulk qualification"}});
  batch.bulk_import=object({{"schema","unllm.bulk-qualification-catalog/1"},{"batch",queue["proposal_sha256"]},
      {"parent",object({{"path",parent.string()},{"sha256",parent_pin}})},{"queue",work.string()},
      {"terminal_sqlite_sha256",digest(work / "queue.sqlite")},{"members",array()},{"production_activation",false}});
  const bool native_run=queue["freeze"].isMember("native_scope");
  const auto native_type=queue["freeze"]["native_scope"]["native_type"].asString();
  const bool stdlib_run=native_type=="stdlib" || native_type=="stdlib_sequence";
  const bool gsl_run=native_type=="gsl_scalar";
  J donor_license;
  if (native_run) {
    const auto preflight=work.parent_path()/"preflight.json";
    const auto &scope=queue["freeze"]["native_scope"];
    check(queue["freeze"]["preflight_sha256"]==digest(preflight),"Native stage crossed its frozen crosswalk");
    const auto walk=load(preflight)["passive_crosswalk"];
    check(scope["crosswalk_sha256"]==sha(dump(walk)),"Native stage crosswalk relation differs");
    const auto path="evidence/bulk-qualification/"+batch.selection_pin+"/native-crosswalk.json";
    batch.overlay[path]=dump(walk);
    batch.bulk_import["native_crosswalk"]=object({{"path",path},{"sha256",scope["crosswalk_sha256"]}});
    if (stdlib_run || gsl_run)
      donor_license=scope["donor_license"];
    else
      donor_license=load(pinned_projection_input(scope["reference_manifest"],16*1024*1024))["inputs"]["donor_license"];
    check(donor_license["sha256"]==sha(donor_license["text"].asString()),"Native test donor license changed");
  }
  const auto scratch=fresh_run("v5-bulk-export");
  auto tasks=array(), provenance=object();
  auto boxed_rows=fs::is_regular_file(parent/"boxed-formulas.json") ?
      load(parent/"boxed-formulas.json")["bindings"] : array();
  const auto inherited_boxed=boxed_rows.size();
  auto standard_rows=standard_program_rows(parent);
  const auto inherited_standard=standard_rows.size();
  Files headers;
  for (const auto &member : selected) {
    const auto job=member["job"].asString(), id=member["result"]["candidate"]["operation"].asString();
    const auto &candidate=member["result"]["candidate"], &profile=candidate["profile"];
    const auto row=load(work / job / "integration.json")["row"];
    auto task=object({{"id",id},{"call",row["call"]},{"from",row["from"]},{"to",row["to"]},
        {"meaning",candidate["description"]},{"packages",array({"Qt6Core"})}});
    if (profile["id"]==native_file_profile)
      task=native_file_task(candidate);
    if (profile["id"]==corpus_program_profile || profile["id"]==boxed_profile ||
        profile["id"]==json_program_profile)
      task["origin"]="mined_application";
    tasks.append(task);
    provenance[id]=candidate["source"];
    check(headers.emplace(id,bytes(work / job / "adapter.hpp")).second,"Repeated bulk operation identifier");
    check(!profile["id"].asString().empty(),"Bulk export lacks a prepared profile");
  }
  const auto new_bundle=register_tasks(read_tree(parent / "bundle"),tasks,headers,provenance,scratch);
  const auto draft=scratch / "draft";
  write_tree(draft,new_bundle);
  const auto native_archive = [](const J &candidate) {
    const auto &archive = candidate["source"]["archive"];
    return std::pair{Path(archive["path"].asString()), archive["sha256"].asString()};
  };
  std::map<std::pair<Path,std::string>,std::set<std::string>> requested_members;
  for (const auto &member : selected) {
    const auto &candidate = member["result"]["candidate"];
    if (candidate["profile"]["id"] != native_file_profile)
      continue;
    auto &wanted = requested_members[native_archive(candidate)];
    wanted.insert(candidate["declaration"]["member"].asString());
    for (const auto &notice : candidate["source"]["notice_members"])
      wanted.insert(notice.asString());
  }
  std::map<std::pair<Path,std::string>,Files> native_sources;
  for (const auto &[key,wanted] : requested_members) {
    // The archive reader permits 512 KiB per member and 32 MiB per read.
    // Larger read sets still use the per-binding path.
    if (wanted.size() > 64)
      continue;
    const auto &[archive,pin] = key;
    check(digest(archive) == pin,"Native file source archive changed before publication");
    auto source = corpus_archive_members(archive,wanted);
    check(digest(archive) == pin,"Native file source archive changed during publication");
    native_sources.emplace(key,std::move(source));
  }
  auto contracts=load(parent / "contracts.json"), ports=load(parent / "semantic-ports.json"), registry=load(parent / qualified_registry);
  const auto draft_providers = load(draft / "providers/contracts.json")["providers"];
  for (const auto &selected : summary["selected"]) {
    const auto job=selected["job"].asString();
    const auto &result=selected["result"], &candidate=result["candidate"];
    const auto id=candidate["operation"].asString(), pkg=candidate["family"].asString();
    const auto member=work / job;
    const auto observed=load(member / "integration.json"), direct=load(member / "standalone.json");
    const auto raw=by_id(draft_providers,"id",id);
    check(observed["row"] == raw && observed["ordinary_complete"] == 1 && observed["exact_removal_complete"] == 0 &&
          result["behavior_sha256"] == direct["behavior_sha256"] &&
          observed["header_sha256"] == sha(headers.at(id)) &&
          digest(member / "checkpoint.json") == selected["checkpoint_sha256"].asString(),
          "Bulk ordinary result changed before shared export");
    auto identity=file_binding_identity(raw,draft);
    const auto header="headers/"+identity["header"].asString();
    const auto proof=scratch / "proof" / id;
    const auto source_entry=bulk_source_row(candidate["source"]);
    const auto prior=by_id(registry["sources"],"id",source_entry["id"]);
    if (prior.isNull())
      append_row(registry["sources"],source_entry,"id");
    else
      check(prior == source_entry,"Bulk batch crossed an inherited source revision");
    write(proof / "sources.json",object({{"schema","unllm.source-registry/1"},{"sources",array({source_entry})}}));
    const auto &source=candidate["source"];
    const auto &decl = candidate["declaration"];
    const bool boxed=candidate["profile"]["id"]==boxed_profile;
    const bool json=candidate["profile"]["id"]==json_program_profile;
    const bool native_file=candidate["profile"]["id"]==native_file_profile;
    const bool program=boxed || json || native_file || candidate["profile"]["id"]==corpus_program_profile;
    std::set<std::string> notices{pkg == "gmp" || pkg == "mpfr" ? decl["header"]["member"].asString() : decl["member"].asString()};
    if (pkg == "gmp")
      notices.insert(decl["manual"]["member"].asString());
    if (pkg == "mpfr")
      notices.insert(candidate["manual_member"].asString());
    if (native_run && !stdlib_run && !gsl_run)
      notices.insert(candidate["manual"]["member"].asString());
    if (gsl_run)
      notices.insert(candidate["result_header"]["member"].asString());
    if (!stdlib_run)
      for (const auto &row : source["notice_members"])
        notices.insert(row.asString());
    if (program && !boxed && !json && !native_file) {
      notices.insert(candidate["input_domain"]["source"]["member"].asString());
      for (const auto *key : {"original_members","semantic_evidence"})
        for (const auto &row : candidate["materialized"][key]) notices.insert(row["member"].asString());
    }
    if (json) notices.insert(decl["manual_member"].asString());
    const Path source_archive=source["archive"]["path"].asString();
    Files rights;
    if (native_file) {
      const auto key = native_archive(candidate);
      if (const auto cached = native_sources.find(key); cached != native_sources.end()) {
        for (const auto &notice : notices)
          rights.emplace(notice,cached->second.at(notice));
      } else {
        rights = corpus_archive_members(source_archive,notices);
        check(digest(source_archive) == key.second,"Native file source archive changed before publication");
      }
    } else
      rights = program ? corpus_archive_members(source_archive,notices) :
                         packaged_evidence_members(source_archive,notices);
    if (program && !boxed && !json && !native_file) {
      check(source["archive"]["sha256"]==digest(source_archive),"Program archive changed before publication");
      for (const auto *key : {"original_members","semantic_evidence"})
        for (const auto &row : candidate["materialized"][key])
          check(row["sha256"]==sha(rights.at(row["member"].asString())),"Program materialization provenance changed");
      for (const auto &member : candidate["program_notices"].getMemberNames())
        check(candidate["program_notices"][member]==sha(rights.at(member)),"Program notice changed before publication");
      const auto &domain_source=candidate["input_domain"]["source"];
      check(domain_source["sha256"]==sha(rights.at(domain_source["member"].asString())),"Program input domain source changed");
    }
    if (boxed) {
      const auto &source_proof=decl["provenance"]["entry"];
      check(source["archive"]["sha256"]==digest(source_archive) &&
            source_proof["sha256"]==sha(rights.at(decl["member"].asString())),
            "Reported boxed callback changed before publication");
    }
    if (json) {
      check(source["archive"]["sha256"]==digest(source_archive) &&
            decl["source_sha256"]==sha(rights.at(decl["member"].asString())) &&
            decl["manual_sha256"]==sha(rights.at(decl["manual_member"].asString())),
            "Reported JSON source or manual changed before publication");
      const auto runtime=json_program_runtime(candidate);
      const auto identity=candidate["materialization"]["file_service"]["sha256"].asString();
      for (const auto *member : {"file-part.so","libjq.so.1"})
        batch.overlay["bundle/runtime/json-parts/"+identity+"/"+member]=bytes(project_file(runtime,member));
    }
    if (native_file) {
      check(decl["member_sha256"]==sha(rights.at(decl["member"].asString())) &&
            direct["linked_payload"]["runtime"]==candidate["standard_program"]["runtime"] &&
            observed["linked_payload"]["runtime"]==candidate["standard_program"]["runtime"],
            "Native file stage crossed its signed definition or measured runtime");
      for (const auto &[name,path] : native_file_artifacts(candidate)) {
        const auto output=standard_runtime_file(candidate,name);
        const auto &existing=static_cast<const J &>(batch.baseline)["files"][output];
        check(existing.isNull() || existing==candidate["standard_program"]["runtime"]["files"][name],
              "Native file runtime crosses an existing package pin");
        if (!batch.overlay.contains(output) && existing.isNull())
          batch.overlay.emplace(output,bytes(path));
      }
    }
    for (const auto &[name,bytes] : rights)
      save(proof / "upstream" / name,bytes);
    if (stdlib_run) {
      const auto &notices=queue["freeze"]["native_scope"]["runtime_exception_notices"];
      for (const auto &id : notices.getMemberNames()) {
        const auto &notice=notices[id];
        check(notice["sha256"]==sha(notice["text"].asString()),"Frozen GNU exception text changed");
        save(proof / "licenses" / (id+"-RUNTIME.LIBRARY.EXCEPTION"),notice["text"].asString());
      }
      save(proof / "licenses" / "GPL-3.0-or-later",bytes("/usr/share/licenses/spdx/GPL-3.0-or-later.txt"));
      save(proof / "licenses" / "GFDL-1.3-or-later",bytes("/usr/share/licenses/spdx/GFDL-1.3-or-later.txt"));
    } else if (pkg == "libunistring" || pkg == "gmp" || pkg == "mpfr" || native_run)
      for (const auto &license : strings(source["licenses"]))
        save(proof / "licenses" / license,bytes(Path("/usr/share/licenses/spdx") / (license+".txt")));
    if (gsl_run)
      for (const auto &id : queue["freeze"]["native_scope"]["runtime_exception_notices"].getMemberNames()) {
        const auto &notice=queue["freeze"]["native_scope"]["runtime_exception_notices"][id];
        check(notice["sha256"]==sha(notice["text"].asString()),"GSL dependency notice changed");
        save(proof / "licenses" / (id+"-runtime-notice"),notice["text"].asString());
      }
    if (native_run)
      save(proof / "licenses" / (gsl_run ? "GNU-GSL-COPYING" : stdlib_run ? "llvm-libcxx-LICENSE.TXT" : "go-BSD-3-Clause"),
           donor_license["text"].asString());
    save(proof / "original" / header,headers.at(id));
    for (const auto *name : {"standalone.json","integration.json","goal.json"})
      save(proof / name,bytes(member / name));
    write(proof / "spec.json",direct["cases"]);
    auto environment=object({{"runtime",queue["freeze"]["runtime"]},{"worker",queue["freeze"]["environment"]["worker"]},
        {"profiles",object({{"adapter",queue["freeze"]["adapter"]},{"probe",queue["freeze"]["probe"]}})}});
    if (pkg == "mpfr")
      environment["rounded_scope"] = queue["freeze"]["numeric_scope"];
    if (native_run)
      environment["native_scope"] = queue["freeze"]["native_scope"];
    write(proof / "environment.json",environment);
    write(proof / "scope.json",object({{"candidate",candidate},{"authority",queue["release_sha256"]},{"batch",queue["proposal_sha256"]}}));
    write(proof / "tested-programs.json",object({{"verdict","passed"},{"programs_sha256",object({{"direct",direct["program_sha256"]},
        {"ordinary",observed["program_sha256"]}})},{"integration_sha256",digest(proof / "integration.json")},
        {"standalone_sha256",digest(proof / "standalone.json")},{"environment_sha256",digest(proof / "environment.json")},
        {"spec_sha256",digest(proof / "spec.json")}}));
    const auto contract=bulk_contract(candidate,identity,raw,direct,proof,header);
    validate(contract,load(parent / "contract.schema.json"));
    write(proof / "contract.json",contract);
    identity["contract_sha256"]=digest(proof / "contract.json");
    identity["qualification"]="ordinary-emission-tested";
    if (boxed) {
      const auto &scope=candidate["boxed"];
      boxed_rows.append(object({{"operation",scope["operation"]},{"signature",scope["signature"]},
          {"standard_sha256",scope["standard_sha256"]},{"standard_anchor",scope["standard_anchor"]},
          {"logical_id",identity["logical_id"]},{"binding_sha256",identity["binding_sha256"]},
          {"contract_sha256",identity["contract_sha256"]}}));
    }
    if (native_file)
      standard_rows.append(standard_program_row(candidate,identity));
    const auto entry=seal_exact_archive(proof,batch,identity,object({{"catalog_sha256",parent_pin},{"scope","bulk ordinary qualification"},
        {"source_stage_sha256",queue["freeze_sha256"]}}));
    batch.exact_document["records"].append(entry);
    batch.bulk_import["members"].append(entry);
    batch.identities.append(identity);
    batch.selection["members"][id]=identity["contract_sha256"];
    contracts.append(contract);
    for (const auto &port : semantic_ports(contract,raw,J()))
      ports.append(port);
    batch.overlay["bundle/" + header]=headers.at(id);
  }
  for (const auto *path : {"catalog.json","components.json","providers/contracts.json","reviews.json"})
    batch.overlay["bundle/" + std::string(path)]=new_bundle.at(path);
  batch.overlay["contracts.json"]=dump(contracts);
  batch.overlay["semantic-ports.json"]=dump(ports);
  if (boxed_rows.size()>inherited_boxed) {
    const auto runtime=boxed_runtime_directory(queue["freeze"]["runtime"]["boxed-gnumeric"]);
    const auto transport=bytes(root/"v5/fixtures/boxed-formula-transport.h");
    check(sha(transport)=="d484116ab1b8714842f753cc907a3bbc4b25b8733252e0ce3dcf30a880a563ad",
          "Boxed stage crossed the reviewed consumer transport");
    const auto manifest=load(runtime/"runtime.json");
    for (const auto &member : manifest["files"].getMemberNames())
      batch.overlay["bundle/runtime/boxed-formulas/"+member]=bytes(project_file(runtime,member));
    batch.overlay["bundle/runtime/boxed-formulas/runtime.json"]=dump(manifest);
    batch.overlay["bundle/headers/boxed_formula_transport.h"]=transport;
    batch.overlay["boxed-formulas.json"]=dump(object({{"schema","unllm.boxed-formula-bindings/1"},{"bindings",boxed_rows}}));
  }
  if (standard_rows.size()>inherited_standard) {
    batch.overlay["standard-programs.json"]=dump(object({
        {"schema","unllm.standard-program-bindings/1"},{"bindings",standard_rows}}));
    batch.overlay["bundle/headers/standard_program_transport.h"]=native_file_transport_bytes();
  }
  batch.overlay[qualified_registry]=dump(registry);
  batch.overlay[qualified_records]=dump(batch.exact_document);
  batch.overlay[successor ? bulk_successor_record(batch.selection_pin) : bulk_record]=dump(batch.bulk_import);
  const auto pending=scratch / "reviewed";
  fs::create_directory(pending);
  const auto built=stage_in(parent,batch,pending);
  const auto manifest=load(built / "manifest.json");
  const auto pin=digest(built / "manifest.json");
  bulk_preserved(parent,built,manifest);
  fs::rename(pending / "receipt.json",pending / "catalog-review.json");
  const auto published=destination / "package";
  const auto guard=frame_guard(parent,pending,published,pin,object({{"decision",object({{"sha256",queue["release_sha256"]}})}}));
  auto handoff=object({{"schema","unllm.bulk-qualification-return/1"},{"summary",summary},
      {"catalog",object({{"path",published.string()},{"sha256",pin}})},
      {"parent",batch.bulk_import["parent"]},{"members",batch.bulk_import["members"]},{"conditional_return",guard},
      {"net_new_selectable",batch.identities.size()},{"production_activation",false}});
  if (successor) {
    handoff["conditional_receipt"] = object({{"path",(destination / "receipt.json").string()},
                                             {"sha256",digest(pending / "receipt.json")}});
    handoff["typed_query"] = load(parent.parent_path() / "handoff.json")["typed_query"];
    handoff["catalog_review"] = object({{"path",(destination / "catalog-review.json").string()},
                                        {"sha256",digest(pending / "catalog-review.json")}});
  }
  write(pending / "handoff.json",handoff);
  for (const auto *helper : {"qualified-query","tantivy-query","category-query"})
    fs::remove(pending / helper);
  fs::remove_all(draft);
  fs::remove_all(scratch / "proof");
  run({"sync","-f",pending});
  fs::rename(pending,destination);
  run({"sync","-f",destination});
  return handoff;
}

J verify_bulk_catalog(const Path &package,const J &manifest) {
  const auto &successor = manifest["interfaces"][bulk_successor_view];
  const auto origin = successor.isNull() ? std::string(bulk_record) : bulk_successor_record(successor["batch_sha256"].asString());
  check(successor.isNull() || successor["record"] == origin,"Unexpected cumulative bulk review path");
  const auto review=load(project_file(package,origin));
  const Path work=review["queue"].asString(), parent=review["parent"]["path"].asString();
  const auto source=load(work / "batch.json");
  const auto registry=family_launch_registry();
  const auto &authority=registry["approvals"][review["batch"].asString()];
  check(authority["kind"] == "scored-corpus-batch" && source["release_sha256"] == authority["decision_sha256"] &&
        source["proposal_sha256"] == review["batch"] &&
        digest(work / "queue.sqlite") == review["terminal_sqlite_sha256"].asString() &&
        review["parent"]["sha256"] == digest(parent / "manifest.json"),"Bulk catalog crossed its parent or spent queue");
  if (!successor.isNull()) {
    check(review["batch"] == successor["batch_sha256"] &&
          review["parent"]["sha256"] == successor["parent_sha256"] && source["parent_sha256"] == successor["parent_sha256"],
          "Bulk successor crossed its reviewed parent");
    const auto prior = load(parent / "manifest.json");
    for (const auto &file : prior["files"].getMemberNames())
      if (file.starts_with("evidence/") && file != qualified_registry && file != selection_member && file != approval_member)
        check(manifest["files"][file] == prior["files"][file],"Bulk successor changed inherited evidence: " + file);
  }
  if (review.isMember("native_crosswalk")) {
    const auto &walk=review["native_crosswalk"];
    const auto file=walk["path"].asString();
    check(manifest["files"][file]==walk["sha256"] &&
          walk["sha256"]==source["freeze"]["native_scope"]["crosswalk_sha256"] &&
          walk["sha256"]==digest(project_file(package,file)),"Native cumulative crosswalk differs");
  }
  auto exact=load(parent / qualified_records);
  auto ids=array();
  for (const auto &row : load(parent / "contracts.json"))
    ids.append(row["capability_id"]);
  for (const auto &row : load(parent / "class-contracts.json"))
    ids.append(row["provider_id"]);
  const auto defs=load(package / definitions);
  auto standard_rows=standard_program_rows(parent);
  for (const auto &entry : review["members"]) {
    const auto &binding=entry["binding"];
    const auto id=binding["key"]["binding_id"];
    const auto file=project_file(package,entry["contract"].asString());
    auto identity=file_binding_identity(by_id(defs["providers"],"id",id),package / "bundle");
    identity["contract_sha256"]=digest(file);
    identity["qualification"]="ordinary-emission-tested";
    check(identity == binding,"Bulk exact binding differs from its staged proof");
    verify_binding_records(file.parent_path(),array({binding}));
    const auto candidate=load(file.parent_path()/"scope.json")["candidate"];
    if (candidate["profile"]["id"]==native_file_profile) {
      check(binding["call"]==native_file_call && binding["header"]==native_file_header &&
            binding["header_sha256"]==candidate["adapter_sha256"],
            "Native file row crossed its ordinary callable");
      const auto &runtime=candidate["standard_program"]["runtime"]["files"];
      check(runtime.isObject() && runtime.isMember("part.so"),"Native file row has no pinned service");
      for (const auto &name : runtime.getMemberNames()) {
        const auto output=standard_runtime_file(candidate,name);
        check(manifest["files"][output]==runtime[name] &&
              digest(project_file(package,output))==runtime[name].asString(),
              "Native file stage runtime differs from measurement");
      }
      standard_rows.append(standard_program_row(candidate,binding));
    }
    exact["records"].append(entry);
    ids.append(id);
  }
  if (!standard_rows.empty()) {
    check(manifest["interfaces"]["standard_programs"]==
        object({{"version","unllm.standard-program-bindings/1"},{"records","standard-programs.json"}}) &&
        dump(standard_program_rows(package))==dump(standard_rows),
        "Native file projection changed an inherited or measured row");
  }
  check(dump(exact) == dump(load(package / qualified_records)),"Bulk catalog changed the inherited qualified binding set");
  auto rows=array();
  for (const auto &entry : exact["records"])
    rows.append(entry["binding"]);
  verify_exact_binding_table(package / "contracts.sqlite",rows);
  verify_qualified_categories(package,load(parent / qualified_parent),exact["records"],
      qualified_category_interface(),category_discovery_interface());
  bulk_preserved(parent,package,manifest);
  return ids;
}
namespace {
struct BulkUnion {
  Path base, bulk, live;
  Batch batch;
  J proposal, decision;
};

template <class Key>
J exact_row_union(J base,const J &additional,Key key) {
  check(base.isArray() && additional.isArray(),"Expected arrays for exact catalog union");
  std::map<std::string,J> entries;
  for (const auto &row : base)
    check(entries.emplace(key(row),row).second,"An inherited row has a duplicate identity");
  auto seen=std::set<std::string>{};
  for (const auto &row : additional) {
    const auto id=key(row);
    check(!id.empty() && seen.insert(id).second,"A source row has a duplicate or missing identity");
    const auto [prior,added]=entries.emplace(id,row);
    check(prior->second == row,"Conflicting exact catalog row: " + id);
    if (added)
      base.append(row);
  }
  return base;
}

auto key_field(const char *field) {
  return [field](const J &row) {return row[field].asString();};
}

J pinned_input_manifest(const J &ref) {
  const Path path=ref["path"].asString();
  (void)verify(path,ref["sha256"].asString());
  return load(path / "manifest.json");
}

BulkUnion prepare_bulk_union(const Path &proposal,const std::string &pin) {
  const auto registry=family_launch_registry();
  const auto &authority=registry["approvals"][pin];
  check(authority["kind"] == "reviewed-bulk-frame-union","No exact local bulk-frame union grant");
  const auto proposal_ref=object({{"path",proposal.string()},{"sha256",pin}});
  const auto decision_ref=object({{"path",(proposal.parent_path() / "bulk-frame-union-decision.json").string()},
      {"sha256",authority["decision_sha256"]}});
  const auto grant=load(pinned_projection_input(decision_ref));
  const auto request=load(pinned_projection_input(proposal_ref));
  check(grant["decision"] == "approved" && grant["kind"] == authority["kind"] && grant["proposal"] == proposal_ref &&
        request["kind"] == authority["kind"] && request["expected_exact_count"] == 74,
        "Bulk union decision differs from the exact proposal");
  const auto &base=request["base"], &bulk=request["bulk_source"], &live=request["live_ancestor"];
  BulkUnion result{base["path"].asString(),bulk["path"].asString(),live["path"].asString(),{},proposal_ref,decision_ref};
  auto &batch=result.batch;
  batch.baseline=pinned_input_manifest(base);
  batch.trial=pinned_input_manifest(bulk);
  const auto live_manifest=pinned_input_manifest(live);
  require_views(result.base,batch.baseline);
  require_views(result.bulk,batch.trial);
  const auto terminal=load(pinned_projection_input(request["bulk_receipt"]));
  const auto public_return=load(pinned_projection_input(request["bulk_family_return"]));
  const auto guard=load(pinned_return_file(request["prior_stage_conditional_return"]));
  const auto guard_receipt=load(pinned_return_file(request["prior_stage_receipt"]));
  const auto bulk_record_data=load(result.bulk / bulk_record);
  check(terminal["parent"] == live && terminal["catalog"] == bulk && public_return["catalog"] == bulk &&
        terminal["members"] == public_return["members"] && terminal["members"] == bulk_record_data["members"] &&
        terminal["members"].isArray() && terminal["members"].size() == 56 &&
        bulk_record_data["parent"] == live &&
        dump(terminal["summary"]) == dump(public_return["summary"]) &&
        terminal["summary"]["execution"]["attempts"] == 100 &&
        terminal["summary"]["terminal"]["sqlite_sha256"] == bulk_record_data["terminal_sqlite_sha256"],
        "Bulk union source differs from the measured qualification");
  check(guard["package"] == base["path"] && guard["manifest_sha256"] == base["sha256"] &&
        guard["receipt"] == request["prior_stage_receipt"]["path"] &&
        guard["receipt_sha256"] == request["prior_stage_receipt"]["sha256"] &&
        guard_receipt["manifest_sha256"] == base["sha256"] &&
        guard_receipt["lineage"] == batch.baseline["interfaces"]["conditional_bindings"] &&
        live_manifest["interfaces"]["conditional_bindings"] == batch.trial["interfaces"]["conditional_bindings"],
        "Bulk union crossed the approved frame guard");
  const auto base_exact=load(result.base / qualified_records), live_exact=load(result.live / qualified_records);
  const auto source_exact=load(result.bulk / qualified_records);
  const auto logical=[](const J &row){return row["binding"]["logical_id"].asString();};
  check(exact_row_union(live_exact["records"],base_exact["records"],logical) == base_exact["records"] &&
        base_exact["records"].size() == live_exact["records"].size()+2 &&
        source_exact["records"] == exact_row_union(live_exact["records"],terminal["members"],logical),
        "Bulk and frame inputs are not exact additive descendants of their approved live inventory");
  batch.exact_document=base_exact;
  batch.exact_document["records"]=exact_row_union(base_exact["records"],source_exact["records"],logical);
  check(batch.exact_document["records"].size() == request["expected_exact_count"].asUInt() &&
        batch.exact_document["records"].size() == base_exact["records"].size()+terminal["members"].size(),
        "Bulk union exact member count or overlap differs");

  batch.identities=array();
  batch.connectors=object();
  batch.selection["members"]=object();
  batch.selection_pin=pin;
  batch.semantic_review=load(result.base / reviewed_family_semantics);
  batch.approval=object({{"parent_sha256",base["sha256"]},{"authority_sha256",decision_ref["sha256"]},
      {"qualification_sha256",request["bulk_receipt"]["sha256"]},
      {"semantic_evidence_sha256",digest(result.base / reviewed_family_semantics)},
      {"scope","Exact local union of approved existing ordinary evidence"}});
  batch.bulk_union=object({{"schema","unllm.bulk-frame-union/1"},{"proposal",proposal_ref},{"decision",decision_ref},
      {"base",base},{"source",bulk},{"live_ancestor",live},{"bulk_terminal",request["bulk_receipt"]},
      {"members",terminal["members"]},{"exact_count",request["expected_exact_count"]},
      {"qualification_attempts",0},{"production_activation",false}});
  for (const auto &entry : terminal["members"]) {
    const auto &binding=entry["binding"];
    batch.identities.append(binding);
    batch.selection["members"][binding["key"]["binding_id"].asString()]=binding["contract_sha256"];
  }

  const auto file_union=[&](const char *name,const char *key) {
    return exact_row_union(load(result.base / name),load(result.bulk / name),key_field(key));
  };
  const auto cards=file_union("bundle/catalog.json","id");
  const auto components=file_union("bundle/components.json","id");
  auto reviews=load(result.base / "bundle/reviews.json");
  auto bulk_reviews=load(result.bulk / "bundle/reviews.json");
  reviews.removeMember("catalog");
  bulk_reviews.removeMember("catalog");
  check(reviews == bulk_reviews,"Bulk union changed inherited bundle review metadata");
  reviews["catalog"]=cards;
  auto defs=registration(load(result.base / definitions));
  auto source_defs=registration(load(result.bulk / definitions));
  defs["providers"]=exact_row_union(defs["providers"],source_defs["providers"],key_field("id"));
  for (const auto &name : source_defs["outcomes"].getMemberNames()) {
    const auto &value=source_defs["outcomes"][name];
    check(!defs["outcomes"].isMember(name) || defs["outcomes"][name] == value,"Conflicting exact outcome: " + name);
    defs["outcomes"][name]=value;
  }
  const auto raw_only=[](J value) {
    value.removeMember("providers");
    value.removeMember("outcomes");
    return value;
  };
  check(raw_only(defs) == raw_only(source_defs),"Bulk union changed native representation or format definitions");
  auto registry_union=load(result.base / qualified_registry);
  registry_union["sources"]=exact_row_union(registry_union["sources"],load(result.bulk / qualified_registry)["sources"],key_field("id"));
  const auto ports=exact_row_union(load(result.base / "semantic-ports.json"),load(result.bulk / "semantic-ports.json"),
      [](const J &port){return compact_hash(array({port["provider"],port["binding"],port["direction"]}));});
  for (const auto &[path,value] : std::map<std::string,J>{{"bundle/catalog.json",cards},{"bundle/components.json",components},
      {"bundle/reviews.json",reviews},{definitions,defs},{"contracts.json",file_union("contracts.json","provider_id")},
      {"semantic-ports.json",ports},{qualified_registry,registry_union},{qualified_records,batch.exact_document},
      {bulk_union_record,batch.bulk_union}})
    batch.overlay[path]=dump(value);
  for (const auto &path : batch.trial["files"].getMemberNames()) {
    if (rebuilt(path,true) || batch.overlay.contains(path))
      continue;
    const auto pin=batch.trial["files"][path].asString();
    if (batch.baseline["files"].isMember(path))
      check(batch.baseline["files"][path] == pin,"Conflicting inherited qualification evidence: " + path);
    else
      batch.overlay.emplace(path,selection_input(project_file(result.bulk,path),pin));
  }
  const std::string prefix="evidence/bulk-frame-union/";
  batch.overlay[prefix+"proposal.json"]=selection_input(proposal,pin);
  batch.overlay[prefix+"decision.json"]=selection_input(pinned_projection_input(decision_ref),authority["decision_sha256"].asString());
  batch.overlay[prefix+"frame-manifest.json"]=bytes(result.base / "manifest.json");
  batch.overlay[prefix+"bulk-manifest.json"]=bytes(result.bulk / "manifest.json");
  return result;
}

J verify_union_result(const BulkUnion &input,const Path &package,const std::string &pin) {
  const auto proof=readback(input.base,package,pin,input.batch);
  const auto manifest=load(package / "manifest.json");
  bulk_preserved(input.live,package,manifest);
  return proof;
}
} // namespace

J publish_bulk_frame_union(const Path &proposal,const std::string &pin) {
  const auto input=prepare_bulk_union(proposal,pin);
  const auto request=load(proposal);
  const auto destination=runs / ("v5-bulk-frame-union-"+pin);
  check_corpus(destination);
  const auto package=destination / "package";
  if (fs::exists(destination)) {
    const auto handoff=load(destination / "handoff.json");
    const auto manifest_pin=handoff["catalog"]["sha256"].asString();
    (void)verify_union_result(input,package,manifest_pin);
    const auto guard=load(pinned_return_file(handoff["conditional_return"]));
    check(handoff["proposal"] == input.proposal && handoff["decision"] == input.decision &&
          handoff["catalog"]["path"] == package.string() && handoff["exact_bindings"] == 74 &&
          guard["manifest_sha256"] == manifest_pin && guard["package"] == package.string() &&
          digest(destination / "receipt.json") == guard["receipt_sha256"].asString(),
          "Sealed bulk-frame union handoff crossed its exact catalog or guard");
    return handoff;
  }
  const auto scratch=fresh_run("v5-bulk-frame-union-build");
  const auto draft=stage_in(input.base,input.batch,scratch);
  const auto manifest_pin=digest(draft / "manifest.json");
  const auto readback=verify_union_result(input,draft,manifest_pin);
  fs::rename(scratch / "receipt.json",scratch / "catalog-review.json");
  const auto guard=rebind_guard(scratch,package,manifest_pin,request["prior_stage_conditional_return"],
                                request["prior_stage_receipt"],input.decision["sha256"]);
  const auto prior_live=load(input.live.parent_path() / "handoff.json");
  const auto handoff=object({{"schema","unllm.bulk-frame-union-return/1"},{"status","verified"},
      {"catalog",object({{"path",package.string()},{"sha256",manifest_pin}})},
      {"proposal",input.proposal},{"decision",input.decision},{"base",request["base"]},{"bulk_source",request["bulk_source"]},
      {"live_ancestor",request["live_ancestor"]},{"measured_receipt",request["bulk_receipt"]},
      {"exact_bindings",74},{"bulk_bindings_retained",input.batch.identities.size()},{"frame_bindings_retained",2},
      {"new_qualification_credit",0},{"new_candidate_attempts",0},{"production_activation",false},
      {"qualified_coverage",readback["memberships"]},{"conditional_return",guard},
      {"conditional_receipt",object({{"path",(destination / "receipt.json").string()},{"sha256",digest(scratch / "receipt.json")}})},
      {"catalog_review",object({{"path",(destination / "catalog-review.json").string()},{"sha256",digest(scratch / "catalog-review.json")}})},
      {"typed_query",prior_live["typed_query"]}});
  write(scratch / "handoff.json",handoff);
  for (const auto *helper : {"qualified-query","tantivy-query","category-query"})
    fs::remove(scratch / helper);
  run({"sync","-f",scratch});
  fs::rename(scratch,destination);
  run({"sync","-f",destination});
  return handoff;
}

J verify_bulk_frame_union(const Path &package,const J &manifest) {
  const auto review=load(project_file(package,bulk_union_record));
  const auto proposal=pinned_projection_input(review["proposal"]);
  const auto input=prepare_bulk_union(proposal,review["proposal"]["sha256"].asString());
  check(review == input.batch.bulk_union && manifest["interfaces"][bulk_union_view]["record"] == bulk_union_record,
        "Bulk-frame catalog crossed its reviewed union description");
  (void)verify_union_result(input,package,digest(package / "manifest.json"));
  auto verified=array();
  for (const auto &row : load(package / "contracts.json"))
    verified.append(row["capability_id"]);
  for (const auto &row : load(package / "class-contracts.json"))
    verified.append(row["provider_id"]);
  return verified;
}

J verify_cumulative_digest_catalog(const Path &package, const J &manifest) {
  const auto &view = manifest["interfaces"]["cumulative_digest_import"];
  const Path work = view["queue"].asString();
  check_corpus(work);
  const auto queue_batch = load(work / "batch.json");
  const auto handoff = cumulative_digest_completion(work,queue_batch,false,true);
  check(handoff["status"] == "verified" && handoff["catalog"]["path"] == package.string() &&
        handoff["catalog"]["sha256"] == digest(package / "manifest.json"),
        "Cumulative catalog is outside its terminal reviewed return");
  auto ids = array();
  for (const auto &contract : load(package / "contracts.json"))
    ids.append(contract["capability_id"]);
  for (const auto &contract : load(package / "class-contracts.json"))
    ids.append(contract["provider_id"]);
  return ids;
}

std::string prospective_family_export_pin(const J &batch) {
  if (batch["development_controls"] != false)
    return {};
  const auto freeze_pin = batch["freeze_sha256"].asString();
  const auto policy = export_policy(authority_input(export_authorities()));
  const auto &grant = policy["scopes"][freeze_pin];
  if (grant["decision_kind"] != "prospective-export-grant")
    return {};
  check(grant["permission"] == "local-reviewed-semantic-export" && grant["coordinator"]["mode"] == "live" &&
        grant["parent_sha256"] == batch["parent_sha256"],"Prospective export grant crossed queue initialization");
  return scope_digest(freeze_pin,grant);
}

J reviewed_family_completion(const Path &work, const J &batch, bool publish, bool terminal) {
  if (batch["schema"] != family_batch_schema || batch["development_controls"] != false)
    return {};
  if (batch["dispatch_schema"] == digest_dispatch_schema)
    return cumulative_digest_completion(work,batch,publish,terminal);
  // This registry is operator-controlled repository configuration. The queue
  // and neighboring evidence may supply bytes, never authorization.
  const auto policy_input = authority_input(export_authorities());
  const auto policy = export_policy(policy_input);
  const auto freeze_pin = batch["freeze_sha256"].asString();
  const auto &grant = policy["scopes"][freeze_pin];
  auto evidence = work;
  evidence += "-export-evidence";
  if (grant.isNull() && !fs::exists(evidence) && !fs::is_symlink(evidence))
    return {};
  const bool migrated = grant["decision_kind"] == "historical-completion-migration";
  const auto &coordinator = grant["coordinator"];
  const bool prospective = grant["decision_kind"] == "prospective-export-grant" && coordinator["mode"] == "live";
  const bool replay = grant["decision_kind"] == "terminal-engineering-replay" && coordinator["mode"] == "sealed-replay";
  check(grant.isObject() && grant.size() == (migrated ? 5u : 6u) &&
        grant["permission"] == "local-reviewed-semantic-export" &&
        (migrated || prospective || replay) &&
        grant["return_name"].isString() && !grant["return_name"].asString().empty(),
        "No trusted semantic export grant for the frozen family queue");
  if (!terminal) {
    check(!replay,"Archived coordinator replay requires a terminal queue");
    return {};
  }
  const auto &pins = grant["evidence"], &frozen = batch["freeze"];
  const auto scope_pin = scope_digest(freeze_pin,grant);
  const auto &conditional_pins = policy["conditional_scopes"][scope_pin];
  const bool conditional = !conditional_pins.isNull();
  check(conditional ? replay : !fs::exists(evidence / "conditional-direction.txt"),
        "Conditional family export requires a trusted terminal replay scope");
  const auto input = export_evidence(evidence,pins,migrated,replay);
  const auto &release = input.at("release.txt");
  const Path trial = work / "family-stage/package", parent = evidence / "parent";
  check(fs::is_directory(parent) && !fs::is_symlink(parent),"Missing or unsafe family export parent");
  const auto sqlite_pin = digest(work / "queue.sqlite");
  const auto result_file = work / "family-stage/result.json";
  const auto result = parse(authority_input(result_file));
  check(frozen["approval_sha256"] == pins["acquisition-approval.txt"] &&
        frozen["scope_sha256"] == pins["acquisition-scope.txt"] &&
        frozen["preflight_correction_sha256"] == pins["preflight.txt"] &&
        batch["release_sha256"] == pins["release.txt"] &&
        batch["ready_sha256"] == pins["ready.txt"] &&
        release.find(freeze_pin) != release.npos && release.find(frozen["worker_revision"].asString()) != release.npos &&
        batch["parent_sha256"] == grant["parent_sha256"] && frozen["parent_sha256"] == grant["parent_sha256"] &&
        sha(dump(frozen)) == freeze_pin && frozen["parent"] == batch["parent"] &&
        result["freeze_sha256"] == freeze_pin && result["parent_sha256"] == grant["parent_sha256"],
        "Completed family scope or release crossed the trusted export grant");

  const auto custody = migrated ? J() : coordinator_custody(work,batch,coordinator);
  auto published = work;
  published += conditional ? "-conditional-reviewed-return" : "-reviewed-return";
  check(!fs::is_symlink(published),"Unsafe reviewed return directory");
  // A completed historical queue previously required its exact outcome pins
  // even to report the awaiting state. Keep that compatibility check.
  const auto scored = migrated ? parse(input.at("completion.json")) :
      (publish || fs::exists(published) ? observe_family_completion(work,trial,batch,result,custody,scope_pin) : J());
  if (!scored.isNull())
    check(scored["status"] == "exhausted" && scored["freeze_sha256"] == freeze_pin &&
        scored["release_sha256"] == pins["release.txt"] && scored["parent_sha256"] == grant["parent_sha256"] &&
        scored["worker_revision"] == frozen["worker_revision"] && scored["worker_sha256"] == frozen["environment"]["worker"] &&
        scored["queue"]["sqlite_sha256"] == sqlite_pin &&
        result["manifest_sha256"] == scored["stage"]["manifest_sha256"] &&
        result["members"] == scored["stage"]["members"] &&
        (!migrated || scored["schema"] == "brick-miner.first-scored-family-batch/1"),
        "Completed family ledger or stage crossed reviewed evidence");
  if (!publish && !fs::exists(published))
    return object({{"status","awaiting_reviewed_export"}});
  const auto completion_bytes = migrated ? input.at("completion.json") : dump(scored);
  const auto completion_pin = sha(completion_bytes);
  auto prepared = prepare_family_return(parent,trial,{scored,completion_pin,
      pins["export-decision.txt"].asString(),grant["return_name"].asString(),true,conditional});
  auto origin = object({{"scored_receipt",((migrated ? evidence : published) / "completion.json").string()},
      {"scored_receipt_sha256",completion_pin},
      {"scored_package",trial.string()},{"qualification_sha256",scored["stage"]["manifest_sha256"]},
      {"queue_sqlite_sha256",sqlite_pin},{"freeze_sha256",scored["freeze_sha256"]},
      {"parent",parent.string()},{"parent_sha256",scored["parent_sha256"]},
      {"authority",(evidence / "export-decision.txt").string()},{"authority_sha256",pins["export-decision.txt"]},
      {"operator_registry",export_authorities().string()},
      {"operator_scope_sha256",scope_pin},{"decision_kind",grant["decision_kind"]}});
  if (!migrated)
    origin["coordinator_custody"] = custody;
  if (conditional)
    return conditional_return(published,parent,evidence,conditional_pins,policy_input,origin,completion_bytes,prepared);
  if (fs::exists(published)) {
    if (!migrated)
      check(authority_input(published / "completion.json") == completion_bytes,
            "Stored completion differs from independently checked coordinator evidence");
    const auto handoff = queue_return_handoff(published,published,parent,prepared,origin);
    check(fs::is_regular_file(published / "handoff.json") && !fs::is_symlink(published / "handoff.json") &&
          bytes(published / "handoff.json") == dump(handoff),"Completed queue handoff changed");
    return handoff;
  }

  check_queue_space(work.parent_path(),load(v5_root() / "sources.json")["queue_policy"]["limits"]);
  auto pending = published;
  pending += ".partial";
  check(!fs::is_symlink(pending) && (!fs::exists(pending) || fs::is_directory(pending)),
        "Unsafe pending reviewed return directory");
  if (!fs::exists(pending / "package")) {
    if (fs::exists(pending)) {
      const auto interrupted = fresh_run("v5-interrupted-family-return");
      fs::rename(pending,interrupted / "unfinished");
      run({"sync","-f",interrupted});
    }
    check(fs::create_directory(pending),"Cannot reserve reviewed family return directory");
    stage_in(parent,prepared,pending);
  }
  const auto handoff = queue_return_handoff(pending,published,parent,prepared,origin);
  check(!fs::is_symlink(pending / "handoff.json"),"Unsafe pending queue handoff");
  write(pending / "handoff.json",handoff);
  if (!migrated) {
    check(!fs::is_symlink(pending / "completion.json"),"Unsafe pending coordinator completion");
    save(pending / "completion.json",completion_bytes);
  }
  check(authority_input(export_authorities()) == policy_input &&
        export_evidence(evidence,pins,migrated,replay) == input && digest(work / "queue.sqlite") == sqlite_pin &&
        (migrated || coordinator_custody(work,batch,coordinator) == custody),
        "Reviewed queue return authority or completion changed before publication");
  run({"sync","-f",pending});
  fs::rename(pending,published);
  run({"sync","-f",published.parent_path()});
  return handoff;
}

Path stage_numeric_additive(const Path &parent, const std::string &parent_pin,
                            const Path &trial, const std::string &trial_pin, NumericStageVerifier &verify_numeric) {
  return stage(parent,legacy_batch(parent,parent_pin,trial,trial_pin,verify_numeric),&verify_numeric);
}

J verify_numeric_additive(const Path &package, const std::string &pin,
                          const Path &parent, const std::string &parent_pin,
                          const Path &trial, const std::string &trial_pin, NumericStageVerifier &verify_numeric) {
  return readback(parent,package,pin,legacy_batch(parent,parent_pin,trial,trial_pin,verify_numeric),&verify_numeric);
}
} // namespace v5
