#include "family_batch.hpp"
#include "digest_qualification.hpp"
#include "png_qualification.hpp"
#include "sqlite_projection.hpp"
#include "database.hpp"
#include "declaration_rank.hpp"
#include "upstream_documentation.hpp"
#include <algorithm>
#include <charconv>
#include <optional>
#include <regex>

namespace v5 {
J family_launch_registry() {
  const auto path = v5_root() / "family-launch-authorities.json";
  check(fs::is_regular_file(path) && !fs::is_symlink(path),"Missing trusted family launch registry");
  const auto registry = load(path);
  const auto &ordinary = registry["ordinary_digest_decisions"];
  const auto &cumulative = registry["cumulative_digest_returns"];
  check(registry["schema"] == "unllm.family-launch-authorities/1" && registry["approvals"].isObject() &&
        registry.size() == 2u + registry.isMember("ordinary_digest_decisions") + registry.isMember("cumulative_digest_returns") &&
        (!registry.isMember("ordinary_digest_decisions") || ordinary.isArray()) &&
        (!registry.isMember("cumulative_digest_returns") || cumulative.isObject()),
        "Invalid trusted family launch registry");
  return registry;
}
namespace {
J pinned_input(const Path &file, const J &pin) {
  check(pin.isString() && fs::is_regular_file(file) && !fs::is_symlink(file) &&
        fs::file_size(file) <= 2 * 1024 * 1024,"Missing or unsafe family preflight input");
  const auto input = bytes(file);
  check(sha(input) == pin.asString(),"Family preflight input pin differs: " + file.filename().string());
  return parse(input);
}

J frame_metadata_preflight(const Path &parent, const std::string &pin, const J &spec,
                           const std::string &proposal_pin) {
  check(spec.size() == 5 && spec["baseline"] == object({{"path",parent.string()},{"sha256",pin}}) &&
        digest(parent / "manifest.json") == pin,"Frame preflight crossed its comparison catalog");
  const auto &limits = spec["limits"], &inputs = spec["inputs"];
  const auto defaults = load(v5_root() / "sources.json")["queue_policy"]["limits"];
  check(limits.size() == 9 && limits["workers"] == 1 && limits["download_bytes"] == 0 &&
        limits["candidate_cap"] == 2 && limits["max_attempts"] == 1 && limits["wall_seconds"].asUInt() <= 600 &&
        limits["wall_seconds"].asUInt() > 0 && inputs.size() == 6,
        "Frame proposal exceeded its bounded discovery scope");
  for (const auto *key : {"wall_seconds_per_step","cpu_seconds_per_process","address_space_mib_per_process","disk_mib_per_run"})
    check(limits[key].isUInt() && limits[key].asUInt() > 0 && limits[key].asUInt() <= defaults[key].asUInt(),
          "Frame metadata resource cap exceeds queue policy");
  check(spec["scope"] == object({{"max_bytes",4096},{"result","tagged_unsigned_extent"},
      {"observation","first_frame_only"},{"skippable_frames","excluded"},{"phase","read_only_preflight"}}),
      "Frame metadata qualification scope is unsupported");

  const auto cohort = load(pinned_projection_input(inputs["cohort"]));
  const auto batch = load(pinned_projection_input(object({{"path",(Path(cohort["queue"].asString()) / "batch.json").string()},
      {"sha256",cohort["batch_sha256"]}}),16 * 1024 * 1024));
  const auto snapshot = load(pinned_projection_input(inputs["snapshot"],16 * 1024 * 1024));
  const auto &packet = snapshot["packet"];
  check(cohort["schema"] == "unllm.unfamiliar-source-cohort-review/1" &&
        cohort["baseline_sha256"] == pin && cohort["resume_exact"] == true && cohort["candidate_attempts"] == 0 &&
        snapshot["packet_sha256"] == sha(dump(packet,false)),"Unverified frame declaration checkpoint");
  unsigned matches = 0;
  for (const auto &entry : batch["nomination"]["exploratory"]["cohort"]["source_checkpoints"])
    matches += entry["sha256"] == inputs["snapshot"]["sha256"];
  check(matches == 1,"Frame header snapshot is outside the completed survey");
  const auto module = registered_module(load(pinned_projection_input(cohort["registry"])),packet["module"].asString());
  verify_public_callable_source(module,packet);
  const auto source = packet["source"];
  const auto signature = run({"gpgv","--keyring",source["keyring"]["path"].asString(),"--status-fd","1",
      source["signature"]["path"].asString(),source["package"]["path"].asString()},{.seconds=10,.max_output_bytes=65536});
  check(signature.find("VALIDSIG " + source["signer"].asString() + " ") != signature.npos,
        "Frame metadata source signature changed");
  const auto leads = load(pinned_projection_input(inputs["declarations"]));
  const auto &declarations = leads["declarations"];
  check(leads["source"] == source && source["source_id"] == "zstd" && declarations.size() == 3,
        "Frame metadata declarations crossed their signed source");
  for (const auto &row : declarations)
    check(std::count(packet["scanned_callables"].begin(),packet["scanned_callables"].end(),row) == 1,
          "Frame metadata call is absent from the signed declaration cohort");
  const auto witnesses = declaration_sites(packet,declarations);

  const auto archive = source["package"]["path"].asString();
  const auto runtime = load(pinned_projection_input(inputs["runtime"]));
  const auto elf = pinned_projection_input(object({{"path",runtime["path"]},{"sha256",runtime["sha256"]}}),2 * 1024 * 1024);
  const auto library_bytes = run({"bsdtar","-xOf",archive,runtime["member"].asString()},
                                  {.seconds=10,.max_output_bytes=2 * 1024 * 1024});
  check(runtime["source_sha256"] == source["package"]["sha256"] && sha(library_bytes) == runtime["sha256"].asString(),
        "Frame runtime did not come from the signed archive");
  const auto dynamic = run({"readelf","-dW",elf},{.seconds=5,.max_output_bytes=65536});
  const auto exports = run({"readelf","--dyn-syms","-W",elf},{.seconds=5,.max_output_bytes=256 * 1024});
  auto needed = array();
  const std::regex dependency(R"(Shared library: \[([^\]]+)\])");
  for (auto it = std::sregex_iterator(dynamic.begin(),dynamic.end(),dependency); it != std::sregex_iterator(); ++it)
    needed.append((*it)[1].str());
  check(sha(dynamic) == runtime["dynamic_sha256"].asString() && needed == array({"libc.so.6"}),
        "Frame runtime has an unresolved dependency closure");
  for (const auto &row : declarations)
    check(exports.find(" " + row["symbol"].asString() + "\n") != exports.npos,
          "Signed frame runtime does not export the frozen declaration");
  const auto notice = pinned_projection_input(inputs["license"]);
  const auto materials = packaged_evidence_members(archive,{"usr/share/licenses/zstd/LICENSE"});
  check(sha(materials.at("usr/share/licenses/zstd/LICENSE")) == digest(notice),"Frame license differs from the signed package");

  const auto oracle = load(pinned_projection_input(inputs["oracle"]));
  const auto &cases = oracle["cases"];
  check(oracle["schema"] == "unllm.development-zstd-frame-oracle/1" && oracle["candidate_execution"] == false &&
        cases.size() >= 8 && cases.size() <= 16,"Missing bounded independent frame cases");
  std::set<std::string> names, outcomes;
  for (const auto &row : cases) {
    const auto hex = row["frame_hex"].asString();
    check(names.insert(row["name"].asString()).second && hex.size() % 2 == 0 &&
          hex.size() / 2 <= spec["scope"]["max_bytes"].asUInt() &&
          hex.find_first_not_of("0123456789abcdef") == hex.npos,"Invalid frame reference bytes");
    for (const auto *field : {"declared_size","compressed_extent"}) {
      const auto &result = row[field];
      const auto status = result["status"].asString();
      check((status == "known" && result.size() == 2 && result["bytes"].isUInt64()) ||
            ((status == "unknown" || status == "invalid") && result.size() == 1),
            "Frame metadata oracle conflates byte values with status");
      outcomes.insert(status);
    }
  }
  check(outcomes == std::set<std::string>{"known","unknown","invalid"},"Frame oracle lost a status distinction");
  return object({{"schema","unllm.frame-metadata-preflight/1"},{"proposal_sha256",proposal_pin},{"baseline",spec["baseline"]},
      {"cited_declarations",witnesses},{"scope",spec["scope"]},{"limits",limits},{"source",source},{"runtime",runtime},
      {"dependency_pins",object({{"libc.so.6",digest("/usr/lib/libc.so.6")},
          {"loader",digest("/usr/lib/ld-linux-x86-64.so.2")}})},{"oracle",inputs["oracle"]},{"cases",cases.size()},
      {"can_launch",false},{"first_blocker","Frame metadata needs a native tagged-result qualification worker and an exact execution grant"},
      {"candidate_attempts",0},{"reserved",false},{"staged",0},{"production_activation",false}});
}
} // namespace

J preflight_frame_execution(const Path &parent, const std::string &pin, const Path &proposal,
                            const std::string &proposal_pin) {
  const auto spec = load(pinned_projection_input(object({{"path",proposal.string()},{"sha256",proposal_pin}})));
  const auto &review = spec["reviewed_preflight"];
  const auto earlier = load(pinned_projection_input(review["proposal"]));
  check(spec["schema"] == frame_execution_schema && spec.size() == 6 &&
        earlier["schema"] == frame_metadata_proposal_schema &&
        earlier["baseline"] == spec["baseline"] && earlier["inputs"] == spec["inputs"] &&
        earlier["limits"] == spec["limits"],"Frame execution crossed the reviewed preflight");
  auto scope = earlier["scope"];
  scope["phase"] = "bounded_standalone_qualification";
  check(scope == spec["scope"],"Frame execution widened the reviewed scope");
  const auto reproduced = frame_metadata_preflight(parent,pin,earlier,review["proposal"]["sha256"].asString());
  check(dump(reproduced) == dump(load(pinned_projection_input(review["receipt"]))),
        "Frozen read-only frame preflight no longer reproduces");

  const auto registry = family_launch_registry();
  const auto &approval = registry["approvals"][proposal_pin];
  J grant;
  if (!approval.isNull()) {
    const auto path = proposal.parent_path() / "launch-decision.txt";
    const auto decision = load(pinned_projection_input(object({{"path",path.string()},{"sha256",approval["decision_sha256"]}})));
    check(approval.size() == 2 && approval["kind"] == "scored-frame-metadata" &&
          decision["decision"] == "approved" && decision["kind"] == approval["kind"] &&
          decision["proposal"] == object({{"path",proposal.string()},{"sha256",proposal_pin}}) &&
          decision["source_package"] == reproduced["source"]["package"] &&
          decision["upstream_signer"] == reproduced["source"]["signer"] &&
          decision["library_sha256"] == reproduced["runtime"]["sha256"] &&
          decision["dependency_pins"] == reproduced["dependency_pins"] &&
          decision["oracle"] == spec["inputs"]["oracle"] && decision["limits"] == spec["limits"] &&
          decision["scope"] == scope && decision["production_activation"] == false &&
          decision["eligible_calls"] == array({"ZSTD_getFrameContentSize","ZSTD_findFrameCompressedSize"}) &&
          decision["classification_helper"] == "ZSTD_isError",
          "Frame launch decision crossed the source, oracle or execution budget");
    grant = approval;
  }
  auto candidates = array();
  for (auto row : reproduced["cited_declarations"]) {
    if (row["symbol"] == "ZSTD_getFrameContentSize")
      row["oracle_field"] = "declared_size";
    else if (row["symbol"] == "ZSTD_findFrameCompressedSize")
      row["oracle_field"] = "compressed_extent";
    else {
      check(row["symbol"] == "ZSTD_isError","Unexpected frame classifier");
      continue;
    }
    candidates.append(row);
  }
  check(candidates.size() == 2,"Expected two exact first-frame operations");
  const auto id = "v5-family-" + proposal_pin;
  const auto location = runs / id;
  const auto reservation = runs / ("." + id + "-reservation.json");
  return object({{"schema","unllm.family-batch-preflight/1"},{"dispatch_schema",frame_dispatch_schema},
      {"proposal_sha256",proposal_pin},{"parent_sha256",pin},{"launch_authority",grant},
      {"can_launch",!grant.isNull()},{"first_blocker",grant.isNull() ? "missing exact frame metadata launch grant" : ""},
      {"limits",spec["limits"]},{"scope",scope},{"candidates",candidates},{"evidence",reproduced},
      {"inputs",spec["inputs"]},{"reviewed_preflight",review},{"candidate_attempts",0},
      {"proposed_locations",object({{"root",location.string()},{"queue",(location / "scored").string()},
          {"reservation",reservation.string()}})},{"reserved",fs::exists(reservation)},{"production_activation",false}});
}

J sqlite_lifecycle_reference(const J &fixture) {
  // Model the declared query with integers and indices only. The already
  // reviewed fixture supplies signed values, duplicate keys and row order.
  std::vector<Json::Int64> records;
  for (const auto &row : fixture["cases"][0u]["rows"]) {
    const auto sequence = row[4u].asString();
    Json::Int64 value{};
    const auto number = std::from_chars(sequence.data(),sequence.data()+sequence.size(),value);
    check(number.ec == std::errc{} && number.ptr == sequence.data()+sequence.size(),
          "Reference fixture does not contain an exact signed record key");
    records.push_back(value);
  }
  check(fixture["cases"][0u]["name"] == "ordered" && records.size() > 3 &&
        std::is_sorted(records.begin(),records.end()) &&
        std::adjacent_find(records.begin(),records.end()) != records.end(),
        "Reference fixture lacks ordered duplicate records");
  const auto prefix_control = fixture["cases"][0u]["rows"][0u][3u].asString();
  const auto negative_control = fixture["cases"][0u]["rows"][2u][3u].asString();
  check(prefix_control == "0" && negative_control == "-1","Signed reference controls changed");
  records.insert(records.begin(),{ -1,0 });
  struct Cursor {
    std::optional<Json::Int64> bound;
    std::size_t next = 0;
  };
  const auto drain = [&](Cursor cursor) {
    auto out = array();
    for (; cursor.bound && cursor.next < records.size(); ++cursor.next)
      if (records[cursor.next] >= *cursor.bound)
        out.append(records[cursor.next]);
    return out;
  };
  const auto lower = records[3];
  const auto first = std::lower_bound(records.begin(),records.end(),lower);
  const Cursor a{lower,static_cast<std::size_t>(first-records.begin()+1)}, b{records[0],1};
  const auto trace = [&](Cursor first_handle, Cursor second_handle) {
    return object({{"a_remaining",drain(first_handle)},{"b_remaining",drain(second_handle)}});
  };
  const auto rewind = trace({a.bound,0},b);
  const auto noop = trace(a,b);
  const auto reset_and_clear = trace({std::nullopt,0},b);
  const auto shared_state = trace({a.bound,0},{b.bound,0});
  check(rewind["a_remaining"].size() == noop["a_remaining"].size()+1u &&
        rewind["b_remaining"] == noop["b_remaining"] && reset_and_clear["a_remaining"].empty() &&
        !rewind["a_remaining"].empty() && rewind["b_remaining"] != shared_state["b_remaining"],
        "Independent reference cannot distinguish these lifecycle outcomes");
  auto rows = array();
  for (auto value : records)
    rows.append(value);
  return object({{"model","ordered-bound-integer-statement/1"},{"rows",rows},
      {"query","Finite ordered integer rows with value >= one signed parameter. An unbound parameter matches no rows."},
      {"initial",object({{"a_bound",lower},{"b_bound",*b.bound},{"passed_rows_per_handle",1}})},
      {"predictions",object({{"rewind_preserve_binding",rewind},{"unchanged_cursor",noop},
          {"rewind_clear_binding",reset_and_clear},{"incorrect_shared_reset",shared_state}})},
      {"scope","Reference traces only. Exact admissible states, observable errors and ownership must be established before invoking a declaration."}});
}

namespace {
bool mentions_lifecycle(const J &name) {
  static const std::regex label(R"((statement|cursor).*(rewind|reset|binding)|(rewind|reset|binding).*(statement|cursor))");
  return std::regex_search(name.asString(),label);
}

J verify_sqlite_development(const J &selection, const J &runtime, const std::string &parent_pin) {
  check(selection.isObject() && selection.size() == 2 && selection["run"].isString() &&
        selection["checkpoint_sha256"].isString(),"Invalid prepared SQLite development receipt reference");
  const Path work = selection["run"].asString();
  check_corpus(work);
  check(work.filename() == "development" && fs::canonical(work) == work,
        "Expected the isolated development queue");
  const auto status = queue_status(work);
  const auto batch = load(work / "batch.json");
  const auto &growth = status["outcomes"]["new_distinct_capabilities"];
  check(batch["development_controls"] == true && batch["parent_sha256"] == parent_pin &&
        batch["freeze"].isMember("sqlite_lifecycle_control") && status["cancelled"] == false &&
        status["jobs"].size() == 1 && growth.isUInt() && growth.asUInt() == 0,
        "SQLite control receipt crossed the prepared-only queue");
  const auto &job = status["jobs"][0u];
  check(job["name"] == "family-sqlite-1" && job["state"] == "done" &&
        job["receipt_sha256"] == selection["checkpoint_sha256"],
        "SQLite prepared control checkpoint differs");
  const auto path = work / job["name"].asString();
  const auto checkpoint = pinned_input(path / "checkpoint.json",selection["checkpoint_sha256"]);
  auto hashes = tree_hashes(path);
  hashes.removeMember("checkpoint.json");
  check(sha(dump(hashes)) == checkpoint["tree_sha256"].asString(),
        "Prepared SQLite lifecycle checkpoint payload changed");
  const auto result = load(path / "result.json"), direct = load(path / "standalone.json");
  const auto integration = load(path / "integration.json"), tests = load(path / "tested-programs.json");
  const auto &arms = integration["arms"];
  const auto inferred = load(path / "inference.json");
  const auto &soname = runtime["soname"].asString();
  const auto &direct_link = direct["build"]["resolved_libraries"][soname];
  const auto &ordinary_link = arms["staged"]["build"]["resolved_libraries"][soname];
  check(result["disposition"] == "prepared-control-passed" && result["profile"]["preparation_control"] == true &&
        result["qualification_credit"] == 0 && result["new_distinct_capabilities"] == 0 &&
        result["state_refusal"] == object({{"state","unsupported"},{"invocations",0}}) &&
        inferred["matching"] == array({"rewind_preserve_binding"}) &&
        arms["baseline"]["plans"] == 0 && arms["removed"]["plans"] == 0 && arms["staged"]["plans"] == 1 &&
        arms["staged"]["observations"].size() == 3 &&
        direct_link["sha256"] == runtime["exact_runtime_sha256"] &&
        ordinary_link["sha256"] == runtime["exact_runtime_sha256"] &&
        tests["checked_outputs"]["standalone.json"] == hashes["standalone.json"] &&
        tests["checked_outputs"]["integration.json"] == hashes["integration.json"],
        "SQLite prepared control does not carry the ordinary and archived-runtime verdicts");
  return object({{"checkpoint_sha256",selection["checkpoint_sha256"]},{"run",selection["run"]},
      {"direct_receipt_sha256",hashes["standalone.json"]},{"ordinary_receipt_sha256",hashes["integration.json"]},
      {"qualification_credit",0}});
}

J observed_controls(const Path &work, const J &jobs, const std::string &ledger_pin,
                    const std::string &parent_pin, const J &runtime, const std::string &origin) {
  check_corpus(work);
  check(work.filename() == "development" && fs::canonical(work) == work &&
        digest(work / "queue.sqlite") == ledger_pin,"SQLite baseline ledger changed");
  Database ledger(work / "queue.sqlite",true);
  const auto environment = ledger.query("SELECT value FROM config WHERE key='environment'");
  const auto config = ledger.query("SELECT value FROM config WHERE key='config_hash'");
  const auto batch = load(work / "batch.json");
  check(environment.size() == 1 && config.size() == 1 &&
        sha(environment[0][0]) == config[0][0] &&
        parse(environment[0][0])["batch_sha256"] == sha(dump(batch)) &&
        batch["development_controls"] == true && batch["parent_sha256"] == parent_pin,
        "SQLite baseline was not committed against this development parent");
  const auto rows = ledger.query("SELECT name,id,state,attempts,receipt FROM job ORDER BY name");
  check(rows.size() == jobs.size(),"SQLite baseline job inventory differs");
  auto observations = array();
  for (const auto &row : rows) {
    const auto &name = row[0];
    check(jobs[name] == row[4] && row[2] == "done" && row[3] == "1",
          "SQLite baseline job was not committed: " + name);
    const auto path = work / name;
    const auto checkpoint = pinned_input(path / "checkpoint.json",jobs[name]);
    auto hashes = tree_hashes(path);
    hashes.removeMember("checkpoint.json");
    const auto &decl = batch["candidates"][name];
    auto result = load(path / "result.json");
    const auto provenance = load(path / "provenance.json");
    const auto tested = load(path / "tested-programs.json");
    const auto direct = load(path / "standalone.json"), ordinary = load(path / "integration.json");
    check(checkpoint["job_id"] == row[1] && checkpoint["attempt"] == 1 &&
          checkpoint["tree_sha256"] == sha(dump(hashes)) &&
          result["profile"]["preparation_control"] == true &&
          result["new_distinct_capabilities"] == 0 && result["qualification_credit"] == 0 &&
          decl["form"] == sqlite_lifecycle_form && provenance["declaration_sha256"] == compact_hash(decl) &&
          provenance["implementation_sha256"] == hashes["adapter.hpp"] &&
          result["source"]["isolated_runtime"] == runtime &&
          tested["phase"] == name && tested["config_sha256"] == config[0][0] &&
          tested["checked_outputs"]["standalone.json"] == hashes["standalone.json"] &&
          tested["checked_outputs"]["integration.json"] == hashes["integration.json"] &&
          tested["program_sha256"]["direct"] == direct["binary_sha256"] &&
          tested["program_sha256"]["staged/program"] == ordinary["arms"]["staged"]["binary_sha256"],
          "SQLite baseline binding, runtime or program receipts differ: " + name);
    if (!result.isMember("declaration") && batch["freeze"].isMember("sqlite_lifecycle_control")) {
      // The original prepared receipt keeps the declaration in the frozen
      // queue and the matched meaning in its checkpointed observation.
      result["declaration"] = decl;
      const auto inference = load(path / "inference.json");
      result["observed_meaning"] = inference["matching"][0u];
    }
    check(result["declaration"] == decl,"SQLite baseline declaration differs from its committed job");
    observations.append(object({{"origin",origin},{"job",name},{"symbol",decl["symbol"]},
        {"source_sha256",result["source"]["sha256"]},{"declaration_sha256",provenance["declaration_sha256"]},
        {"adapter_sha256",hashes["adapter.hpp"]},{"checkpoint_sha256",jobs[name]},
        {"direct_sha256",hashes["standalone.json"]},{"ordinary_sha256",hashes["integration.json"]},
        {"behavior",sqlite_observed_behavior(path,result,true)}}));
  }
  return observations;
}
} // namespace

J sqlite_behavior_baseline(const Path &parent, const std::string &pin, const J &runtime) {
  const auto prepared = runs / "v5-sqlite-lifecycle-control-mjFCXBMf";
  const auto documented = runs / "v5-sqlite-doc-dispatch-rdNx8Dz6";
  constexpr auto prepared_pin = "57b9ba7a88e3832818da9dd28e50526cd16f80c5a60848ae097401ebf1b9c87d";
  constexpr auto documented_pin = "24ef5c3cf530db9a00cc5ab6ca7af1ca1ed2923520b7becf9b222cc0888bfa92";
  constexpr auto prepared_ledger = "e5b32ae09b2a4f2359e8a24f9fc4ce8e4ff3b7d9846cfd2f60458e2ff6da8c96";
  const auto a = pinned_input(prepared / "verification.json",prepared_pin);
  const auto b = pinned_input(documented / "verification.json",documented_pin);
  const Path first_job = a["checkpoint"].asString();
  check(first_job.parent_path().parent_path() == prepared / "development" && b["real_jobs"] == 0,
        "SQLite behavior controls crossed their development scopes");
  auto observed = observed_controls(prepared / "development",
      object({{first_job.parent_path().filename().string(),a["checkpoint_sha256"]}}),prepared_ledger,pin,runtime,"prepared");
  auto fixtures = object();
  for (const auto &job : b["jobs"])
    fixtures[job["job"].asString()] = job["checkpoint_sha256"];
  const auto additional = observed_controls(b["development_queue"].asString(),fixtures,b["ledger_sha256"].asString(),
                                            pin,runtime,"documented_fixture");
  for (const auto &row : additional)
    observed.append(row);

  const auto manifest = pinned_input(parent / "manifest.json",pin);
  const auto &files = manifest["files"];
  const auto components = pinned_input(parent / "bundle/components.json",files["bundle/components.json"]);
  const auto definitions = pinned_input(parent / "bundle/providers/contracts.json",files["bundle/providers/contracts.json"]);
  constexpr auto retained_pin = "945e92213e9236a6e68c0b76cbd1439024dbf46941f51abd11e459e4aa12a962";
  const auto retained = pinned_input(runs / family_detached_review,retained_pin);
  auto comparisons = array();
  auto unresolved = array();
  const auto consider = [&](const J &key, const char *origin) {
    if (key["from"] != "strings" || key["to"] != "integers")
      return;
    const auto component = std::find_if(components.begin(),components.end(),[&](const J &entry) {
      return entry["id"] == key["component_id"];
    });
    const bool has_packages = component != components.end() && (*component)["packages"].isArray();
    const bool sqlite = has_packages &&
        std::count((*component)["packages"].begin(),(*component)["packages"].end(),J("sqlite3"));
    const auto disposition = !has_packages ? "unresolved_component" :
        sqlite ? "unresolved_statement_protocol" : "other_dependency_scope";
    const auto row = object({{"origin",origin},{"key",key},{"disposition",disposition}});
    comparisons.append(row);
    if (!has_packages || sqlite)
      unresolved.append(row);
  };
  for (const auto &row : definitions["providers"])
    consider(object({{"binding_id",row["id"]},{"component_id",row["brick"]},
        {"from",row["from"]},{"to",row["to"]}}),"catalog");
  for (const auto &row : retained["active_bindings"])
    if (row["disposition"] == "isolated-stage" || row["disposition"] == "detached-current-parent")
      consider(row["binding"]["key"],"detached");
  return object({{"schema",sqlite_behavior_policy},{"parent_sha256",pin},
      {"archived_runtime_sha256",runtime["exact_runtime_sha256"]},
      {"prepared_verification_sha256",prepared_pin},{"documented_verification_sha256",documented_pin},
      {"detached_inventory_sha256",retained_pin},{"catalog_raw_count",definitions["providers"].size()},
      {"detached_inventory_count",retained["active_bindings"].size()},
      {"comparable_port_inventory",comparisons},{"unresolved_comparisons",unresolved},{"observed_controls",observed}});
}

J prepare_sqlite_proposal(const Path &parent, const std::string &pin, const Path &prior,
                          const std::string &prior_pin, const std::string &revision) {
  check_corpus(prior);
  auto spec = pinned_input(prior,prior_pin);
  check(spec["schema"] == family_proposal_schema && spec["parent_sha256"] == pin &&
        spec["family"] == "sqlite" && spec["novelty_policy"] ==
        "unique-lifecycle-trace-plus-live-detached-and-ordinary-removal/1" &&
        std::regex_match(revision,std::regex("[a-f0-9]{40}")),
        "Expected the prior SQLite proposal and a worker revision");
  const auto frozen = pinned_input(prior.parent_path() / "archive-freeze.json",spec["inputs"]["archive-freeze.json"]);
  const auto baseline = sqlite_behavior_baseline(parent,pin,frozen["sqlite_archived_runtime"]);
  spec["behavior_baseline_sha256"] = compact_hash(baseline);
  spec["novelty_policy"] = sqlite_behavior_policy;
  spec["worker"] = object({{"revision",revision},{"sha256",digest("/proc/self/exe")},
      {"preflight_source_sha256",digest(v5_root() / "native/family_preflight.cpp")},
      {"environment_sha256",compact_hash(environment_pins())}});
  return spec;
}

J preflight_family_batch(const Path &parent, const std::string &pin, const Path &proposal,
                         const std::string &proposal_pin) {
  (void)pinned_projection_input(object({{"path",proposal.string()},{"sha256",proposal_pin}}),2 * 1024 * 1024);
  const auto spec = pinned_input(proposal,proposal_pin);
  if (spec["schema"] == frame_execution_schema)
    return preflight_frame_execution(parent,pin,proposal,proposal_pin);
  if (spec["schema"] == png_proposal_schema)
    return preflight_png_qualification(parent,pin,proposal,proposal_pin);
  check_corpus(proposal);
  if (spec["schema"] == digest_proposal_schema)
    return preflight_digest_qualification(parent,pin,proposal,proposal_pin);
  if (spec["schema"] == frame_metadata_proposal_schema)
    return frame_metadata_preflight(parent,pin,spec,proposal_pin);
  if (spec["profile"] == sqlite_projection_profile)
    return preflight_sqlite_projection(parent,pin,proposal,proposal_pin);
  const bool measured = spec["novelty_policy"] == sqlite_behavior_policy;
  check(spec["schema"] == family_proposal_schema &&
        spec.size() == 9u + spec.isMember("prepared_control") + measured &&
        (spec["intent"] == "proposal-only" || spec["intent"] == "development-fixture-only") &&
        spec["parent_sha256"] == pin && spec["family"] == "sqlite" &&
        spec["reference_model"] == "ordered-bound-integer-statement/1" &&
        (measured || spec["novelty_policy"] == "unique-lifecycle-trace-plus-live-detached-and-ordinary-removal/1"),
        "Expected a proposal-only family scope on this pinned parent");
  const auto &limits = spec["limits"], &worker = spec["worker"], &inputs = spec["inputs"];
  const auto caps = load(v5_root() / "sources.json")["queue_policy"]["limits"];
  check(limits.isObject() && limits.size() == 10 && limits["workers"] == 1 &&
        limits["candidate_cap"].isUInt() && limits["candidate_cap"].asUInt() > 0 &&
        limits["candidate_cap"].asUInt() <= 4 && limits["wall_seconds"].isUInt() &&
        limits["wall_seconds"].asUInt() > 0 && limits["wall_seconds"].asUInt() <= 600 &&
        limits["reserve_mib"] == caps["reserve_mib"] && limits["download_bytes"] == 0,
        "Invalid proposed family resource scope");
  for (const auto *key : {"wall_seconds_per_step","cpu_seconds_per_process","address_space_mib_per_process",
                         "disk_mib_per_run","max_attempts"})
    check(limits[key].isUInt() && limits[key].asUInt() > 0 && limits[key].asUInt() <= caps[key].asUInt(),
          "Proposed resource cap exceeds the queue policy: " + std::string(key));
  check(worker.isObject() && worker.size() == (measured ? 4u : 3u) &&
        std::regex_match(worker["revision"].asString(),std::regex("[a-f0-9]{40}")) &&
        worker["sha256"] == digest("/proc/self/exe") &&
        worker["preflight_source_sha256"] == digest(v5_root() / "native/family_preflight.cpp") &&
        (!measured || worker["environment_sha256"] == compact_hash(environment_pins())),
        "Proposed worker or reference model changed");
  check(inputs.isObject() && inputs.size() == 4,"Unknown proposed evidence inputs");
  const auto dir = proposal.parent_path();
  const auto frozen = pinned_input(dir / "archive-freeze.json",inputs["archive-freeze.json"]);
  const auto prior = pinned_input(dir / "archive-receipt.json",inputs["archive-receipt.json"]);
  const auto history = load(v5_root() / "reviewed-family-exports.json");
  const auto &scope = history["scopes"][inputs["archive-freeze.json"].asString()];
  check(scope["decision_kind"] == "historical-completion-migration" &&
        scope["evidence"]["completion.json"] == inputs["archive-receipt.json"] &&
        prior["freeze_sha256"] == inputs["archive-freeze.json"] && prior["status"] == "exhausted" &&
        prior["parent_sha256"] == pin && frozen["parent_sha256"] == pin,
        "Proposal cites an unrelated family history");
  const auto &archived = prior["discovery"];
  const auto prior_family = std::find_if(archived.begin(),archived.end(),[&](const J &entry) {
    return entry["source"] == spec["family"];
  });
  check(prior_family != archived.end() && (*prior_family)["candidate_attempts"] == 0 &&
        (*prior_family)["signature_matches"] == (*prior_family)["dispositions"]["blocked_no_independent_profile"],
        "Historical SQLite counts do not support the proposed starting cohort");
  const auto source = family_preflight_source(frozen,spec["family"].asString());
  const auto &runtime = frozen["sqlite_archived_runtime"];
  check(runtime["archive_sha256"] == source["sha256"] &&
        runtime["exact_header_sha256"] == source["member_sha256"]["usr/include/sqlite3.h"] &&
        runtime["exact_runtime_sha256"] == source["member_sha256"][runtime["member"].asString()],
        "SQLite archived runtime is outside the signed family package");
  for (const auto &lib : runtime["native_dependencies"].getMemberNames())
    check(digest(Path("/usr/lib") / lib) == runtime["native_dependencies"][lib].asString(),
          "An archived SQLite runtime dependency changed");
  const auto fixture = pinned_input(dir / "reference-input.json",inputs["reference-input.json"]);
  check(inputs["reference-input.json"] == digest(v5_root() / "fixtures/sqlite-records.json"),
        "Expected the checked-in prior SQLite oracle material");
  const auto reference = sqlite_lifecycle_reference(fixture);
  const auto detached = pinned_input(dir / "detached-inventory.json",inputs["detached-inventory.json"]);
  check(inputs["detached-inventory.json"] == digest(runs / family_detached_review),
        "Expected the existing scoped detached inventory");
  verify(parent,pin);
  const auto raw = load(parent / "bundle/providers/contracts.json")["providers"];
  unsigned known_live = 0, named_live = 0, known_detached = 0, named_detached = 0, retained = 0;
  for (const auto &row : raw) {
    known_live += row["from"] == "in:application/vnd.sqlite3";
    named_live += mentions_lifecycle(row["id"]);
  }
  for (const auto &row : detached["active_bindings"]) {
    if (row["disposition"] != "detached-current-parent" && row["disposition"] != "isolated-stage")
      continue;
    ++retained;
    const auto &key = row["binding"]["key"];
    known_detached += key["from"] == "in:application/vnd.sqlite3";
    named_detached += mentions_lifecycle(key["binding_id"]);
  }
  const bool fixture_only = spec["intent"] == "development-fixture-only";
  const auto authority = sqlite_launch_authority(spec,proposal,proposal_pin);
  const auto scope_id = (fixture_only ? "v5-family-dev-" : "v5-family-") + proposal_pin;
  const auto target = runs / scope_id;
  const auto reservation = runs / ("." + scope_id + "-reservation.json");
  const auto required = (limits["disk_mib_per_run"].asUInt64()+limits["reserve_mib"].asUInt64())*1048576;
  check(fs::space(runs).available >= required,"Insufficient corpus capacity for this proposed scope");
  const auto profile = family_profile(object({{"form",sqlite_lifecycle_form}}));
  const auto control = spec.isMember("prepared_control") ?
      verify_sqlite_development(spec["prepared_control"],runtime,pin) : J();
  const auto blocker = authority.isNull() ? "missing independent SQLite launch grant for this exact proposal" :
      measured ? "" : "SQLite proposals require the measured behavior policy";
  auto report = object({{"schema","unllm.family-batch-preflight/1"},{"scope_id",scope_id},{"proposal_sha256",proposal_pin},
      {"authorization",authority.isNull() ? "requires_independent_operator_approval" : "trusted_scope_present"},
      {"first_blocker",blocker},{"launch_authority",authority},{"fixture_only",fixture_only},
      {"can_launch",measured && !authority.isNull()},{"reserved",fs::exists(reservation)},
      {"candidate_attempts",0},{"candidate_implementations_examined",0},{"qualified",0},
      {"production_activation",false},{"worker",worker},{"parent_sha256",pin},{"limits",limits},
      {"readiness",object({{"profile_present",!profile.isNull()},{"prepared_control",control},
          {"scored_candidate_dispatch_supported",measured},{"scored_authority_present",!fixture_only && !authority.isNull()}})},
      {"proposed_locations",object({{"root",target.string()},{"queue",(target / (fixture_only ? "development" : "scored")).string()},
          {"reservation",reservation.string()},{"readiness",(dir / "launch-decision.txt").string()}})},
      {"history",*prior_family},{"source",source},{"archived_runtime",runtime},{"reference",reference},
      {"novelty_policy",spec["novelty_policy"]},{"comparison",object({{"raw_live",raw.size()},
          {"legacy_inventory_rows",detached["active_bindings"].size()},{"retained_dispositions_compared",retained},
          {"sqlite_file_input_live",known_live},
          {"sqlite_file_input_retained",known_detached},{"lifecycle_name_hits_live",named_live},
          {"lifecycle_name_hits_retained",named_detached},{"scope","name-and-port screen only"}})}});
  if (measured) {
    report["sqlite_behavior_baseline"] = sqlite_behavior_baseline(parent,pin,runtime);
    check(spec["behavior_baseline_sha256"] == compact_hash(report["sqlite_behavior_baseline"]),
          "Proposed SQLite behavior baseline differs");
  }
  return report;
}
} // namespace v5
