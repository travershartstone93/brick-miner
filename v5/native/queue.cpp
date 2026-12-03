#include "queue.hpp"
#include "digest_qualification.hpp"
#include "frame_qualification.hpp"
#include "png_qualification.hpp"
#include "bulk_qualification.hpp"
#include "declaration_rank.hpp"
#include "digest_nomination.hpp"
#include "exploratory.hpp"
#include "family_batch.hpp"
#include "sqlite_projection.hpp"
#include "gap_batch.hpp"
#include "reviewed_batch.hpp"
#include "utc_family.hpp"
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <fcntl.h>
#include <fstream>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <QTemporaryDir>

namespace v5 {
namespace {
class Lock {
  int fd;

public:
  explicit Lock(const Path &path, bool optional = false)
      : fd(open(path.c_str(), O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_RDWR,
                0600)) {
    check(fd >= 0, "cannot open queue lease");
    if (flock(fd, LOCK_EX | LOCK_NB)) {
      bool busy = errno == EWOULDBLOCK;
      close(fd);
      fd = -1;
      if (optional && busy)
        return;
      throw std::runtime_error(busy ? "another miner holds the worker lease"
                                    : "cannot acquire worker lease");
    }
  }
  ~Lock() {
    if (fd >= 0)
      close(fd);
  }
  bool held() const { return fd >= 0; }
  Lock(const Lock &) = delete;
};
const std::string schema = R"sql(
  PRAGMA journal_mode=DELETE; PRAGMA synchronous=FULL; PRAGMA foreign_keys=ON;
  BEGIN IMMEDIATE;
  CREATE TABLE config(key TEXT PRIMARY KEY,value TEXT NOT NULL);
  CREATE TABLE source(id TEXT PRIMARY KEY, disposition TEXT NOT NULL, reason TEXT NOT NULL);
  CREATE TABLE job(name TEXT PRIMARY KEY, id TEXT UNIQUE NOT NULL,source TEXT,route TEXT,stream TEXT,
    score INTEGER,state TEXT NOT NULL DEFAULT 'ready', attempts INTEGER NOT NULL DEFAULT 0, receipt TEXT NOT NULL DEFAULT '');
  CREATE TABLE dependency(job TEXT REFERENCES job(name),requires TEXT REFERENCES job(name), PRIMARY KEY(job,requires));
  CREATE TABLE attempt(job TEXT REFERENCES job(name),n INTEGER,started INTEGER NOT NULL,finished INTEGER,
    outcome TEXT NOT NULL,detail TEXT NOT NULL DEFAULT '',PRIMARY KEY(job,n));
  CREATE TABLE stream(name TEXT PRIMARY KEY,weight INTEGER NOT NULL,service INTEGER NOT NULL DEFAULT 0);
)sql";
std::string setting(Database &db, const std::string &k) {
  auto v = db.query("SELECT value FROM config WHERE key=?", {k});
  check(v.size() == 1, "missing queue setting " + k);
  return v[0][0];
}
std::uintmax_t file_bytes(const Path &path) {
  std::uintmax_t used = 0;
  for (auto &e : fs::recursive_directory_iterator(path))
    if (e.is_regular_file())
      used += e.file_size();
  return used;
}
void sync_path(const Path &p) {
  int fd = open(p.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
  check(fd >= 0, "cannot sync " + p.string());
  auto rc = fsync(fd);
  close(fd);
  check(rc == 0, "sync failed " + p.string());
}
void sync_tree(const Path &root) {
  std::vector<Path> dirs = {root};
  for (const auto &e : fs::recursive_directory_iterator(root)) {
    check(!e.is_symlink(), "symbolic link in job result");
    if (e.is_directory())
      dirs.push_back(e.path());
    else {
      check(e.is_regular_file(), "non-file in job result");
      sync_path(e.path());
    }
  }
  for (auto i = dirs.rbegin(); i != dirs.rend(); ++i)
    sync_path(*i);
}
// Test programs are created only inside this attempt's reserved directory.
void release_programs(const Path &attempt, const Job &job,
                      const std::string &config, const Path &work) {
  auto scratch = attempt / ".test-programs";
  if (!fs::exists(scratch))
    return;
  check(fs::is_directory(scratch) && !fs::is_symlink(scratch),
        "unexpected program scratch path");
  auto hashes = tree_hashes(scratch);
  check(!hashes.empty(), "missing disposable program");
  for (const auto &name : hashes.getMemberNames()) {
    std::ifstream program(scratch / name, std::ios::binary);
    char magic[4]{};
    check(program.read(magic, 4) && std::string_view(magic, 4) == "\177ELF",
          "non-program in qualification scratch");
  }
  J inputs = object(), verdicts = object();
  for (const auto &parent : job.parents)
    inputs[parent] = digest(work / parent / "checkpoint.json");
  for (const auto *file : {"standalone.json", "lifecycle.json",
                           "integration.json", "fifo/fifo-integration.json",
                           "package/cross-check.json", "package/manifest.json"})
    if (fs::is_regular_file(attempt / file))
      verdicts[file] = digest(attempt / file);
  check(!verdicts.empty(), "missing qualification verdicts");
  write(attempt / "tested-programs.json",
        object({{"schema", "unllm.tested-programs/1"},
                {"phase", job.name},
                {"config_sha256", config},
                {"input_checkpoints", inputs},
                {"checked_outputs", verdicts},
                {"program_sha256", hashes},
                {"released_bytes", Json::UInt64(file_bytes(scratch))}}));
  sync_tree(attempt);
  fs::remove_all(scratch);
  sync_path(attempt);
}
void validate_location(const Path &work) {
  check_corpus(work);
  check(!fs::is_symlink(work) && fs::is_directory(work) &&
            fs::is_regular_file(work / "queue.sqlite") &&
            !fs::is_symlink(work / "queue.sqlite"),
        "expected an initialized acquisition directory");
}
std::string check_artifact(const Path &path, const Strings &row) {
  auto c = load(path / "checkpoint.json");
  check(c["job_id"] == row[1] && c["attempt"].asInt() == std::stoi(row[3]),
        "checkpoint ownership mismatch");
  auto hashes = tree_hashes(path);
  hashes.removeMember("checkpoint.json");
  check(sha(dump(hashes)) == c["tree_sha256"].asString(),
        "changed checkpoint payload " + path.string());
  auto hash = digest(path / "checkpoint.json");
  if (row[2] == "done")
    check(hash == row[4], "checkpoint receipt changed");
  return hash;
}
void finish(Database &db, const Strings &row, const std::string &hash) {
  db.script("BEGIN IMMEDIATE");
  db.insert(
      "UPDATE job SET state='done',receipt=? WHERE name=? AND state='running'",
      {hash, row[0]});
  db.insert(
      "UPDATE attempt SET finished=unixepoch(),outcome='committed',detail=? "
      "WHERE job=? AND n=?",
      {hash, row[0], row[3]});
  db.insert("UPDATE stream SET service=service+1 WHERE name=(SELECT stream "
            "FROM job WHERE name=?)",
            {row[0]});
  db.script("COMMIT");
}
void failed(Database &db, const Strings &row, const std::string &state,
            const std::string &outcome, const std::string &detail) {
  db.script("BEGIN IMMEDIATE");
  db.insert("UPDATE job SET state=? WHERE name=?", {state, row[0]});
  db.insert("UPDATE attempt SET finished=unixepoch(),outcome=?,detail=? WHERE "
            "job=? AND n=?",
            {outcome, detail, row[0], row[3]});
  db.script("COMMIT");
}
void recover(Database &db, const Path &work, unsigned limit) {
  for (auto row : db.query(
           "SELECT name,id,state,attempts,receipt FROM job ORDER BY name")) {
    auto path = work / row[0];
    if (row[2] == "done") {
      check_artifact(path, row);
      continue;
    }
    if (row[2] != "running") {
      check(!fs::exists(path), "unclaimed job output " + row[0]);
      continue;
    }
    if (fs::exists(path)) {
      finish(db, row, check_artifact(path, row));
      continue;
    }
    bool retry = unsigned(std::stoul(row[3])) < limit;
    failed(db, row, retry ? "ready" : "failed", "interrupted",
           "worker lease released before atomic artifact commit");
  }
}
J registry_config() {
  auto r = load(v5_root() / "sources.json");
  check(r["schema"] == "unllm.source-registry/1" &&
            r["queue_policy"]["version"] == "unllm.pilot-queue/1",
        "unknown queue or registry version");
  auto &l = r["queue_policy"]["limits"];
  check(l["workers"] == 1 && l["download_bytes"] == 0,
        "unsupported execution budget");
  for (const auto *k : {"wall_seconds_per_step", "cpu_seconds_per_process",
                        "address_space_mib_per_process", "disk_mib_per_run",
                        "reserve_mib", "max_attempts"})
    check(l[k].isUInt() && l[k].asUInt() > 0,
          "invalid queue limit " + std::string(k));
  return r;
}

J frozen_batch(Database &db, const Path &work) {
  const auto file = work / "batch.json";
  const auto expected = parse(setting(db, "environment"))["batch_sha256"];
  if (expected.isNull()) {
    check(!fs::exists(file), "Unexpected acquisition batch");
    return {};
  }
  check(fs::is_regular_file(file) && !fs::is_symlink(file), "Missing or unsafe frozen acquisition batch");
  const auto batch = load(file);
  check(expected == sha(dump(batch)), "Frozen acquisition batch changed");
  return batch;
}

void verify_dispatch_reservation(const Path &work, const J &batch) {
  if (batch["dispatch_schema"] != sqlite_dispatch_schema && batch["dispatch_schema"] != sqlite_projection_dispatch &&
      !standalone_family_dispatch(batch))
    return;
  const auto scope_id = (batch["development_controls"].asBool() ? "v5-family-dev-" : "v5-family-") +
      batch["proposal_sha256"].asString();
  const auto scope = runs / scope_id;
  const auto reservation = runs / ("." + scope_id + "-reservation.json");
  const auto request = scope / "request.json";
  check(work == scope / (batch["development_controls"].asBool() ? "development" : "scored") &&
        !fs::is_symlink(reservation) && !fs::is_symlink(request),
        "Documented family queue is outside its spent reservation");
  const auto &identity = batch["launch_identity"];
  check(load(reservation) == object({{"queue_root",scope.string()},{"identity",identity}}) &&
        load(request) == object({{"identity",identity},{"started_at",batch["started_at"]}}) &&
        identity["proposal_sha256"] == batch["proposal_sha256"] && identity["parent"] == batch["parent"] &&
        identity["parent_sha256"] == batch["parent_sha256"] &&
        identity["grant_sha256"] == batch["freeze"]["dispatch_grant_sha256"] &&
        identity["decision_sha256"] == batch["release_sha256"],"Documented family queue crossed its spent grant");
  if (batch["dispatch_schema"] == frame_dispatch_schema)
    check(identity["worker_receipt_sha256"] == digest(frame_worker_receipt_path(batch["proposal_sha256"].asString())) &&
          identity["worker_receipt_sha256"] == batch["freeze"]["frame_worker_receipt_sha256"],
          "Frame reservation lost its frozen worker pin");
  if (batch["dispatch_schema"] == png_dispatch_schema)
    check(identity["worker_receipt_sha256"] == digest(png_worker_receipt_path(batch["proposal_sha256"].asString())) &&
          identity["worker_receipt_sha256"] == batch["freeze"]["png_worker_receipt_sha256"],
          "PNG reservation lost its frozen worker pin");
  if (batch["dispatch_schema"] == bulk_dispatch)
    verify_bulk_dispatch(batch,work);
}

void verify_discovery(const J &registry, const J &batch) {
  if (batch["schema"] == family_batch_schema) {
    if (batch["dispatch_schema"] != bulk_dispatch)
      verify_family_batch(batch);
    return;
  }
  const auto &nomination = batch["nomination"];
  if (nomination.isMember("gap_batch"))
    verify_gap_nominations(registry, nomination);
  else
    verify_pending_families(registry, nomination);
  check(!nomination.isMember("family_preparation") ||
            (nomination["family_preparation"].isObject() && nomination["exploratory"].isObject()),
        "Invalid frozen family preparation evidence");
  check(!nomination.isMember("digest_reference_preparation") ||
            (nomination["digest_reference_preparation"].isObject() && nomination["exploratory"].isObject()),
        "Invalid frozen digest reference evidence");
  if (nomination.isMember("exploratory")) {
    check(nomination["exploratory"].isObject() && !nomination.isMember("gap_batch"),
          "Invalid exploratory evidence for this queue");
    const auto pin = nomination["comparison_manifest_sha256"].asString();
    const auto discovery = exploratory_batch(registry, nomination["comparison_package"].asString(),
                                             pin, nomination["exploratory"],{},batch);
    if (nomination.isMember("family_preparation"))
      prepare_registered_utc_family(registry,discovery,pin,nomination["family_preparation"]);
    if (nomination.isMember("digest_reference_preparation"))
      prepare_exploratory_digest_references(registry,discovery,nomination["digest_reference_preparation"]);
    if (nomination.isMember("documented_digest_batch"))
      prepare_documented_digest_batch(registry,discovery,nomination["documented_digest_batch"]);
  }
}

J queue_pins(const J &batch, const J &registry) {
  auto pins = environment_pins();
  if (!batch.isNull())
    pins["batch_sha256"] = sha(dump(batch));
  if (batch.isMember("nomination")) {
    const auto &nomination = batch["nomination"];
    const Path catalog = nomination["comparison_package"].asString();
    check_corpus(catalog);
    const auto content = bytes(catalog / "manifest.json");
    check(sha(content) == nomination["comparison_manifest_sha256"].asString(),
          "Unattended comparison manifest changed");
    const auto files = parse(content)["files"];
    for (const auto *name : {"bundle/providers/contracts.json", "contracts.json",
                             "qualified-bindings.json"})
      if (files.isMember(name))
        check(digest(catalog / name) == files[name].asString(),
              "Unattended comparison inventory changed: " + std::string(name));
    verify_discovery(registry, batch);
  }
  return pins;
}

Path exploration_root() { return runs / ".v5-exploration"; }

constexpr auto exploration_schema = "brick-miner.exploratory-survey/1";
constexpr auto source_checkpoint_schema = "brick-miner.exploratory-source-checkpoint/1";
constexpr std::size_t source_checkpoint_bytes = 16 * 1024 * 1024;

J survey_request(const Path &package, const std::string &pin, const Path &catalog,
                 const std::string &catalog_pin) {
  check_corpus(package);
  check_corpus(catalog);
  return object({{"schema",exploration_schema},{"parent",package.string()},{"parent_sha256",pin},
      {"catalog",catalog.string()},{"catalog_sha256",catalog_pin},
      {"registry_sha256",digest(v5_root() / "sources.json")},
      {"miner_sha256",digest(fs::canonical("/proc/self/exe"))},
      {"scanner_sha256",digest(root / ".build/brick-scan")}});
}

void ensure_directory(const Path &path) {
  fs::create_directory(path);
  check(fs::is_directory(path) && !fs::is_symlink(path), "Unsafe exploration directory");
}

void write_exploration_checkpoint(const Path &path, const std::string &text) {
  auto temporary = path;
  temporary += ".partial";
  check(!fs::is_symlink(temporary) &&
        (!fs::exists(temporary) || fs::is_regular_file(temporary)),
        "Unsafe unfinished exploration checkpoint");
  save(temporary,text);
  sync_path(temporary);
  fs::rename(temporary,path);
  sync_path(path.parent_path());
}

unsigned cohort_number(const Path &path) {
  const auto name = path.filename().string();
  constexpr std::string_view prefix = "cohort-";
  check(name.starts_with(prefix), "Expected an exploratory cohort");
  unsigned number = 0;
  const auto parsed = std::from_chars(name.data() + prefix.size(),name.data() + name.size(),number);
  check(parsed.ec == std::errc{} && parsed.ptr == name.data() + name.size() &&
        number && name == std::string(prefix) + std::to_string(number),
        "Invalid exploratory cohort number");
  return number;
}

J exploration_sources(const J &registry, const Path &survey, const std::string &scope,
                      const J &previous) {
  const auto &modules = registry["discovery_modules"], &policy = registry["exploratory_policy"];
  const auto &limits = registry["queue_policy"]["limits"];
  check(modules.isObject() && !modules.empty() && policy["max_sources"].isUInt() &&
        modules.size() <= policy["max_sources"].asUInt() && modules.size() <= 3,
        "Exploratory source count exceeds the registered budget");
  check(previous.isNull() || (previous.isArray() && previous.size() == modules.size()),
        "Previous exploratory cohort has incomplete source pins");
  auto sources = array();
  for (const auto &name : modules.getMemberNames()) {
    const auto module = registered_module(registry,name);
    const auto file = survey / ("source-" + std::to_string(sources.size() + 1) + ".json");
    check_queue_space(survey,limits);
    check(!fs::is_symlink(file) && (!fs::exists(file) || fs::is_regular_file(file)),
          "Unsafe exploratory source checkpoint path");
    check(previous.isNull() || fs::exists(file), "Missing committed exploratory source checkpoint");
    std::string text;
    if (fs::exists(file)) {
      check(fs::file_size(file) <= source_checkpoint_bytes, "Exploratory source checkpoint exceeds the read bound");
      text = bytes(file);
      const auto saved = parse(text);
      const auto &packet = saved["packet"];
      check(saved["schema"] == source_checkpoint_schema && saved["scope_sha256"] == scope &&
            saved["packet_sha256"] == sha(dump(packet,false)), "Changed exploratory source checkpoint");
      verify_public_callable_source(module,packet);
    } else {
      auto packet = scan_public_callables(module);
      const auto packet_pin = sha(dump(packet,false));
      text = dump(object({{"schema",source_checkpoint_schema},{"scope_sha256",scope},
          {"packet_sha256",packet_pin},{"packet",std::move(packet)}}),false);
      const auto disk = limits["disk_mib_per_run"].asUInt64() * 1048576;
      check(text.size() <= source_checkpoint_bytes && text.size() < disk - file_bytes(survey),
            "Exploratory source checkpoint exceeds the disk or read budget");
      write_exploration_checkpoint(file,text);
    }
    const auto reference = object({{"path",file.lexically_relative(runs).generic_string()},{"sha256",sha(text)}});
    check(previous.isNull() || previous[sources.size()] == reference, "Committed exploratory source checkpoint pin changed");
    sources.append(reference);
  }
  return sources;
}
} // namespace

Path reserve_exploratory_run(const Path &package, const std::string &pin,
                             const Path &catalog, const std::string &catalog_pin) {
  Lock lease(runs / ".v5-worker.lock");
  const auto request = survey_request(package,pin,catalog,catalog_pin);
  const auto survey = exploration_root() / compact_hash(request);
  check_corpus(survey);
  ensure_directory(exploration_root());
  ensure_directory(survey);
  const auto request_file = survey / "request.json";
  if (!fs::exists(request_file)) {
    write_exploration_checkpoint(request_file,dump(request));
    sync_path(exploration_root());
  }
  check(!fs::is_symlink(request_file) && bytes(request_file) == dump(request),
        "Exploratory survey inputs changed");
  unsigned latest = 0, cohorts = 0;
  for (const auto &entry : fs::directory_iterator(survey))
    if (entry.path().filename().string().starts_with("cohort-")) {
      check(entry.is_directory() && !entry.is_symlink(), "Unsafe exploratory cohort directory");
      latest = std::max(latest,cohort_number(entry.path()));
      ++cohorts;
    }
  check(latest == cohorts, "Exploratory survey has a missing cohort");
  if (latest) {
    const auto work = survey / ("cohort-" + std::to_string(latest));
    if (!fs::exists(work / "queue.sqlite"))
      return work;
    validate_location(work);
    Database db(work / "queue.sqlite", true);
    const auto batch = frozen_batch(db,work);
    const auto &state = batch["nomination"]["exploratory"]["cohort"];
    check(state["number"].isUInt() && state["number"].asUInt() == latest &&
          state["scope_sha256"] == survey.filename().string() &&
          sha(setting(db,"environment")) == setting(db,"config_hash"),
          "Exploratory cohort differs from its committed survey");
    if (state["state"] == "exhausted" || setting(db,"cancelled") != "0" ||
        !db.query("SELECT 1 FROM job WHERE state!='done' LIMIT 1").empty())
      return work;
  }
  const auto work = survey / ("cohort-" + std::to_string(latest + 1));
  ensure_directory(work);
  sync_path(survey);
  return work;
}

void prepare_exploratory_queue(const Path &work) {
  const auto survey = work.parent_path();
  if (survey.parent_path() != exploration_root() || fs::exists(work / "queue.sqlite"))
    return;
  check_corpus(work);
  Lock lease(runs / ".v5-worker.lock");
  if (fs::exists(work / "queue.sqlite"))
    return;
  check(fs::is_directory(work) && !fs::is_symlink(work) && fs::is_empty(work) &&
        !fs::is_symlink(survey / "request.json"), "Unsafe unfinished exploratory cohort");
  const auto number = cohort_number(work);
  const auto request = load(survey / "request.json");
  const auto scope = survey.filename().string();
  const Path parent = request["parent"].asString(), catalog = request["catalog"].asString();
  const auto pin = request["parent_sha256"].asString(), catalog_pin = request["catalog_sha256"].asString();
  check(compact_hash(request) == scope && dump(request) == dump(survey_request(parent,pin,catalog,catalog_pin)),
        "Unfinished exploratory survey inputs or tools changed");
  verify(parent,pin);
  if (catalog != parent || catalog_pin != pin)
    verify(catalog,catalog_pin);
  const auto registry = registry_config();
  J previous;
  if (number > 1) {
    const auto prior = survey / ("cohort-" + std::to_string(number - 1));
    validate_location(prior);
    Database db(prior / "queue.sqlite",true);
    const auto batch = frozen_batch(db,prior);
    const auto &cohort = batch["nomination"]["exploratory"]["cohort"];
    check(cohort["number"].isUInt() && cohort["number"].asUInt() == number - 1 &&
          cohort["scope_sha256"] == scope &&
          cohort["state"] == "ready_for_next" && setting(db,"cancelled") == "0" &&
          db.query("SELECT 1 FROM job WHERE state!='done' LIMIT 1").empty() &&
          sha(setting(db,"environment")) == setting(db,"config_hash"),
          "Previous exploratory cohort is incomplete or crossed");
    previous = cohort["source_checkpoints"];
    check(previous.isArray(), "Previous exploratory cohort has no committed source pins");
  }
  const auto sources = exploration_sources(registry,survey,scope,previous);
  const auto cohort = object({{"number",number},{"scope_sha256",scope},{"source_checkpoints",sources}});
  const auto batch = plan_unattended(registry,parent,pin,catalog,catalog_pin,{},{},{},{},cohort);
  QTemporaryDir staging(QString::fromStdString((survey / ".queue-XXXXXXXX").string()));
  check(staging.isValid(), "Cannot reserve exploratory queue staging directory");
  const Path ready = staging.path().toStdString();
  initialize_queue(ready,batch);
  check_queue_space(survey,registry["queue_policy"]["limits"]);
  fs::rename(ready,work);
  sync_path(survey);
}

Path reserve_bulk_qualification(const Path &approved,const std::string &pin,const Path &discovery,
                                const std::string &discovery_pin) {
  const auto scope = runs / ("v5-family-" + pin);
  const auto work = scope / "scored";
  const auto reservation = runs / ("." + scope.filename().string() + "-reservation.json");
  check_corpus(scope);
  Lock lease(runs / ".v5-worker.lock");
  if (fs::is_regular_file(work / "queue.sqlite")) {
    const auto batch=load(work / "batch.json");
    verify_dispatch_reservation(work,batch);
    const auto preflight=load(scope / "preflight.json");
    check(preflight["approval"]["path"] == approved.string() && preflight["approval"]["sha256"] == pin &&
          preflight["discovery"]["path"] == discovery.string() && preflight["discovery"]["sha256"] == discovery_pin,
          "Bulk restart crossed the original request");
    return work;
  }
  const auto report=bulk_preflight(approved,pin,discovery,discovery_pin);
  const auto &parent=report["parent"];
  const auto worker=digest("/proc/self/exe");
  auto identity=object({{"parent",parent["path"]},{"parent_sha256",parent["sha256"]},{"proposal_sha256",pin},
      {"grant_sha256",compact_hash(report["decision"])},{"decision_sha256",report["decision"]["sha256"]},
      {"worker_sha256",worker},{"preflight_sha256",sha(dump(report))}});
  const auto request=scope / "request.json";
  const auto preflight=scope / "preflight.json";
  J recovery;
  if (fs::exists(reservation)) {
    check(!fs::is_symlink(reservation),"Unsafe spent bulk reservation");
    const auto stored=load(reservation);
    auto same_inventory=stored["identity"];
    same_inventory["worker_sha256"]=worker;
    check(same_inventory == identity && stored["queue_root"] == scope.string(),
          "Bulk reservation crossed the approved inputs or frozen profiles");
    identity=stored["identity"];
    if (identity["worker_sha256"] != worker) {
      check(!fs::exists(work) && fs::is_regular_file(request) && fs::is_regular_file(preflight) &&
            digest(preflight) == identity["preflight_sha256"].asString(),
            "A different bulk worker may recover only before installing the first job ledger");
      const auto receipt=scope / "predispatch-recovery.json";
      if (!fs::exists(receipt)) {
        run({"git","-C",root,"diff","--quiet","HEAD","--","Makefile","src","v5"});
        write_exploration_checkpoint(receipt,dump(object({{"prior_identity",identity},{"worker_sha256",worker},
            {"worker_revision",run({"git","-C",root,"rev-parse","HEAD"})},{"before_job_ledger",true},
            {"cause","Frozen qualification worker stopped during queue initialization"}})));
      }
      check(!fs::is_symlink(receipt) && load(receipt)["worker_sha256"] == worker &&
            load(receipt)["prior_identity"] == identity,"Different worker already pinned to the predispatch recovery");
      recovery=object({{"sha256",digest(receipt)},{"worker_sha256",worker}});
    }
  }
  const auto claim=object({{"queue_root",scope.string()},{"identity",identity}});
  if (!fs::exists(reservation)) {
    run({"git","-C",root,"diff","--quiet","HEAD","--","Makefile","src","v5"});
    check(!fs::exists(scope),"Unclaimed bulk qualification workspace");
    const auto revision=run({"git","-C",root,"rev-parse","HEAD"});
    const auto worker_receipt=reservation.parent_path() / ("." + scope.filename().string() + "-bulk-worker.json");
    if (!fs::exists(worker_receipt))
      write_exploration_checkpoint(worker_receipt,dump(object({{"revision",revision},{"identity",identity}})));
    check(load(worker_receipt)["identity"] == identity,"Bulk grant already has a different profile or worker freeze");
    write_exploration_checkpoint(reservation,dump(claim));
  }
  check(!fs::is_symlink(reservation) && load(reservation) == claim,"Bulk grant is already reserved for a different input");
  ensure_directory(scope);
  if (!fs::exists(preflight))
    write_exploration_checkpoint(preflight,dump(report));
  const auto now=Json::Int64(std::time(nullptr));
  if (!fs::exists(request))
    write_exploration_checkpoint(request,dump(object({{"identity",identity},{"started_at",now}})));
  const auto stored=load(request);
  check(!fs::is_symlink(preflight) && !fs::is_symlink(request) &&
        stored["identity"] == identity && digest(preflight) == identity["preflight_sha256"].asString(),
        "Bulk request does not match the sealed reserve");
  const auto batch=bulk_queue_batch(report,identity,stored["started_at"].asInt64(),recovery);
  check(now < batch["deadline"].asInt64(),"Bulk batch time budget expired before scheduling");
  check_queue_space(scope,family_queue_limits(batch,registry_config()["queue_policy"]["limits"]));
  QTemporaryDir temp(QString::fromStdString((scope / ".queue-XXXXXXXX").string()));
  check(temp.isValid(),"Cannot reserve bulk queue ledger");
  const Path draft=temp.path().toStdString();
  initialize_queue(draft,batch);
  fs::rename(draft,work);
  sync_path(scope);
  return work;
}

Path reserve_family_batch(const Path &parent, const std::string &pin, const Path &frozen,
                          const std::string &frozen_pin, bool controls) {
  const auto relative = frozen.lexically_relative(runs);
  if (relative.empty() || *relative.begin() == "..")
    (void)pinned_projection_input(object({{"path",frozen.string()},{"sha256",frozen_pin}}),2 * 1024 * 1024);
  check(digest(frozen) == frozen_pin, "Family freeze pin differs");
  const auto proposal_schema = load(frozen)["schema"];
  const bool frame_execution = proposal_schema == frame_execution_schema;
  const bool png_execution = proposal_schema == png_proposal_schema;
  if (!frame_execution && !png_execution)
    check_corpus(frozen);
  if (proposal_schema == family_proposal_schema || proposal_schema == digest_proposal_schema ||
      proposal_schema == frame_metadata_proposal_schema || frame_execution || png_execution) {
    const auto report = preflight_family_batch(parent,pin,frozen,frozen_pin);
    const auto &authority = report["launch_authority"], &paths = report["proposed_locations"];
    check(!controls,"Use the ordinary proposal entry for documented dispatch");
    check(report["can_launch"] == true,"Prospective family launch refused: " + report["first_blocker"].asString());
    const Path scope = paths["root"].asString(), work = paths["queue"].asString();
    const Path reservation = paths["reservation"].asString(), request = scope / "request.json";
    auto identity = object({{"parent",parent.string()},{"parent_sha256",pin},
        {"proposal_sha256",frozen_pin},{"grant_sha256",compact_hash(authority)},
        {"decision_sha256",authority["decision_sha256"]}});
    Lock lease(runs / ".v5-worker.lock");
    if (frame_execution || png_execution) {
      const auto record = frame_execution ? frame_worker_receipt(frozen,report) : png_worker_receipt(frozen,report);
      const auto receipt = frame_execution ? frame_worker_receipt_path(frozen_pin) : png_worker_receipt_path(frozen_pin);
      if (!fs::exists(receipt))
        write_exploration_checkpoint(receipt,dump(record));
      check(digest(receipt) == sha(dump(record)),"Worker pin changed before reservation");
      identity["worker_receipt_sha256"] = digest(receipt);
    }
    const auto spent = object({{"queue_root",scope.string()},{"identity",identity}});
    if (!fs::exists(reservation)) {
      check(!fs::exists(scope),"Unclaimed documented family run directory");
      write_exploration_checkpoint(reservation,dump(spent));
    }
    check(!fs::is_symlink(reservation) && load(reservation) == spent,
          "Documented family grant was already reserved for another identity");
    ensure_directory(scope);
    if (!fs::exists(request))
      write_exploration_checkpoint(request,dump(object({{"identity",identity},
          {"started_at",Json::Int64(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()))}})));
    const auto saved = load(request);
    check(!fs::is_symlink(request) && saved["identity"] == identity,"Documented family request differs from its reservation");
    if (fs::exists(work / "queue.sqlite"))
      return work;
    const auto started = saved["started_at"].asInt64();
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    check(!fs::exists(work) && started <= now && now-started < report["limits"]["wall_seconds"].asInt64(),
          "Documented family scope has no remaining preparation budget");
    const auto dispatch = report["dispatch_schema"];
    J batch;
    if (dispatch == sqlite_projection_dispatch)
      batch = plan_sqlite_projection(report,parent,frozen,identity,started);
    else if (dispatch == digest_dispatch_schema)
      batch = plan_digest_qualification(report,parent,frozen,identity,started);
    else if (dispatch == frame_dispatch_schema) {
      batch = plan_frame_execution(report,parent,frozen,identity,started);
      check_queue_space(scope,family_queue_limits(batch,registry_config()["queue_policy"]["limits"]));
      materialize_frame_inputs(batch,scope);
    }
    else if (dispatch == png_dispatch_schema) {
      batch = plan_png_qualification(report,parent,frozen,identity,started);
      check_queue_space(scope,family_queue_limits(batch,registry_config()["queue_policy"]["limits"]));
      materialize_png_inputs(batch,scope);
    }
    else
      batch = plan_sqlite_dispatch(report,parent,frozen,authority,identity,started);
    QTemporaryDir temp(QString::fromStdString((scope / ".queue-XXXXXXXX").string()));
    check(temp.isValid(),"Cannot reserve documented family queue");
    initialize_queue(temp.path().toStdString(),batch);
    fs::rename(temp.path().toStdString(),work);
    sync_path(scope);
    return work;
  }
  const auto marker = volume / "unllm/experiments/v5-first-family-batch-TyJVs2G6/public/BASELINE.READY";
  check(controls || (fs::is_regular_file(marker) && !fs::is_symlink(marker)),"Awaiting public BASELINE.READY");
  const auto scope = frozen.parent_path();
  check(scope.parent_path() == runs, "Family freeze must be stored in a reserved experiment directory");
  const auto locked_inputs = validate_family_freeze(parent,pin,frozen,frozen_pin);
  check(controls || !locked_inputs.isMember("sqlite_lifecycle_control"),
        "SQLite lifecycle prepared control may not reserve a scored run");
  const auto release_pin = family_release_pin(locked_inputs,frozen_pin,controls);
  Lock lease(runs / ".v5-worker.lock");
  const auto work = scope / (controls ? "development" : "scored");
  const auto request = scope / (controls ? "development-request.json" : "request.json");
  const auto identity = object({{"parent",parent.string()},{"parent_sha256",pin},
      {"freeze_sha256",frozen_pin},{"ready_sha256",controls ? J() : J(digest(marker))},
      {"release_sha256",release_pin}});
  if (!controls) {
    const auto reservation = runs / ".v5-first-family-batch-reservation.json";
    const auto authority = object({{"queue_root",scope.string()},{"identity",identity}});
    if (!fs::exists(reservation))
      write_exploration_checkpoint(reservation,dump(authority));
    check(load(reservation) == authority,"Approved scored family batch was already reserved");
  }
  if (!fs::exists(request))
    write_exploration_checkpoint(request,dump(object({{"identity",identity},
        {"started_at",Json::Int64(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()))}})));
  const auto saved = load(request);
  check(saved["identity"] == identity,"Reserved family batch differs from its frozen identity");
  if (fs::exists(work / "queue.sqlite"))
    return work;
  check(!fs::exists(work),"Unsafe scoped family queue directory");
  const auto batch = plan_family_batch(parent,pin,locked_inputs,frozen_pin,saved["started_at"].asInt64(),controls);
  QTemporaryDir temp(QString::fromStdString((scope / ".queue-XXXXXXXX").string()));
  check(temp.isValid(),"Cannot reserve scoped family queue");
  initialize_queue(temp.path().toStdString(),batch);
  fs::rename(temp.path().toStdString(),work);
  sync_path(scope);
  return work;
}

