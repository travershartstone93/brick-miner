#include "typed_reader_import.hpp"
#include "bundle.hpp"
#include "database.hpp"
#include "sqlite_projection.hpp"
#include <algorithm>
#include <sys/statvfs.h>
#include <tuple>

namespace v5 {
namespace {
constexpr auto view_version = "unllm.qualified-typed-readers/1";
constexpr auto document = "qualified-typed-readers.json";
constexpr auto index = "qualified-typed-readers.sqlite";
constexpr auto table = "qualified_typed_reader";

void require_readonly(const Path &path) {
  struct statvfs mount{};
  check(statvfs(path.c_str(), &mount) == 0 && (mount.f_flag & ST_RDONLY) != 0,
        "Typed reader authority or source must be mounted read-only: " + path.string());
}

J file_ref(const Path &path) {
  return object({{"path",path.string()},{"sha256",digest(path)}});
}

void verify_inventory(const Path &path, const J &pins) {
  auto actual = tree_hashes(path);
  actual.removeMember("manifest.json");
  check(actual == pins,"Typed reader package inventory differs: " + path.string());
}

J expected_view() {
  return object({{"version",view_version},{"document",document},{"database",index},{"table",table}});
}

J committed_jobs(const J &qualified, const J &binding, Files &files) {
  const auto &jobs = qualified["jobs"];
  check(jobs.isArray() && jobs.size() == 2,"Typed reader needs both committed qualification jobs");
  J pinned = array();
  const auto proposal = pinned_projection_input(qualified["proposal"]);
  const auto &scope = qualified["proposal"]["sha256"];
  const auto ready = pinned_projection_input(qualified["decision"]);
  const auto queue = pinned_projection_input(jobs[0u]["result"]).parent_path().parent_path();
  const auto batch = load(queue / "batch.json");
  const auto &identity = batch["launch_identity"];
  const auto reservation = runs / (".v5-family-" + scope.asString() + "-reservation.json");
  check(batch["dispatch_schema"] == sqlite_projection_dispatch && batch["development_controls"] == false &&
        batch["proposal_sha256"] == scope && batch["proposal_path"] == proposal.string() &&
        identity["decision_sha256"] == digest(ready) &&
        load(reservation) == object({{"queue_root",queue.parent_path().string()},{"identity",identity}}) &&
        load(queue.parent_path() / "request.json") ==
            object({{"identity",identity},{"started_at",batch["started_at"]}}),
        "Typed reader jobs crossed the original qualification reservation");
  const auto ledger = queue / "queue.sqlite";
  Database db(ledger,true);
  check(db.query("SELECT count(*) FROM job") == std::vector<Strings>{{"2"}},
        "Typed reader qualification job ledger changed");
  for (const auto *name : {typed_rows_job,typed_emission_job}) {
    const bool emitted = std::string_view(name) == typed_emission_job;
    const auto match = std::find_if(jobs.begin(),jobs.end(),[&](const J &entry) { return entry["job"] == name; });
    check(match != jobs.end(),"Missing typed reader job");
    const auto result_path = pinned_projection_input((*match)["result"]);
    const auto checkpoint_path = pinned_projection_input((*match)["checkpoint"]);
    const auto result = load(result_path), checkpoint = load(checkpoint_path);
    const auto rows = db.query("SELECT id,state,attempts,receipt FROM job WHERE name=?", {name});
    auto artifacts = tree_hashes(queue / name);
    artifacts.removeMember("checkpoint.json");
    const auto count = result["planned_cases"].asUInt();
    check(result_path == queue / name / "result.json" && checkpoint_path == queue / name / "checkpoint.json" &&
          rows == std::vector<Strings>{{checkpoint["job_id"].asString(),"done","1",digest(checkpoint_path)}} &&
          checkpoint["phase"] == name && checkpoint["attempt"] == 1 &&
          checkpoint["tree_sha256"] == sha(dump(artifacts)) && (*match)["attempts"] == 1 &&
          result["scope_sha256"] == scope && count > 0 && result["passed"].asUInt() == count &&
          (*match)["planned"].asUInt() == count && (*match)["passed"].asUInt() == count &&
          result["program_sha256"] == (*match)["program_sha256"] &&
          result["oracle_case_plan_sha256"] == (*match)["case_commitment_sha256"] &&
          result["runtime_sha256"] == binding["sqlite_runtime_sha256"] &&
          result["resolved_runtime"][binding["library"].asString()]["sha256"] == binding["library_sha256"] &&
          result["resolved_runtime"]["runtime/lib/libsqlite3.so.0"]["sha256"] == binding["sqlite_runtime_sha256"] &&
          result["checks"].isArray() && result["checks"].size() == count &&
          std::all_of(result["checks"].begin(),result["checks"].end(),[](const J &v) { return v == true; }) &&
          result["disposition"] == (emitted ? "ordinary-qualified" : "standalone-verified") &&
          result["exact_removal_verified"] == emitted &&
          (!emitted || result["program_sha256"] == qualified["program"]["sha256"]),
          "Typed reader receipt lacks a committed independent case or ordinary removal verdict");
    const std::string prefix = std::string("qualification/") + name;
    files[prefix + "/result.json"] = bytes(result_path);
    files[prefix + "/checkpoint.json"] = bytes(checkpoint_path);
    pinned.append(object({{"name",name},{"cases",count},{"result",prefix + "/result.json"},
        {"checkpoint",prefix + "/checkpoint.json"},{"result_sha256",(*match)["result"]["sha256"]},
        {"checkpoint_sha256",(*match)["checkpoint"]["sha256"]}}));
  }
  return pinned;
}

J query_for(const J &record) {
  const auto &binding = record["binding"];
  return object({{"from",binding["from"]},{"to",binding["to"]},{"access",binding["access"]},
                 {"abi",binding["abi"]},{"scope",record["scope"]}});
}
} // namespace

J lookup_reviewed_typed_reader(const Path &package, const std::string &pin, const J &query) {
  const auto manifest_ref = object({{"path",(package / "manifest.json").string()},{"sha256",pin}});
  const auto m = load(pinned_projection_input(manifest_ref,16 * 1024 * 1024));
  const auto view = m["interfaces"]["qualified_typed_readers"];
  auto matches = array();
  if (view.isNull())
    return matches;
  check(view == expected_view() && query.size() == 5 && query["scope"].isObject(),
        "Unsupported typed-reader view or incomplete query scope");
  const auto pinned = [&](const std::string &member) {
    return pinned_projection_input(object({{"path",(package / member).string()},
                                           {"sha256",m["files"][member]}}),64 * 1024 * 1024);
  };
  const auto typed = load(pinned(document));
  check(typed["schema"] == view_version && typed["records"].isArray(),"Invalid qualified typed-reader document");
  Database db(pinned(index),true);
  db.script("PRAGMA trusted_schema=OFF");
  auto hit = db.query("SELECT logical_id,binding_sha256,scope_sha256,level FROM qualified_typed_reader "
                      "WHERE from_port=? AND to_port=? AND access=? AND abi=? AND scope_sha256=?",
                      {query["from"].asString(),query["to"].asString(),query["access"].asString(),
                       query["abi"].asString(),compact_hash(query["scope"])});
  for (const auto &record : typed["records"]) {
    if (query_for(record) != query)
      continue;
    const auto &binding = record["binding"];
    const auto candidate = pinned(record["candidate_manifest"].asString());
    check(digest(candidate) == binding["candidate_sha256"].asString() &&
          record["binding_sha256"] == compact_hash(binding) && record["scope_sha256"] == compact_hash(query["scope"]) &&
          record["level"] == "ordinary-emission-tested" && matches.empty(),
          "Invalid or ambiguous qualified typed reader");
    const auto candidate_record = load(candidate);
    for (const auto &member : candidate_record["files"].getMemberNames()) {
      const auto file = (candidate.parent_path() / member).lexically_relative(package).generic_string();
      check(digest(pinned(file)) == candidate_record["files"][member].asString(),
            "Typed reader candidate bytes changed");
    }
    const auto &qualification = record["qualification"];
    const auto witness = [&](const J &ref) {
      check(digest(pinned(ref["path"].asString())) == ref["sha256"].asString(),
            "Typed reader qualification artifact changed");
    };
    for (const auto *field : {"decision","official_result","ordinary_handoff"})
      witness(qualification[field]);
    for (const auto &job : qualification["jobs"]) {
      witness(object({{"path",job["result"]},{"sha256",job["result_sha256"]}}));
      witness(object({{"path",job["checkpoint"]},{"sha256",job["checkpoint_sha256"]}}));
    }
    check(hit == std::vector<Strings>{{record["logical_id"].asString(),record["binding_sha256"].asString(),
                                     record["scope_sha256"].asString(),record["level"].asString()}},
          "Typed reader SQLite row differs from the qualified record");
    matches.append(record);
  }
  check(matches.size() == hit.size(),"Unexpected typed reader SQLite match");
  return matches;
}

J stage_reviewed_typed_reader(const Path &decision, const std::string &pin) {
  const auto registry_path = v5_root() / "typed-reader-authorities.json";
  require_readonly(registry_path);
  require_readonly(decision);
  const auto registry = load(registry_path);
  const auto &decisions = registry["decisions"];
  check(registry["schema"] == "unllm.typed-reader-import-authorities/1" && decisions.isArray() &&
        std::count(decisions.begin(),decisions.end(),J(pin)) == 1 && digest(decision) == pin,
        "No trusted typed-reader import decision for these inputs");
  const auto grant = load(decision);
  check(grant["decision"] == "approved" &&
        grant["permission"] == "stage_one_prepared_typed_sqlite_reader_in_an_isolated_reviewed_successor" &&
        grant["production_activation"] == false,"Typed reader import is outside the isolated admission scope");
  const Path parent = grant["base"]["path"].asString();
  check_corpus(parent);
  require_readonly(parent);
  const auto base = file_ref(parent / "manifest.json");
  check(base["sha256"] == grant["base"]["sha256"],"Typed reader grant crossed its successor base");
  auto manifest = load(parent / "manifest.json");
  verify_inventory(parent,manifest["files"]);
  check(!manifest["interfaces"].isMember("qualified_typed_readers") &&
        manifest["interfaces"]["conditional_bindings"]["ordinary_lookup"] == "excluded",
        "Typed reader import must preserve the baseline reader and guard views");
  const auto review_path = pinned_projection_input(grant["qualification"]);
  const auto review = load(review_path);
  const auto ordinary_path = pinned_projection_input(grant["ordinary_handoff"]);
  const auto ordinary = load(ordinary_path);
  check(review["schema"] == "unllm.evaluator-typed-projection-result/1" &&
        review["status"] == "prepared_reader_and_emitted_report_behavior_verified" &&
        review["input_preservation_verified"] == true &&
        review["intended_scope"] == grant["intended_scope"] && ordinary["scope"] == grant["intended_scope"] &&
        review["ordinary_handoff"] == grant["ordinary_handoff"] &&
        review["program"] == ordinary["program"] && review["proposal"]["sha256"] == grant["proposal_sha256"],
        "Typed reader import crossed its independent selection, scope or conclusion");
  const auto proposal = load(pinned_projection_input(review["proposal"]));
  const auto &binding = ordinary["selected_declaration"];
  const auto candidate_path = pinned_projection_input(proposal["candidate"]);
  const auto candidate = load(candidate_path);
  check(proposal["profile"] == sqlite_projection_profile && proposal["ordinary"] == grant["ordinary_handoff"] &&
        proposal["worker_sha256"] == review["worker"]["sha256"] &&
        binding["abi"] == "unllm.typed-row-trial/1" && binding["from"] == "in:application/vnd.sqlite3" &&
        binding["to"] == "rows" && binding["access"] == "read_only" &&
        binding["candidate_sha256"] == proposal["candidate"]["sha256"] &&
        binding["header_sha256"] == candidate["files"]["typed_row_trial_v1.hpp"] &&
        binding["library_sha256"] == candidate["files"][binding["library"].asString()] &&
        binding["sqlite_runtime_sha256"] == candidate["files"]["runtime/lib/libsqlite3.so.0"],
        "Exact typed reader declaration, runtime or compile evidence differs");
  verify_inventory(candidate_path.parent_path(),candidate["files"]);
  const auto &scope = grant["intended_scope"];
  auto record = object({{"binding",binding},{"binding_sha256",compact_hash(binding)},
      {"scope",scope},{"scope_sha256",compact_hash(scope)},{"level","ordinary-emission-tested"}});
  record["logical_id"] = compact_hash(object({{"binding_sha256",record["binding_sha256"]},{"scope_sha256",record["scope_sha256"]}}));
  const auto prefix = "evidence/typed-readers/" + record["logical_id"].asString() + "/";
  record["candidate_manifest"] = prefix + "candidate/manifest.json";
  Files files;
  auto jobs = committed_jobs(review,binding,files);
  for (auto &job : jobs)
    for (const auto *field : {"checkpoint","result"})
      job[field] = prefix + job[field].asString();
  record["qualification"]["jobs"] = std::move(jobs);
  for (const auto &[field,name,path] : std::vector<std::tuple<std::string,std::string,Path>>{
       {"decision","import-decision.json",decision},{"official_result","official-result.json",review_path},
       {"ordinary_handoff","ordinary-handoff.json",ordinary_path}}) {
    files[name] = bytes(path);
    record["qualification"][field] = object({{"path",prefix + name},{"sha256",sha(files[name])}});
  }
  for (const auto &[name,content] : read_tree(candidate_path.parent_path()))
    files["candidate/" + name] = content;

  const auto work = fresh_run("v5-reviewed-typed-reader"), pending = work / ".return", published = work / "reviewed";
  fs::create_directory(pending);
  const auto package = pending / "package";
  fs::copy(parent,package,fs::copy_options::recursive);
  for (const auto &[name,content] : files)
    save(package / (prefix + name),content);
  write(package / document,object({{"schema",view_version},{"records",array({record})}}));
  {
    Database db(package / index);
    db.script("CREATE TABLE qualified_typed_reader(logical_id TEXT PRIMARY KEY, binding_sha256 TEXT NOT NULL,"
              "scope_sha256 TEXT NOT NULL, level TEXT NOT NULL, from_port TEXT NOT NULL, to_port TEXT NOT NULL,"
              "access TEXT NOT NULL, abi TEXT NOT NULL)");
    db.insert("INSERT INTO qualified_typed_reader VALUES(?,?,?,?,?,?,?,?)",
              {record["logical_id"].asString(),record["binding_sha256"].asString(),record["scope_sha256"].asString(),
               record["level"].asString(),binding["from"].asString(),binding["to"].asString(),
               binding["access"].asString(),binding["abi"].asString()});
  }
  manifest["interfaces"]["qualified_typed_readers"] = expected_view();
  fs::remove(package / "manifest.json");
  const auto inherited = manifest["files"];
  manifest["files"] = tree_hashes(package);
  for (const auto &name : inherited.getMemberNames())
    check(manifest["files"][name] == inherited[name],"Typed import changed an inherited file: " + name);
  write(package / "manifest.json",manifest);
  const auto package_pin = digest(package / "manifest.json");
  const auto query = query_for(record);
  check(dump(lookup_reviewed_typed_reader(package,package_pin,query)) == dump(array({record})),
        "Typed reader exact lookup failed");
  auto widened = query;
  widened["scope"].removeMember("concurrent_writers");
  check(lookup_reviewed_typed_reader(package,package_pin,widened).empty(),"Widened typed reader scope was admitted");
  write(pending / "lookup-query.json",query);
  const auto returned = published / "package";
  const auto receipt = object({{"schema","unllm.qualified-typed-reader-return/1"},{"status","verified"},
      {"catalog",object({{"path",returned.string()},{"sha256",package_pin}})},{"base",grant["base"]},{"record",record},
      {"query",file_ref(pending / "lookup-query.json")},{"guarded_runtime_transfer","separate_successor_decision_required"},
      {"acquisition_attempts",0},{"new_qualifications_this_return",0},{"prepared_readers_admitted",1},
      {"production_activation",false}});
  auto handoff = receipt;
  handoff["query"]["path"] = (published / "lookup-query.json").string();
  write(pending / "handoff.json",handoff);
  check(digest(decision) == pin && digest(parent / "manifest.json") == base["sha256"].asString(),
        "Typed reader authority or parent changed before staging");
  run({"sync","-f",pending});
  fs::rename(pending,published);
  run({"sync","-f",work});
  return handoff;
}
} // namespace v5
