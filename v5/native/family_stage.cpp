#include "family_batch.hpp"
#include "bundle.hpp"
#include "category_discovery.hpp"
#include "migration_reports.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include "digest_qualification.hpp"
#include <algorithm>

namespace v5 {
namespace {
constexpr auto parent_member = "evidence/family-batch/parent-manifest.json";
constexpr auto receipt_member = "evidence/family-batch/qualification.json";
constexpr auto grant_member = "evidence/family-batch/grant.json";

std::string prefix(const std::string &key) { return "evidence/family-batch/" + key; }

J claim(const char *status, const std::string &detail, const J &references = array()) {
  return object({{"status",status},{"detail",detail},{"evidence",references}});
}

J make_contract(const Path &package, const J &result, const J &row) {
  const auto &decl = result["declaration"], &p = result["profile"], &s = result["source"];
  const auto id = p["id"].asString(), path = prefix(id);
  const auto seq = decl["form"] == "two-iterator-position" || decl["form"] == "two-iterator-bool";
  const auto text = decl["form"] == "bytearray-transform";
  const auto sqlite = decl["form"] == sqlite_lifecycle_form;
  const auto digest_form = decl["form"] == digest_ordinary_form;
  const auto qualification = "ordinary-emission-tested";
  auto claims = object();
  for (const auto *field : {"refinements","formal_predicates","mathematical_properties",
                           "invariants","state_protocol","concurrency","thread_affinity",
                           "specification_question"})
    claims[field] = claim("unknown","No independently established claim for this field.");
  const auto direct = path + "/standalone.json", emitted = path + "/integration.json";
  claims["preconditions"] = claim("declared",seq ? "Uses a finite ordered sequence of stored byte strings." :
      text ? "Uses ASCII bytes within each record." : sqlite ?
        "Uses at most 64 signed integer records with two owned read cursors positioned on a row." : digest_form ?
        "Consumes caller-owned ordered byte records, each at most 4096 bytes. The bound is per record." :
        "Uses valid Gregorian ASCII YYYY-MM-DD records.",
      array({path + "/adapter.hpp"}));
  claims["postconditions"] = claim("observed",p["description"].asString(),array({direct,emitted}));
  claims["effects"] = claim("observed",seq || text ? "Produces an owned output on the observed finite sequences." : sqlite ?
      "Unsupported cursor state refused before invoking the transition or changing the observed file destination." : digest_form ?
      "Oversized records failed before the observed file destination changed."
      : "Malformed or invalid date records refused before the observed file writer altered its destination.",
      array({direct,emitted}));
  claims["ownership"] = claim("declared","Uses transient input/copy storage and returns an owned vector.",
      array({path + "/adapter.hpp"}));
  if (sqlite) {
    claims["ownership"] = claim("declared","Both statements and their private in-memory connection are owned within one invocation.",
        array({path + "/adapter.hpp"}));
    claims["state_protocol"] = claim("observed",p["description"].asString(),array({direct,emitted}));
  }
  if (digest_form)
    claims["refinements"] = claim("observed","Returns one lowercase hexadecimal digest per input record in encounter order.",
        array({direct,emitted,path + "/scope.json"}));
  claims["upstream_usage"] = claim("declared","Invokes the exact signed declaration cited by the family proposal.",
      array({path + "/result.json",path + "/provenance.json"}));
  const auto header = "headers/" + row["header"].asString();
  const auto structural_output = row["to"].asString();
  auto contract = object({{"schema","unllm.brick-contract/1"},{"vocabulary","unllm.brick-vocabulary/1"},
      {"capability_id",id},{"provider_id",row["brick"]},{"legacy_brick",row["brick"]},
      {"description",p["description"]},{"primary_family",p["category"]},
      {"facets",object({{"technical_hierarchy",array({p["category"],seq ? "sequence_algorithms" :
                                                    text ? "text_processing" : sqlite ? "relational_database" :
                                                    digest_form ? "cryptographic_digest" : "calendar_arithmetic"})},
          {"application",array({seq || sqlite || digest_form ? "data processing" : "calendar and scheduling"})},
          {"construction_role",array({"transform"})},{"abstraction",array({"record sequence"})},
          {"implementation_form",array({"generated public API invocation adapter"})},
          {"platform",array({"tested Linux x86_64"})},
          {"dependencies",seq ? array({"GNU libstdc++ 15.3 algorithm headers"}) :
              sqlite ? array({"exact archived SQLite 3.53.3-1 header and libsqlite3.so.0"}) :
              digest_form ? array({"exact approved OpenSSL libcrypto.so.4 and packaged public headers"}) :
              array({"Qt6Core 6.12.0", "GNU C++17 runtime"})},
          {"resources",array({"bounded local probes; wider resource profile unknown"})},
          {"license",array({s["license"],"Local execution and isolated staged review only"})},
          {"qualification",array({qualification})}})},
      {"interface",object({{"callable",row["call"]},{"structural_input","strings"},
          {"structural_output",structural_output},{"semantic_input",seq ? "ordered byte-string records" :
                                                   text ? "ASCII byte records" : sqlite ? "signed decimal row records" :
                                                   digest_form ? "ordered byte records each at most 4096 bytes" : "strict Gregorian date records"},
          {"semantic_output",p["description"]},{"parameters",object()}})},
      {"claims",claims},
      {"source",object({{"id",s["id"]},{"revision",s["version"]},{"archive_sha256",s["sha256"]},
          {"implementation_sha256",digest(package / "bundle" / header)},{"header",header},
          {"source_registry_sha256",digest(package / grant_member)}})},
      {"fingerprint",object({{"suite_sha256",digest(package / path / "cases.json")},
          {"observations_sha256",digest(package / direct)},{"scope","Independent fixed case generator and normal emitter on frozen local dependencies"}})},
      {"property_signature",array({"effects","postconditions"})},
      {"qualification",object({{"level",qualification},{"independent",direct},{"integration",emitted},
          {"scope","Private local stage; independent downstream acceptance pending"}})}});
  validate(contract,load(package / "contract.schema.json"));
  return contract;
}

bool rebuilt(const std::string &path) {
  return path == "bundle/catalog.json" || path == "bundle/components.json" ||
      path == "bundle/providers/contracts.json" || path == "bundle/reviews.json" ||
      path == "bundle/SHA256SUMS" || path == "bundle/verification.json" ||
      path == "contracts.json" || path == "contracts.sqlite" || path == "semantic-ports.json" ||
      path == "cross-check.json" || path == "coverage.json" || path == qualified_compatibility_coverage ||
      path.starts_with("facts/") || path.starts_with("deduced/") ||
      path.starts_with("packs/brickcontracts/") || category_discovery_member(path);
}

J leading_rows(J rows, Json::ArrayIndex remove) {
  check(rows.isArray() && rows.size() >= remove,"Missing inherited contract rows");
  rows.resize(rows.size() - remove);
  return rows;
}

} // namespace

J compare_sqlite_lifecycle(const J &behavior, const J &prior, const J &baseline, bool development) {
  auto comparisons = array();
  bool equivalent = false, unresolved = !baseline["unresolved_comparisons"].empty();
  for (const auto &row : prior) {
    const auto &other = row["behavior"];
    const auto &key = other["key"], &current = behavior["key"];
    const bool comparable = current["profile"] == key["profile"] &&
        behavior["runtime_sha256"] == other["runtime_sha256"];
    const auto same = comparable && current["observations"] == key["observations"];
    check(!same || behavior["fingerprint_sha256"] == other["fingerprint_sha256"],
          "Equivalent lifecycle observations have inconsistent fingerprints");
    equivalent |= same && other["meaning"] != "unchanged_cursor";
    unresolved |= !comparable;
    auto comparison = row;
    comparison.removeMember("behavior");
    comparison["fingerprint_sha256"] = other["fingerprint_sha256"];
    comparison["verdict"] = !comparable ? "incomparable_scope" :
        same ? "same_joint_trace" : "different_joint_trace";
    comparisons.append(comparison);
  }
  const auto disposition = behavior["meaning"] == "unchanged_cursor" ? "observed-no-distinct-effect" :
      equivalent ? "equivalent-provider" : unresolved || prior.empty() ? "novelty-unresolved" :
      development ? "development-distinct-effect" : "distinct-observed";
  return object({{"disposition",disposition},{"comparisons",comparisons},{"behavior",behavior},
      {"unresolved_inventory",baseline["unresolved_comparisons"]}});
}

J verify_family_stage(const Path &package, const J &manifest,
                      const std::string &approved_parent_pin) {
  const auto &files = manifest["files"], &view = manifest["interfaces"]["scoped_family_stage"];
  auto core_view = view;
  core_view.removeMember("digest_scopes");
  check(manifest["status"] == "local family qualification stage" &&
      core_view == object({{"version",family_stage_interface},{"parent",parent_member},{"qualification",receipt_member}}),
      "Unknown scoped family catalog interface");
  const auto review = load(package / receipt_member);
  const auto grant = load(package / grant_member);
  const auto parent = load(package / parent_member);
  const auto parent_pin = review["parent_sha256"].asString();
  const auto expected_parent = approved_parent_pin.empty()
      ? "1822836cbc91f88f4be6f49895747f59e5f65aab900d8fad09689b545b6038ff" : approved_parent_pin;
  check(parent_pin == expected_parent &&
        digest(package / parent_member) == parent_pin && review["schema"] == family_stage_interface &&
        digest(package / grant_member) == review["freeze_sha256"].asString() &&
        grant["parent_sha256"] == parent_pin && grant["schema"] == family_batch_schema &&
        review["members"].isArray() && !review["members"].empty(),"Missing exact scoped family parent evidence");
  const auto &inherited = parent["files"];
  const auto rows = load(package / "contracts.json");
  const auto ports = load(package / "semantic-ports.json");
  const auto &members = review["members"];
  const auto &lifecycle_baseline = grant["sqlite_behavior_baseline"];
  const auto &lifecycle_review = review["sqlite_behavior_review"];
  const auto &digest_review = grant["digest_ordinary"];
  check(digest_review.isNull() == !view.isMember("digest_scopes"),"Digest scope index crossed its approval");
  if (!lifecycle_baseline.isNull())
    check(lifecycle_review["schema"] == sqlite_behavior_policy && lifecycle_review["development_only"] == false &&
          lifecycle_review["baseline_sha256"] == compact_hash(lifecycle_baseline) &&
          lifecycle_review["staged_distinct_additions"].isUInt() &&
          lifecycle_review["staged_distinct_additions"].asUInt() == members.size(),
          "SQLite package crossed its measured distinctness review");
  auto lifecycle_peers = lifecycle_baseline["observed_controls"];
  check(sha(dump(leading_rows(rows,members.size()))) == inherited["contracts.json"].asString() &&
        sha(dump(leading_rows(ports,2*members.size()))) == inherited["semantic-ports.json"].asString(),
        "Scoped family stage changed inherited contracts or ports");
  const auto raw = load(package / "bundle/providers/contracts.json");
  auto ids = array();
  std::set<std::string> permitted_additions{parent_member,receipt_member,grant_member};
  if (!digest_review.isNull()) {
    const auto capsule = "evidence/family-batch/digest-capsule/";
    for (const auto &name : digest_review["capsule"].getMemberNames()) {
      const auto member = capsule + name;
      check(files[member] == digest_review["capsule"][name],"Digest capsule member changed: " + member);
      permitted_additions.insert(member);
    }
    check(view["digest_scopes"] == receipt_member,"Missing bounded digest scope index");
  }
  auto inherited_raw = raw;
  // The native format index is recomputed over the actual successor rows.
  inherited_raw.removeMember("format_terms");
  inherited_raw.removeMember("entry_outcomes");
  auto &prior_rows = inherited_raw["providers"];
  auto &prior_outcomes = inherited_raw["outcomes"];
  check(prior_rows.isArray() && prior_rows.size() >= members.size(),
        "Missing scoped family provider rows");
  for (Json::ArrayIndex i=0; i<members.size(); ++i) {
    const auto &m = members[i];
    const auto id = m["capability"].asString();
    const auto path = prefix(id);
    const auto result = load(project_file(package,path + "/result.json"));
    const auto integration = load(project_file(package,path + "/integration.json"));
    const auto &r = integration["row"], &arms = integration["arms"];
    const auto &c = rows[rows.size() - members.size() + i];
    const auto cases = load(package / path / "cases.json");
    const auto direct = load(package / path / "standalone.json");
    const bool sqlite = result["declaration"]["form"] == sqlite_lifecycle_form;
    const bool digest_form = result["declaration"]["form"] == digest_ordinary_form;
    if (digest_form) {
      verify_digest_ordinary_member(package / path,result,grant);
      check(m["scope"] == path + "/scope.json" && m["scope_sha256"] == files[m["scope"].asString()],
            "Digest scope changed after qualification");
    } else if (sqlite)
      verify_sqlite_lifecycle_evidence(package / path,result);
    else
      verify_family_observation(load(package / path / "inference.json"),result["profile"]);
    if (!lifecycle_baseline.isNull()) {
      const auto &behavior = result["behavior"];
      const auto &job = result["declaration"]["job"].asString();
      check(sqlite && result["novelty_review"] == lifecycle_review["decisions"][job] &&
            result["novelty_review"]["behavior"] == behavior &&
            result["novelty_review"]["disposition"] == "distinct-observed" &&
            compare_sqlite_lifecycle(behavior,lifecycle_peers,lifecycle_baseline,false)["disposition"] ==
                "distinct-observed","SQLite staged behavior is equivalent or unsupported: " + id);
      lifecycle_peers.append(object({{"behavior",behavior}}));
    }
    const auto &result_source = result["source"];
    bool authority = false;
    for (const auto &p : grant["packages"])
      authority = authority || (p["id"] == result_source["id"] && p["sha256"] == result_source["sha256"] &&
                                 p["version"] == result_source["version"] && p["signer"] == result_source["signer"]);
    check(r["id"] == id && result["capability"] == id && c["capability_id"] == id &&
          authority && m["contract_sha256"] == sha(dump(c)) && m["binding"] == file_binding_identity(r,package / "bundle") &&
          c == make_contract(package,result,r) && result["disposition"] == "ordinary-qualified" &&
          std::count(raw["providers"].begin(),raw["providers"].end(),r) == 1 &&
          arms["baseline"]["plans"] == 0 && arms["removed"]["plans"] == 0 && arms["staged"]["plans"] == 1 &&
          (digest_form || direct["observations"].size() == cases.size()) &&
          arms["staged"]["observations"].size() == cases.size(),
          "Scoped family qualification does not join to the exact provider: " + id);
    if (!sqlite && !digest_form)
      for (Json::ArrayIndex j=0; j<cases.size(); ++j)
        check(direct["observations"][j] == cases[j]["json"],"Scoped family oracle differs from observed results");
    check(file_binding_identity(r,package / "bundle")["header_sha256"] ==
          digest(package / path / "adapter.hpp"),"Scoped family stored adapter differs from binding");
    permitted_additions.insert("bundle/" + c["source"]["header"].asString());
    check(prior_rows.size() && prior_rows[prior_rows.size() - members.size() + i] == r &&
          prior_outcomes[id]["meaning"] == c["description"],
          "Family row order or outcome differs from its qualification");
    prior_outcomes.removeMember(id);
    ids.append(id);
    for (const auto &part : files.getMemberNames())
      if (part.starts_with(path + "/"))
        permitted_additions.insert(part);
  }
  prior_rows.resize(prior_rows.size() - members.size());
  // Keep the original format-independent registration bytes as a pinned comparator.
  constexpr auto raw_member = "evidence/family-batch/parent-bindings.json";
  permitted_additions.insert(raw_member);
  check(digest(package / raw_member) == inherited["bundle/providers/contracts.json"].asString(),
        "Scoped family parent definitions differ");
  auto expected_raw = load(package / raw_member);
  expected_raw.removeMember("format_terms");
  expected_raw.removeMember("entry_outcomes");
  check(inherited_raw == expected_raw,"Scoped family stage changed the inherited provider graph");
  for (const auto &member : inherited.getMemberNames())
    if (!rebuilt(member))
      check(files[member] == inherited[member],"Scoped family stage changed inherited material: " + member);
  for (const auto &member : files.getMemberNames())
    check(inherited.isMember(member) || rebuilt(member) || permitted_additions.contains(member),
          "Unexpected scoped family stage member: " + member);

  const auto record = load(package / qualified_records);
  auto exact = array();
  for (const auto &entry : record["records"])
    exact.append(entry["binding"]);
  verify_exact_binding_table(package / "contracts.sqlite", exact);
  Database db(package / "contracts.sqlite",true);
  check_semantic_ports(package,ports,rows,raw["providers"]);
  verify_semantic_index(db,ports);
  verify_qualified_categories(package,load(package / qualified_parent),record["records"],
                              manifest["interfaces"]["category_coverage"],category_discovery_interface());
  return ids;
}

void rebuild_additive_projections(const Path &package, const Path &reader) {
  rebuild_review_projections(package,reader);
  const auto discovery = category_discovery_interface();
  for (const auto *field : {"lexical_pack","facts","rules"})
    fs::remove_all(package / discovery[field].asString());
  const auto records = load(package / qualified_records)["records"];
  auto exact = array();
  for (const auto &record : records)
    exact.append(record["binding"]);
  add_exact_binding_table(package / "contracts.sqlite",exact);
  build_qualified_categories(package,records);
}

void stage_family_batch(const J &batch, const Path &work, const Path &out) {
  const Path parent = batch["parent"].asString(), package = out / ".package";
  verify(parent,batch["parent_sha256"].asString());
  auto tasks = array(), results = object(), provenance = object(), blocked = object();
  const auto &baseline = batch["freeze"]["sqlite_behavior_baseline"];
  const bool development = batch["development_controls"].asBool();
  auto compared = baseline["observed_controls"], decisions = object();
  unsigned observed = 0, equivalent = 0, no_effect = 0, unresolved = 0, development_only = 0;
  Files headers;
  for (const auto &job : batch["candidates"].getMemberNames()) {
    const auto folder = work / job;
    auto result = load(folder / "result.json");
    if (!baseline.isNull()) {
      if (result["disposition"] != "ordinary-lifecycle-observed") {
        blocked[job] = result;
        continue;
      }
      check(result["declaration"] == batch["candidates"][job] &&
            result["declaration"]["fixture"] == development,
            "SQLite comparison differs from the scheduled declaration");
      const auto tested = load(folder / "tested-programs.json");
      check(tested["phase"] == job &&
            tested["checked_outputs"]["standalone.json"] == digest(folder / "standalone.json") &&
            tested["checked_outputs"]["integration.json"] == digest(folder / "integration.json") &&
            tested["program_sha256"]["direct"] == load(folder / "standalone.json")["binary_sha256"] &&
            tested["program_sha256"]["staged/program"] ==
                load(folder / "integration.json")["arms"]["staged"]["binary_sha256"],
            "SQLite comparison lacks committed program evidence");
      const auto behavior = sqlite_observed_behavior(folder,result,development);
      check(behavior == result["behavior"],"SQLite worker fingerprint differs from its observations");
      auto review = compare_sqlite_lifecycle(behavior,compared,baseline,development);
      const auto checkpoint_pin = digest(folder / "checkpoint.json");
      review["candidate"] = object({{"declaration_sha256",compact_hash(result["declaration"])},
          {"source_sha256",result["source"]["sha256"]},{"checkpoint_sha256",checkpoint_pin}});
      decisions[job] = review;
      compared.append(object({{"origin","batch_peer"},{"job",job},{"checkpoint_sha256",checkpoint_pin},
                              {"behavior",behavior}}));
      const auto &verdict = review["disposition"];
      ++observed;
      equivalent += verdict == "equivalent-provider";
      no_effect += verdict == "observed-no-distinct-effect";
      unresolved += verdict == "novelty-unresolved";
      development_only += verdict == "development-distinct-effect";
      if (verdict != "distinct-observed") {
        blocked[job] = object({{"disposition",verdict},{"capability",result["capability"]},
                              {"checkpoint_sha256",checkpoint_pin}});
        continue;
      }
      result["disposition"] = "ordinary-qualified";
      result["novelty_review"] = review;
    }
    if (result["disposition"] != "ordinary-qualified") {
      blocked[job] = result;
      continue;
    }
    const auto id = result["capability"].asString();
    check(result["declaration"] == batch["candidates"][job] &&
          result["profile"]["preparation_control"] != true,
          "Family staging found a crossed qualification or development control");
    if (results.isMember(id)) {
      blocked[job] = object({{"disposition","alternative_provider"},{"capability",id}});
      continue;
    }
    results[id] = result;
    tasks.append(result["task"]);
    provenance[id] = load(folder / "provenance.json");
    headers[id] = bytes(folder / "adapter.hpp");
  }
  auto summary = object({{"schema",family_stage_interface},{"parent_sha256",batch["parent_sha256"]},
      {"qualification_attempts",batch["candidates"].size()},{"pending",blocked},{"members",array()},
      {"freeze_sha256",batch["freeze_sha256"]},{"registry_candidate_edits",0},{"model_calls",0},
      {"production_activation",false}});
  if (!baseline.isNull())
    summary["sqlite_behavior_review"] = object({{"schema",sqlite_behavior_policy},
        {"baseline_sha256",compact_hash(baseline)},{"development_only",development},
        {"ordinary_observed",observed},{"equivalent_providers",equivalent},{"observed_no_effect",no_effect},
        {"unresolved_novelty",unresolved},{"development_distinct_effects",development_only},
        {"staged_distinct_additions",tasks.size()},{"decisions",decisions}});
  if (tasks.empty()) {
    write(out / "result.json",summary);
    return;
  }
  fs::copy(parent,package,fs::copy_options::recursive);
  auto base = read_tree(parent / "bundle");
  auto files = register_tasks(base,tasks,headers,provenance,out);
  auto bundle_pin = seal(files);
  for (const auto &[file,content] : files)
    if (!base.contains(file) || base.at(file) != content)
      save(package / "bundle" / file,content);
  // Preserve exact receipts and build inputs, with no transient test executables.
  auto contracts = load(parent / "contracts.json"), ports = load(parent / "semantic-ports.json");
  const auto definitions = parse(files.at("providers/contracts.json"));
  write(package / grant_member,batch["freeze"]);
  for (const auto &task : tasks) {
    const auto id = task["id"].asString();
    const auto &res = results[id];
    const auto src = work / res["declaration"]["job"].asString(), dest = package / prefix(id);
    fs::create_directories(dest);
    for (const auto *file : {"adapter.hpp","client.cpp","cases.json","typed-goal.json",
                             "provenance.json","standalone.json","integration.json","tested-programs.json","inference.json"})
      fs::copy_file(src / file,dest / file);
    if (baseline.isNull())
      fs::copy_file(src / "result.json",dest / "result.json");
    else
      write(dest / "result.json",res);
    if (res["declaration"]["form"] == sqlite_lifecycle_form)
      fs::copy_file(src / "reference.json",dest / "reference.json");
    if (res["declaration"]["form"] == digest_ordinary_form)
      for (const auto *file : {"scope.json","terminal-checkpoint.json","component.hpp","main.cpp","resolved-runtime.txt"})
        fs::copy_file(src / file,dest / file);
    fs::copy(src / "notices",dest / "notices",fs::copy_options::recursive);
    const auto r = select_binding(definitions["providers"],id,"miner_" + id,"strings",task["to"].asString());
    const auto c = make_contract(package,res,r);
    contracts.append(c);
    for (const auto &port : semantic_ports(c,r,J()))
      ports.append(port);
    auto entry = object({{"capability",id},{"contract_sha256",sha(dump(c))},
        {"binding",file_binding_identity(r,package / "bundle")},{"source_family",res["declaration"]["family"]}});
    if (res["declaration"]["form"] == digest_ordinary_form) {
      entry["scope"] = prefix(id) + "/scope.json";
      entry["scope_sha256"] = digest(package / entry["scope"].asString());
    }
    summary["members"].append(entry);
  }
  if (batch["freeze"].isMember("digest_ordinary"))
    fs::copy(work / "digest-capsule",package / "evidence/family-batch/digest-capsule",fs::copy_options::recursive);
  save(package / parent_member,bytes(parent / "manifest.json"));
  save(package / "evidence/family-batch/parent-bindings.json",bytes(parent / "bundle/providers/contracts.json"));
  write(package / receipt_member,summary);
  write(package / "contracts.json",contracts);
  write(package / "semantic-ports.json",ports);
  rebuild_additive_projections(package,out / "tantivy-query");
  auto manifest = load(parent / "manifest.json");
  manifest["bundle_sha256"] = bundle_pin;
  manifest["status"] = "local family qualification stage";
  manifest["interfaces"]["category_coverage"] = qualified_category_interface();
  manifest["interfaces"]["scoped_family_stage"] = object({{"version",family_stage_interface},
      {"parent",parent_member},{"qualification",receipt_member}});
  if (batch["freeze"].isMember("digest_ordinary"))
    manifest["interfaces"]["scoped_family_stage"]["digest_scopes"] = receipt_member;
  fs::remove(package / "manifest.json");
  manifest["files"] = tree_hashes(package);
  write(package / "manifest.json",manifest);
  auto pin = digest(package / "manifest.json");
  auto proof = verify(package,pin);
  check(proof.size() == summary["members"].size(),"Family package readback changed the staged set");
  auto live = review_projected_contracts(package,out);
  auto exact = review_qualified_projections(package,out);
  write(out / "projection-readback.json",object({{"manifest_sha256",pin},{"compatibility",live},{"qualified_parent_view",exact}}));
  summary["manifest_sha256"] = pin;
  write(out / "result.json",summary);
  fs::rename(package,out / "package");
}
} // namespace v5