J plan_pickup_update(const Path &work) {
  validate_location(work);
  Database db(work / "queue.sqlite", true);
  db.script("PRAGMA busy_timeout=5000; BEGIN");
  check(setting(db, "schema") == "unllm.acquisition-ledger/1" && setting(db, "cancelled") == "0",
        "Pickup requires an active acquisition ledger");
  auto batch = frozen_batch(db, work);
  const auto registry = registry_config();
  check(batch["nomination"].isMember("gap_batch") && batch["candidates"].empty(),
        "Pickup requires a discovery queue");
  const auto pins = queue_pins(batch, registry);
  const auto &previous = std::as_const(batch)["nomination"];
  if (has_recorded_desktop_v1_verifier(registry, previous)) {
    const auto environment = setting(db, "environment");
    check(sha(environment) == setting(db, "config_hash") &&
              db.query("SELECT 1 FROM job LIMIT 1").empty() && db.query("SELECT 1 FROM attempt LIMIT 1").empty(),
          "Verifier revalidation requires an intact discovery ledger with no runnable work or attempts");
    const Path parent = batch["parent"].asString();
    check_corpus(parent);
    verify(parent, batch["parent_sha256"].asString());
    auto successor = revalidate_desktop_v1_nominations(registry, previous);
    const auto &verifiers = registry["gap_verifiers"];
    successor["source_verifier_revalidation"] = object({{"previous_queue",work.lexically_relative(runs).generic_string()},
        {"previous_batch_sha256",parse(environment)["batch_sha256"]},
        {"previous_checker_sha256",verifiers["desktop-qt-requirements"]["checker"]["sha256"]},
        {"current_checker_sha256",verifiers["desktop-qt-requirements-v2"]["checker"]["sha256"]},
        {"source_searches_repeated",0}});
    batch["nomination"] = std::move(successor);
    return batch;
  }
  check(sha(dump(pins)) == setting(db, "config_hash"),
        "Inputs or executable environment changed; use a new pickup run");
  auto successor = plan_producer_gap_update(registry, previous);
  if (successor.isNull())
    return {};
  batch["nomination"] = std::move(successor);
  return batch;
}
void check_queue_space(const Path &work, const J &limits) {
  check_corpus(work);
  struct stat expected{}, actual{};
  check(stat(volume.c_str(), &expected) == 0 &&
            stat(work.c_str(), &actual) == 0 &&
            expected.st_dev == actual.st_dev,
        "queue must reside on the configured corpus device");
  auto budget = limits["disk_mib_per_run"].asUInt64() * 1048576,
       reserve = limits["reserve_mib"].asUInt64() * 1048576;
  auto used = file_bytes(work);
  check(used < budget && fs::space(work).available >= reserve + budget - used,
        "insufficient corpus capacity or run disk budget");
}
void initialize_queue(const Path &work, const J &batch) {
  check_corpus(work);
  auto registry = registry_config();
  auto pins = queue_pins(batch, registry);
  auto jobs = batch.isNull() ? pilot_jobs(registry) : backfill_jobs(batch, registry);
  auto identity = sha(dump(pins));
  auto limits = family_queue_limits(batch,registry["queue_policy"]["limits"]);
  check_queue_space(work, limits);
  fs::create_directory(work / "attempts");
  if (!batch.isNull()) {
    write(work / "batch.json", batch);
    sync_path(work / "batch.json");
  }
  {
    Database db(work / ".initializing.sqlite");
    db.script(schema);
    for (auto &[key, value] : std::map<std::string, std::string>{
             {"schema", "unllm.acquisition-ledger/1"},
             {"environment", dump(pins)},
             {"config_hash", identity},
             {"limits", dump(limits)},
             {"cancelled", "0"}})
      db.insert("INSERT INTO config VALUES(?,?)", {key, value});
    for (const auto &s : registry["sources"]) {
      auto ok = s["approval"] == "local-pilot" &&
                (s.isMember("jobs") || (!batch.isNull() && s["id"] == batch["profile"]["source"]));
      db.insert(
          "INSERT INTO source VALUES(?,?,?)",
          {s["id"].asString(), ok ? "approved" : "pending approval",
           s.get(ok ? "approval_reference" : "reason", "requires source review")
               .asString()});
    }
    if (batch["schema"] == family_batch_schema && batch["dispatch_schema"] != sqlite_projection_dispatch) {
      const auto export_pin = prospective_family_export_pin(batch);
      if (!export_pin.empty())
        db.insert("INSERT INTO config VALUES('reviewed_export_scope_sha256',?)", {export_pin});
      for (const auto &source : batch["inventory"]) {
        const auto &origin = source["source"];
        db.insert("INSERT INTO source VALUES(?,?,?)",
            {origin["id"].asString(), "scoped local family",
             source["scheduled"].asUInt() ? "Finite approved source with scheduled signature comparisons"
                                           : "Finite approved source retained at inventory"});
      }
    }
    auto weights = registry["queue_policy"]["stream_weights"];
    for (auto &name : weights.getMemberNames())
      db.insert("INSERT INTO stream(name,weight) VALUES(?,?)",
                {name, weights[name].asString()});
    for (auto &j : jobs) {
      auto id = sha(dump(array({identity, j.source, j.name, j.route})));
      db.insert(
          "INSERT INTO job(name,id,source,route,stream,score) "
          "VALUES(?,?,?,?,?,?)",
          {j.name, id, j.source, j.route, j.stream, std::to_string(j.score)});
      for (const auto &p : j.parents)
        db.insert("INSERT INTO dependency VALUES(?,?)", {j.name, p});
    }
    db.script("COMMIT");
  }
  fs::rename(work / ".initializing.sqlite", work / "queue.sqlite");
  sync_path(work);
}
void advance(const Path &work, unsigned max_steps) {
  validate_location(work);
  Lock lease(runs / ".v5-worker.lock");
  Database db(work / "queue.sqlite");
  db.script("PRAGMA busy_timeout=5000; PRAGMA synchronous=FULL;");
  check(setting(db, "schema") == "unllm.acquisition-ledger/1",
        "unknown ledger schema");
  check(setting(db, "cancelled") == "0", "queue cancelled");
  const auto batch = frozen_batch(db, work);
  verify_dispatch_reservation(work,batch);
  const auto registry = registry_config();
  const auto limits = family_queue_limits(batch,registry["queue_policy"]["limits"]);
  const bool family = batch["schema"] == family_batch_schema;
  const auto export_completed = [&] {
    if (!family || batch["dispatch_schema"] == sqlite_projection_dispatch)
      return false;
    const bool terminal = db.query("SELECT 1 FROM job WHERE state!='done' LIMIT 1").empty();
    const auto completion = reviewed_family_completion(work,batch,false,terminal);
    if (completion.isNull())
      return false;
    // With all jobs committed, recovery only verifies the saved checkpoints.
    recover(db, work, limits["max_attempts"].asUInt());
    if (completion["status"] == "awaiting_reviewed_export")
      reviewed_family_completion(work,batch,true,terminal);
    return true;
  };
  if (export_completed())
    return;
  auto pins = queue_pins(batch, registry);
  check(!has_recorded_desktop_v1_verifier(registry, batch["nomination"]),
        "Use v5-miner pickup DIR to preserve this legacy discovery queue and resume its revalidated successor");
  check(sha(dump(pins)) == setting(db, "config_hash"),
        "inputs or executable environment changed; use a new pilot run");
  auto jobs = batch.isNull() ? pilot_jobs(registry) : backfill_jobs(batch, registry);
  recover(db, work, limits["max_attempts"].asUInt());
  for (unsigned i = 0; i < max_steps; ++i) {
    check(setting(db, "cancelled") == "0", "queue cancelled at checkpoint");
    auto blocked = db.query(
        "SELECT name FROM job WHERE state='failed' ORDER BY name LIMIT 1");
    check(blocked.empty(),
          blocked.empty() ? ""
                          : "qualification requires review: " + blocked[0][0]);
    auto next = family ? db.query(
        R"sql(SELECT j.name,j.id,j.state,j.attempts,j.receipt FROM job j
       WHERE j.state='ready' AND NOT EXISTS (SELECT 1 FROM dependency d JOIN job p ON d.requires=p.name WHERE d.job=j.name AND p.state!='done')
       ORDER BY COALESCE((SELECT SUM(a.finished-a.started) FROM attempt a JOIN job other ON other.name=a.job
                          WHERE a.finished IS NOT NULL AND other.source=j.source),0) >= CAST(? AS INTEGER), j.name LIMIT 1)sql",
        {batch["freeze"]["initial_family_seconds"].asString()}) : db.query(
        R"sql(SELECT j.name,j.id,j.state,j.attempts,j.receipt FROM job j JOIN stream s ON s.name=j.stream
       WHERE j.state='ready' AND NOT EXISTS (SELECT 1 FROM dependency d JOIN job p ON d.requires=p.name WHERE d.job=j.name AND p.state!='done')
       ORDER BY CAST(s.service AS REAL)/s.weight, j.score DESC, j.name LIMIT 1)sql");
    if (next.empty()) {
      check(db.query("SELECT name FROM job WHERE state!='done'").empty(),
            "blocked prerequisites");
      export_completed();
      return;
    }
    check_queue_space(work, limits);
    auto step_limits = limits;
    if (family) {
      const auto remaining = batch["deadline"].asInt64() -
          std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
      check(remaining > 0,"Scoped family batch exceeded its one-hour wall budget");
      step_limits["wall_seconds_per_step"] = Json::UInt(
          std::min<Json::Int64>(remaining,limits["wall_seconds_per_step"].asUInt()));
    }
    auto row = next[0];
    auto selected = std::find_if(jobs.begin(), jobs.end(), [&](const Job &j) {
      return j.name == row[0];
    });
    check(selected != jobs.end(), "unrecognized queue job");
    unsigned n = 1 + std::stoul(row[3]);
    check(n <= limits["max_attempts"].asUInt(), "retry budget exhausted");
    row[3] = std::to_string(n);
    db.script("BEGIN IMMEDIATE");
    if (setting(db, "cancelled") != "0") {
      db.script("ROLLBACK");
      throw std::runtime_error("queue cancelled");
    }
    db.insert("UPDATE job SET state='running',attempts=? WHERE name=?",
              {row[3], row[0]});
    db.insert("INSERT INTO attempt(job,n,started,outcome) "
              "VALUES(?,?,unixepoch(),'running')",
              {row[0], row[3]});
    db.script("COMMIT");
    auto tmp = work / "attempts" / (row[0] + "." + row[3]);
    check(fs::create_directory(tmp), "attempt directory collision");
    Result p;
    try {
      p = launch(*selected, work, tmp, step_limits);
      if (p.status == 0 && selected->name == "stage")
        check(sha(dump(environment_pins())) == setting(db, "config_hash"),
              "qualification inputs changed before staged publication");
      if (p.status == 0 && !batch.isNull())
        check(load(work / "batch.json") == batch &&
                  sha(dump(queue_pins(batch, registry))) == setting(db, "config_hash"),
              "batch inputs changed before checkpoint publication");
    } catch (const std::exception &error) {
      failed(db, row, "failed", "worker setup or publication check",
             error.what());
      throw;
    }
    if (p.status != 0) {
      std::string detail = (p.err + p.out).substr(0, 8192);
      bool transient = p.status == -1;
      failed(db, row,
             transient && n < limits["max_attempts"].asUInt() ? "ready"
                                                              : "failed",
             transient ? "timeout or signal" : "qualification failure", detail);
      throw std::runtime_error(row[0] + " failed (" + std::to_string(p.status) +
                               "): " + detail);
    }
    check(file_bytes(work) <= limits["disk_mib_per_run"].asUInt64() * 1048576,
          "job exceeded corpus disk budget");
    release_programs(tmp, *selected, setting(db, "config_hash"), work);
    auto hashes = tree_hashes(tmp);
    auto receipt = object({{"schema", "unllm.acquisition-checkpoint/1"},
                           {"job_id", row[1]},
                           {"attempt", n},
                           {"source", selected->source},
                           {"route", selected->route},
                           {"phase", selected->name},
                           {"config_sha256", setting(db, "config_hash")},
                           {"tree_sha256", sha(dump(hashes))},
                           {"payload_bytes", Json::UInt64(file_bytes(tmp))},
                           {"resources", load(tmp / "resource-use.json")}});
    if (row[0] == "stage")
      receipt["manifest_sha256"] = digest(tmp / "package/manifest.json");
    write(tmp / "checkpoint.json", receipt);
    sync_tree(tmp);
    fs::rename(tmp, work / row[0]);
    sync_path(work);
    sync_path(work / "attempts");
    finish(db, row, digest(work / row[0] / "checkpoint.json"));
  }
  export_completed();
}
J queue_status(const Path &work) {
  validate_location(work);
  Database db(work / "queue.sqlite", true);
  db.script("PRAGMA busy_timeout=5000; BEGIN");
  auto status = object({{"schema", "unllm.acquisition-status/1"},
                        {"config_sha256", setting(db, "config_hash")},
                        {"cancelled", setting(db, "cancelled") == "1"},
                        {"sources", object()},
                        {"jobs", array()},
                        {"stream_service", object()}});
  const auto batch = frozen_batch(db, work);
  verify_dispatch_reservation(work,batch);
  J completion;
  if (batch["schema"] == family_batch_schema && batch["dispatch_schema"] != sqlite_projection_dispatch &&
      status["cancelled"] == false) {
    const bool terminal = db.query("SELECT 1 FROM job WHERE state!='done' LIMIT 1").empty();
    completion = reviewed_family_completion(work,batch,false,terminal);
  }
  if (!completion.isNull())
    status["reviewed_family_return"] = completion;
  else if (batch["nomination"].isObject())
    verify_discovery(registry_config(), batch);
  if (!batch.isNull())
    status["batch"] = batch["inventory"];
  unsigned qualified = 0, staged = 0, exploratory_tests = 0, family_qualified = 0, family_staged = 0;
  unsigned lifecycle_attempts = 0, digest_attempts = 0, digest_standalone = 0, frame_attempts = 0, frame_standalone = 0;
  unsigned png_attempts = 0, png_standalone = 0;
  J lifecycle_review;
  const bool lifecycle_scoring = batch["freeze"].isMember("sqlite_behavior_baseline");
  const bool digest_scoring = batch["dispatch_schema"] == digest_dispatch_schema;
  const bool frame_scoring = batch["dispatch_schema"] == frame_dispatch_schema;
  const bool png_scoring = batch["dispatch_schema"] == png_dispatch_schema;
  for (const auto &row :
       db.query("SELECT disposition,COUNT(*) FROM source GROUP BY disposition"))
    status["sources"][row[0]] = std::stoi(row[1]);
  for (const auto &row :
       db.query("SELECT name,service FROM stream ORDER BY name"))
    status["stream_service"][row[0]] = std::stoi(row[1]);
  for (const auto &r :
       db.query("SELECT name,id,source,stream,state,attempts,receipt FROM job "
                "ORDER BY rowid")) {
    auto job = object({{"name", r[0]},
                                  {"id", r[1]},
                                  {"source", r[2]},
                                  {"stream", r[3]},
                                  {"state", r[4]},
                                  {"attempts", std::stoi(r[5])},
                                  {"receipt_sha256", r[6]}});
    if (lifecycle_scoring && batch["candidates"].isMember(r[0]))
      lifecycle_attempts += job["attempts"].asUInt();
    if (digest_scoring)
      digest_attempts += job["attempts"].asUInt();
    if (frame_scoring)
      frame_attempts += job["attempts"].asUInt();
    if (png_scoring)
      png_attempts += job["attempts"].asUInt();
    if (r[0].starts_with("qualify-") && r[4] == "done") {
      job["qualification"] = load(work / r[0] / "result.json");
      const auto &result = job["qualification"];
      if (!result["control"].asBool() && result["disposition"] == "qualified") {
        ++qualified;
        staged += result["manifest_sha256"].isString();
      }
    }
    if (batch["schema"] == family_batch_schema && r[4] == "done") {
      check(digest(work / r[0] / "checkpoint.json") == r[6],"Changed family checkpoint");
      job["qualification"] = load(work / r[0] / "result.json");
      if (r[0] == "family-stage") {
        family_staged = job["qualification"]["members"].size();
        if (lifecycle_scoring) {
          check_artifact(work / r[0],{r[0],r[1],r[4],r[5],r[6]});
          lifecycle_review = job["qualification"]["sqlite_behavior_review"];
          check(lifecycle_review["schema"] == sqlite_behavior_policy &&
                lifecycle_review["baseline_sha256"] ==
                    compact_hash(batch["freeze"]["sqlite_behavior_baseline"]) &&
                lifecycle_review["development_only"] == batch["development_controls"] &&
                lifecycle_review["staged_distinct_additions"].isUInt() &&
                lifecycle_review["staged_distinct_additions"].asUInt() == family_staged &&
                (batch["development_controls"] == false || family_staged == 0),
                "SQLite stage counts crossed the committed behavior review");
          family_qualified = family_staged;
        }
        if (family_staged)
          status["family_stage"] = object({{"package",(work / r[0] / "package").string()},
              {"manifest_sha256",job["qualification"]["manifest_sha256"]}});
      } else if (job["qualification"]["disposition"] == "ordinary-qualified")
        ++family_qualified;
      if (digest_scoring && job["qualification"]["disposition"] == "standalone-verified") {
        check_artifact(work / r[0],{r[0],r[1],r[4],r[5],r[6]});
        ++digest_standalone;
      }
      if (frame_scoring) {
        check_artifact(work / r[0],{r[0],r[1],r[4],r[5],r[6]});
        frame_standalone += job["qualification"]["disposition"] == "standalone-verified";
      }
      if (batch["dispatch_schema"] == bulk_dispatch)
        check_artifact(work / r[0],{r[0],r[1],r[4],r[5],r[6]});
      if (png_scoring) {
        check_artifact(work / r[0],{r[0],r[1],r[4],r[5],r[6]});
        png_standalone += job["qualification"]["disposition"] == "standalone-verified";
      }
    }
    status["jobs"].append(job);
    if (r[0] == "stage" && r[4] == "done")
      status["manifest_sha256"] =
          load(work / "stage/checkpoint.json")["manifest_sha256"];
    if (r[0].starts_with("test-") && r[3] == "exploratory" && r[4] == "done")
      ++exploratory_tests;
  }
  if (batch.isMember("nomination")) {
    status["nomination"] = batch["nomination"];
    status["outcomes"] = object({{"qualified_known_bindings", qualified},
        {"staged_known_bindings", staged}, {"new_distinct_capabilities", 0},
        {"production_activation", false}});
    if (!exploratory_replay(batch).isNull())
      status["outcomes"]["exploratory_standalone_replays"] = exploratory_tests;
    if (batch["schema"] == family_batch_schema) {
      status["outcomes"]["family_ordinary_qualified"] = family_qualified;
      status["outcomes"]["development_controls"] = batch["development_controls"];
      status["outcomes"]["family_staged"] = family_staged;
      status["outcomes"]["new_distinct_capabilities"] = family_staged;
      if (digest_scoring) {
        status["outcomes"]["digest_candidate_attempts"] = digest_attempts;
        status["outcomes"]["digest_standalone_verified"] = digest_standalone;
      }
      if (frame_scoring) {
        status["outcomes"]["frame_candidate_attempts"] = frame_attempts;
        status["outcomes"]["frame_standalone_verified"] = frame_standalone;
        if (frame_attempts == batch["candidates"].size() &&
            db.query("SELECT 1 FROM job WHERE state!='done' LIMIT 1").empty())
          status["frame_terminal"] = verified_terminal_family_ledger(work,batch);
      }
      if (png_scoring) {
        status["outcomes"]["png_candidate_attempts"] = png_attempts;
        status["outcomes"]["png_standalone_verified"] = png_standalone;
        if (png_attempts == batch["candidates"].size() &&
            db.query("SELECT 1 FROM job WHERE state!='done' LIMIT 1").empty())
          status["png_terminal"] = verified_terminal_family_ledger(work,batch);
      }
      if (lifecycle_scoring) {
        status["outcomes"]["sqlite_candidate_attempts"] = lifecycle_attempts;
        status["outcomes"]["scored_distinct_additions"] =
            batch["development_controls"].asBool() ? 0u : family_staged;
        status["sqlite_behavior_review"] = lifecycle_review;
      }
    }
  }
  db.script("COMMIT");
  return status;
}
J verified_terminal_family_ledger(const Path &work, const J &batch) {
  Database db(work / "queue.sqlite",true);
  db.script("PRAGMA busy_timeout=5000; BEGIN");
  const auto config = setting(db,"config_hash"), stored = setting(db,"environment");
  const auto limits = parse(setting(db,"limits"));
  const auto jobs = family_batch_jobs(batch);
  const auto rows = db.query("SELECT name,id,state,attempts,receipt,source,route,stream,score FROM job ORDER BY name");
  const auto attempts = db.query("SELECT job,n,started,finished,outcome,detail FROM attempt ORDER BY started,finished,job,n");
  auto frozen_environment = parse(stored);
  frozen_environment.removeMember("batch_sha256");
  const bool standalone = standalone_family_dispatch(batch);
  const auto allowed_seconds = standalone ? batch["limits"]["wall_seconds"] :
      batch["freeze"]["time_budget_seconds"];
  check(setting(db,"schema") == "unllm.acquisition-ledger/1" && setting(db,"cancelled") == "0" &&
        sha(stored) == config && frozen_batch(db,work) == batch &&
        dump(frozen_environment) == dump(batch["freeze"]["environment"]) &&
        dump(limits) == dump(family_queue_limits(batch,registry_config()["queue_policy"]["limits"])) &&
        rows.size() == jobs.size() && !jobs.empty() &&
        (jobs.back().name == "family-stage") != standalone,
        "Coordinator family ledger crossed the frozen worker or queue limits");
  check(batch["nomination"]["family_batch"]["jobs"] == batch["candidates"] &&
        batch["nomination"]["family_batch"]["families"] == batch["inventory"],
        "Coordinator jobs differ from frozen nominations");
  const auto start = batch["started_at"].asInt64(), deadline = batch["deadline"].asInt64();
  check(start > 0 && deadline - start == allowed_seconds.asInt64() &&
        limits["workers"] == 1 && limits["download_bytes"] == 0,
        "Coordinator family time or worker scope differs");
  J checkpoints = object(), history = array();
  std::vector<Strings> dependencies;
  for (const auto &job : jobs)
    for (const auto &parent : job.parents)
      dependencies.push_back({job.name,parent});
  std::sort(dependencies.begin(),dependencies.end());
  check(db.query("SELECT job,requires FROM dependency ORDER BY job,requires") == dependencies,
        "Coordinator family job dependencies differ");
  for (const auto &job : jobs) {
    const auto row = std::find_if(rows.begin(),rows.end(),[&](const auto &r){ return r[0] == job.name; });
    const auto id = sha(dump(array({config,job.source,job.name,job.route})));
    check(row != rows.end() && (*row)[1] == id && (*row)[2] == "done" &&
          (*row)[5] == job.source && (*row)[6] == job.route && (*row)[7] == job.stream &&
          (*row)[8] == std::to_string(job.score),"Invalid terminal family job: " + job.name);
    const auto path = work / job.name;
    check(fs::is_directory(path) && !fs::is_symlink(path),"Unsafe committed family job directory");
    const auto pin = check_artifact(path,*row);
    const auto record = load(path / "checkpoint.json");
    check(record["schema"] == "unllm.acquisition-checkpoint/1" && record["config_sha256"] == config &&
          record["phase"] == job.name && record["route"] == job.route && record["source"] == job.source &&
          record["resources"] == load(path / "resource-use.json") && record["resources"]["download_bytes"] == 0,
          "Family checkpoint differs from its coordinator job or resource receipt");
    const auto count = std::stoul((*row)[3]);
    check(count > 0 && count <= limits["max_attempts"].asUInt(),"Invalid family attempt count");
    checkpoints[job.name] = object({{"sha256",pin},{"attempts",Json::UInt64(count)}});
  }
  auto prior_end = start;
  std::map<std::string,unsigned> seen;
  std::map<std::string,Json::Int64> committed;
  for (const auto &attempt : attempts) {
    const auto &name = attempt[0];
    const auto &checkpoint = checkpoints[name];
    const Json::Int64 began = std::stoll(attempt[2]), ended = std::stoll(attempt[3]);
    const auto n = ++seen[name];
    check(checkpoint.isObject() && attempt[1] == std::to_string(n) &&
          n <= checkpoint["attempts"].asUInt() && began >= prior_end && ended >= began && ended <= deadline,
          "Family attempt history is incomplete, overlapping or outside its deadline");
    if (n == checkpoint["attempts"].asUInt()) {
      check(attempt[4] == "committed" && attempt[5] == checkpoint["sha256"].asString(),
            "Family attempt does not identify the committed checkpoint");
      committed.emplace(name,ended);
    } else {
      check(attempt[4] == "interrupted" || attempt[4] == "timeout or signal",
            "Family attempt has an unsupported retry outcome");
    }
    for (const auto &dependency : dependencies)
      if (name == dependency[0])
        check(committed.contains(dependency[1]) && committed.at(dependency[1]) <= began,
              "Family attempt crossed an unfinished prerequisite");
    history.append(object({{"job",name},{"attempt",n},{"started_at",began},{"finished_at",ended},
                           {"outcome",attempt[4]},{"detail",attempt[5]}}));
    prior_end = ended;
  }
  check(committed.size() == jobs.size(),"Missing committed family attempts");
  const auto export_pin = db.query("SELECT value FROM config WHERE key='reviewed_export_scope_sha256'");
  db.script("COMMIT");
  return object({{"config_sha256",config},{"sqlite_sha256",digest(work / "queue.sqlite")},
                 {"checkpoints",checkpoints},{"attempt_history",history},
                 {"reviewed_export_scope_sha256",export_pin.empty() ? J() : J(export_pin[0][0])}});
}

void cancel_queue(const Path &work) {
  validate_location(work);
  Database db(work / "queue.sqlite");
  db.script("PRAGMA busy_timeout=5000; BEGIN IMMEDIATE");
  check(!db.query("SELECT name FROM job WHERE state!='done'").empty(),
        "queue is complete");
  db.insert("UPDATE config SET value='1' WHERE key='cancelled'", {});
  db.script("UPDATE job SET state='cancelled' WHERE state='ready'");
  db.script("COMMIT");
  Lock lease(runs / ".v5-worker.lock", true);
  if (!lease.held())
    return;
  // A dead controller may have left a running attempt, including when a
  // changed executable prevents normal resume. Preserve any committed output.
  for (const auto &row : db.query("SELECT name,id,state,attempts,receipt FROM "
                                  "job WHERE state='running'")) {
    auto path = work / row[0];
    if (fs::exists(path))
      finish(db, row, check_artifact(path, row));
    else
      failed(db, row, "cancelled", "interrupted",
             "cancelled after the worker lease ended");
  }
}
} // namespace v5
