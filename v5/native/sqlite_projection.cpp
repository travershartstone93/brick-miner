#include "sqlite_projection.hpp"
#include "gap_batch.hpp"
#include <algorithm>
#include <charconv>
#include <regex>

namespace v5 {
Path pinned_projection_input(const J &ref, std::uintmax_t max_bytes) {
  check(ref.isObject() && ref.size() == 2 && ref["path"].isString() &&
        ref["sha256"].isString(), "Expected a pinned typed projection input");
  const auto root = runs.parent_path();
  const Path name = ref["path"].asString(), expected = name.is_absolute() ? name : root / name;
  const auto file = project_file(root,expected.lexically_relative(root).generic_string());
  check(file == expected && fs::is_regular_file(file) &&
        fs::file_size(file) <= max_bytes && digest(file) == ref["sha256"].asString(),
        "Missing or changed typed projection input: " + name.string());
  return file;
}
namespace {
const Path loader = "/usr/lib/ld-linux-x86-64.so.2";
constexpr auto library = "libsqlite_typed_projection_trial.so";
constexpr auto runtime = "runtime/lib/libsqlite3.so.0";

J authority(const Path &proposal, const std::string &pin) {
  const auto policy = load(v5_root() / "family-launch-authorities.json");
  check(policy["schema"] == "unllm.family-launch-authorities/1" && policy.size() == 2 &&
        policy["approvals"].isObject(), "Invalid trusted family launch registry");
  const auto &grant = policy["approvals"][pin];
  if (!grant.isNull()) {
    const auto decision = proposal.parent_path() / "launch-decision.txt";
    check(grant.isObject() && grant.size() == 3 && grant["kind"] == sqlite_projection_form &&
          fs::is_regular_file(decision) && !fs::is_symlink(decision) && fs::file_size(decision) <= 65536 &&
          grant["decision_sha256"] == digest(decision),
          "Launch grant crossed the exact typed projection proposal");
  }
  return grant;
}

J case_scope(const char *job, const J &candidate, const J &program, const J &invocation) {
  return object({{"schema","unllm.typed-projection-case-scope/1"},{"job",job},
      {"candidate_manifest_sha256",candidate["packet"]["sha256"]},
      {"oracle_commitment_sha256",candidate["public_oracle_commitment_sha256"]},
      {"program_sha256",program["sha256"]},{"invocation",invocation},
      {"minimum_cases",1},{"use_entire_committed_case_set",true}});
}

J scoring_scopes(const J &candidate, const J &driver, const J &ordinary) {
  auto scopes = object({{typed_rows_job,case_scope(typed_rows_job,candidate,driver["program"],
      object({{"argv",array({"DB","TABLE","COLUMN..."})},{"oracle","typed_rows_multiset"},
          {"minimum_columns",1},{"maximum_columns",16}}))}});
  if (!ordinary.isNull())
    scopes[typed_emission_job] = case_scope(typed_emission_job,candidate,ordinary["program"],
        object({{"argv",array({"DB","OUTPUT"})},{"oracle","tsv_sha256"},
            {"task_sha256",ordinary["task_sha256"]},{"input_schema",ordinary["input_schema"]},
            {"report_format",ordinary["report_format"]}}));
  return scopes;
}

J case_set(const J &grant, const J &scope) {
  const auto &commitments = grant["independent_cases"];
  check(commitments.isObject() && commitments.size() == 2 &&
        commitments.isMember(typed_rows_job) && commitments.isMember(typed_emission_job),
        "Operator grant must pin two independent case sets");
  const auto &commitment = commitments[scope["job"].asString()];
  check(commitment.isObject() && commitment.size() == 2 && commitment["count"].isUInt(),
        "Expected an explicit case-set commitment and denominator");
  const auto plan = load(pinned_projection_input(commitment["plan"]));
  validate_projection_cases(plan,scope,commitment["count"].asUInt());
  for (const auto &entry : plan["cases"]) {
    const auto db = pinned_projection_input(entry["database"],32 * 1024 * 1024);
    for (const auto *suffix : {"-wal","-shm","-journal"})
      check(!fs::exists(db.string() + suffix) && !fs::is_symlink(db.string() + suffix),
            "An independent case has a SQLite sidecar");
  }
  return plan["cases"];
}

Strings rows(const J &value, Json::ArrayIndex width) {
  check(value.isArray(),"Expected complete typed row observations");
  Strings result;
  for (const auto &row : value) {
    check(row.isArray() && row.size() == width,"Invalid observed row width");
    for (const auto &cell : row) {
      const auto &type = cell["type"];
      check(cell.isObject() && ((type == "null" && cell.size() == 1) ||
            ((type == "int64" || type == "text") && cell.size() == 2 && cell["value"].isString())),
            "Invalid type tag in observed row");
      if (type == "int64") {
        const auto decimal = cell["value"].asString();
        std::int64_t number{};
        const auto end = decimal.data() + decimal.size();
        const auto parsed = std::from_chars(decimal.data(),end,number);
        check(parsed.ec == std::errc{} && parsed.ptr == end && decimal == std::to_string(number),
              "Expected canonical signed 64-bit decimal");
      }
    }
    result.push_back(dump(row,false));
  }
  std::sort(result.begin(),result.end());
  return result;
}

Strings isolated_command(const Path &exe, const Path &package,
                         const Path &db, const Path &output) {
  Strings cmd = {"/usr/bin/bwrap","--die-with-parent","--unshare-all","--new-session",
      "--clearenv","--setenv","LC_ALL","C","--setenv","HOME","/tmp","--ro-bind","/usr","/usr",
      "--symlink","usr/lib","/lib","--symlink","usr/lib","/lib64",
      "--dev","/dev","--proc","/proc","--tmpfs","/tmp","--chdir","/tmp",
      "--ro-bind",exe,"/trial/program",
      "--ro-bind",package / library,Path("/trial") / library,
      "--ro-bind",package / runtime,Path("/trial") / runtime,
      "--ro-bind",db,"/trial/input.sqlite"};
  if (!output.empty())
    append(cmd,{"--bind",output,"/result"});
  append(cmd,{"--",loader,"--inhibit-cache","--library-path","/trial:/trial/runtime/lib"});
  return cmd;
}

J check_loaded(const Strings &cmd, const Path &package, const J &candidate) {
  auto args = cmd;
  append(args,{"--list","/trial/program"});
  const auto loaded = run(args,{.seconds=8,.max_output_bytes=65536});
  auto resolved = object();
  for (const auto *member : {library,runtime}) {
    const Path name(member);
    const auto link = name.filename().string() + " => /trial/" + name.generic_string() + " (";
    const auto &pin = member == library ? candidate["library_sha256"] : candidate["runtime_sha256"];
    check(loaded.find(link) != loaded.npos && digest(package / name) == pin.asString(),
          "Trial runtime resolution differs from the pinned reader or SQLite library");
    resolved[member] = object({{"path","/trial/" + name.generic_string()},{"sha256",pin}});
  }
  return resolved;
}
} // namespace

void validate_projection_cases(const J &plan, const J &scope, unsigned total) {
  const auto &job = scope["job"], &entries = plan["cases"];
  const bool standalone = job == typed_rows_job;
  check((standalone || job == typed_emission_job) && plan.isObject() && plan.size() == 4 &&
        plan["schema"] == "unllm.independent-typed-projection-cases/2" &&
        plan["job"] == job && plan["scope_sha256"] == compact_hash(scope) &&
        entries.isArray() && total > 0 && entries.size() == total,
        "Independent cases cross the job scope or its nonempty committed denominator");
  static const std::regex identifier("[A-Za-z_][A-Za-z0-9_]{0,127}"), hash("[a-f0-9]{64}");
  for (const auto &entry : entries) {
    const auto &db = entry["database"];
    check(entry.isObject() && entry.size() == (standalone ? 4u : 2u) &&
          db.isObject() && db.size() == 2 && db["path"].isString() && !db["path"].asString().empty() &&
          std::regex_match(db["sha256"].asString(),hash),"Invalid independent case identity");
    if (standalone) {
      const auto columns = strings(entry["columns"]);
      check(entry["table"].isString() && std::regex_match(entry["table"].asString(),identifier) &&
            !columns.empty() && columns.size() <= 16 &&
            std::all_of(columns.begin(),columns.end(),[&](const auto &name) {
              return std::regex_match(name,identifier);
            }),"Standalone case lacks a valid projection");
      rows(entry["rows"],entry["columns"].size());
    } else
      check(std::regex_match(entry["ordinary_report_sha256"].asString(),hash),
            "Application case lacks its independent TSV digest");
  }
}

J preflight_sqlite_projection(const Path &parent, const std::string &pin,
                              const Path &proposal, const std::string &proposal_pin) {
  const auto spec = load(pinned_projection_input(object({{"path",proposal.string()},{"sha256",proposal_pin}})));
  check(spec.size() == 8 && spec["schema"] == family_proposal_schema &&
        spec["profile"] == sqlite_projection_profile && spec["parent_sha256"] == pin &&
        spec["worker_sha256"] == digest("/proc/self/exe"), "Typed projection proposal crossed its parent or worker");
  check(digest(parent / "manifest.json") == pin,"Typed projection comparison parent changed");
  const auto registry = load(v5_root() / "sources.json");
  const auto batch = pinned_projection_input(spec["gap_batch"]);
  const auto packet = pinned_projection_input(spec["candidate"]);
  const auto reviewed = preflight_relational_gap_batch(registry,batch,spec["gap_batch"]["sha256"].asString(),
                                                     packet,spec["candidate"]["sha256"].asString());
  const auto &candidate = reviewed["prepared_candidate"], &demand = reviewed["demand"];
  const auto build = load(packet.parent_path() / "build-inputs.json");
  const auto driver_manifest = load(pinned_projection_input(spec["standalone"]));
  check(driver_manifest.size() == 7 && driver_manifest["schema"] == "unllm.typed-projection-driver/1" &&
        driver_manifest["candidate_manifest_sha256"] == spec["candidate"]["sha256"] &&
        driver_manifest["abi_sha256"] == candidate["abi_sha256"] &&
        driver_manifest["source_sha256"] == digest(v5_root() / "fixtures/sqlite-typed-rows-driver.cpp") &&
        driver_manifest["compiler_sha256"] == build["tools"]["/usr/bin/g++-15"] &&
        driver_manifest["loader_sha256"] == build["native_dependencies"][loader.string()],
        "Standalone driver crossed its source, toolchain or candidate");
  const auto executable = pinned_projection_input(driver_manifest["program"],16 * 1024 * 1024);
  verify_projection_link(executable);
  const auto ordinary = spec["ordinary"].isNull() ? J() : verify_projection_emission(spec["ordinary"],candidate,demand);
  const auto scopes = scoring_scopes(candidate,driver_manifest,ordinary);
  const auto grant = authority(proposal,proposal_pin);
  check(grant.isNull() || !ordinary.isNull(),"Cannot grant a typed projection proposal without Main's proof");
  if (!grant.isNull())
    for (const auto &name : scopes.getMemberNames())
      case_set(grant,scopes[name]);
  const auto id = "v5-family-" + proposal_pin;
  const auto blocker = ordinary.isNull()
      ? "missing pinned Main ordinary emission and exact-removal bundle"
      : grant.isNull() ? "missing independent operator grant for this exact typed projection proposal" : "";
  const auto target = runs / id;
  const auto reservation = runs / ("." + id + "-reservation.json");
  const auto &limits = candidate["qualification_budget"];
  check(limits == object({{"workers",1},{"jobs",array({typed_rows_job,typed_emission_job})},
        {"wall_seconds",600},{"wall_seconds_per_step",120},{"cpu_seconds_per_process",60},
        {"address_space_mib_per_process",1024},{"disk_mib_per_run",512},{"reserve_mib",512},
        {"max_attempts",1},{"download_bytes",0}}), "Prepared typed projection budget differs");
  check(fs::space(runs).available >= (limits["disk_mib_per_run"].asUInt64() +
      limits["reserve_mib"].asUInt64()) * 1048576, "Insufficient corpus capacity for the typed projection trial");
  auto planned_jobs = array();
  for (const auto &job : family_batch_jobs(object({{"dispatch_schema",sqlite_projection_dispatch}}))) {
    const auto &scope = scopes[job.name];
    const auto scope_pin = scope.isNull() ? J() : J(compact_hash(scope));
    planned_jobs.append(object({{"job",job.name},{"requires",string_array(job.parents)},
        {"scope",scope},{"scope_sha256",scope_pin},{"denominator",grant["independent_cases"][job.name]["count"]}}));
  }
  return object({{"schema","unllm.family-batch-preflight/1"},{"dispatch_schema",sqlite_projection_dispatch},
      {"profile",family_profile(object({{"form",sqlite_projection_form}}))},
      {"proposal_sha256",proposal_pin},{"proposal_ready",!ordinary.isNull()},
      {"first_blocker",blocker},{"can_launch",!ordinary.isNull() && !grant.isNull()},
      {"prepared_candidate",candidate},{"gap_id",demand["gap_id"]},{"origins",demand["origins"]},
      {"gap_batch",spec["gap_batch"]},{"standalone",spec["standalone"]},{"driver",driver_manifest},
      {"ordinary",ordinary},{"ordinary_input",spec["ordinary"]},{"scoring_scopes",scopes},{"launch_authority",grant},
      {"limits",limits},{"planned_jobs",planned_jobs},{"scheduled_jobs",array()},
      {"candidate_attempts",0},{"source_screenings",0},
      {"reserved",fs::exists(reservation)},{"qualified",0},{"staged",false},{"production_activation",false},
      {"proposed_locations",object({{"root",target.string()},{"queue",(target / "scored").string()},
        {"reservation",reservation.string()},{"readiness",(proposal.parent_path() / "launch-decision.txt").string()}})}});
}

J plan_sqlite_projection(const J &report, const Path &parent, const Path &proposal,
                         const J &identity, Json::Int64 start) {
  check(report["can_launch"] == true,"Cannot plan typed projection jobs without independent approval");
  const auto &limits = report["limits"];
  auto jobs = object();
  for (const auto &name : limits["jobs"])
    jobs[name.asString()] = object({{"family",sqlite_projection_form},{"profile",report["profile"]}});
  return object({{"schema",family_batch_schema},{"dispatch_schema",sqlite_projection_dispatch},
      {"proposal_sha256",report["proposal_sha256"]},{"proposal_path",proposal.string()},
      {"parent",parent.string()},{"parent_sha256",identity["parent_sha256"]},{"launch_identity",identity},
      {"release_sha256",identity["decision_sha256"]},{"freeze_sha256",report["proposal_sha256"]},
      {"development_controls",false},{"started_at",start},{"deadline",start + limits["wall_seconds"].asInt64()},
      {"freeze",object({{"dispatch_grant_sha256",identity["grant_sha256"]},{"initial_family_seconds",limits["wall_seconds"]}})},
      {"limits",limits},{"inventory",array()},{"candidates",jobs},
      {"nomination",object({{"comparison_package",parent.string()},{"comparison_manifest_sha256",identity["parent_sha256"]}})},
      {"typed_projection",object({{"prepared_candidate",report["prepared_candidate"]},{"driver",report["driver"]},
          {"ordinary",report["ordinary"]},{"ordinary_input",report["ordinary_input"]},
          {"standalone",report["standalone"]},{"scoring_scopes",report["scoring_scopes"]}})}});
}

void verify_sqlite_projection(const J &batch) {
  const Path proposal = batch["proposal_path"].asString(), parent = batch["parent"].asString();
  const auto pin = batch["proposal_sha256"].asString();
  const auto report = preflight_sqlite_projection(parent,batch["parent_sha256"].asString(),proposal,pin);
  const auto &grant = report["launch_authority"], &identity = batch["launch_identity"];
  check(report["can_launch"] == true && identity["grant_sha256"] == compact_hash(grant) &&
        identity["decision_sha256"] == grant["decision_sha256"] &&
        dump(batch) == dump(plan_sqlite_projection(report,parent,proposal,identity,batch["started_at"].asInt64())),
        "Frozen typed projection dispatch changed");
}

std::vector<Path> sqlite_projection_mounts(const J &batch, const Path &work, const std::string &job) {
  const auto &scope = batch["typed_projection"];
  const Path proposal = batch["proposal_path"].asString();
  const auto grant = authority(proposal,batch["proposal_sha256"].asString());
  check(!grant.isNull() && compact_hash(grant) == batch["freeze"]["dispatch_grant_sha256"].asString(),
        "Typed projection worker lacks its exact launch grant");
  const auto &case_scope = scope["scoring_scopes"][job];
  const auto samples = case_set(grant,case_scope);
  std::vector<Path> files = {proposal,proposal.parent_path() / "launch-decision.txt",work.parent_path() / "request.json",
      runs / (".v5-family-" + batch["proposal_sha256"].asString() + "-reservation.json"),
      pinned_projection_input(scope["prepared_candidate"]["packet"]).parent_path(),
      pinned_projection_input(scope["standalone"]),pinned_projection_input(scope["ordinary_input"]),
      pinned_projection_input(grant["independent_cases"][job]["plan"])};
  if (job == typed_rows_job)
    files.push_back(pinned_projection_input(scope["driver"]["program"],16 * 1024 * 1024));
  else {
    files.push_back(pinned_projection_input(scope["ordinary"]["program"],64 * 1024 * 1024));
    files.push_back(pinned_projection_input(scope["ordinary"]["exact_removal_decision"]));
  }
  for (const auto &entry : samples) {
    const auto db = pinned_projection_input(entry["database"],32 * 1024 * 1024);
    if (std::find(files.begin(),files.end(),db) == files.end())
      files.push_back(db);
  }
  return files;
}

void qualify_sqlite_projection(const J &batch, const std::string &name,
                               const Path &work, const Path &out) {
  const Path proposal = batch["proposal_path"].asString();
  const auto pin = batch["proposal_sha256"].asString();
  const auto grant = authority(proposal,pin);
  const auto &identity = batch["launch_identity"], &scope = batch["typed_projection"];
  const auto reservation = runs / (".v5-family-" + pin + "-reservation.json");
  check(!grant.isNull() && digest(proposal) == pin && compact_hash(grant) == identity["grant_sha256"].asString() &&
        load(reservation) == object({{"queue_root",work.parent_path().string()},{"identity",identity}}) &&
        load(work.parent_path() / "request.json") ==
            object({{"identity",identity},{"started_at",batch["started_at"]}}),
        "Typed projection worker crossed its reserved operator grant");
  check(name == typed_rows_job || name == typed_emission_job,"Unknown typed projection worker job");
  const bool standalone = name == typed_rows_job;
  const auto spec = load(proposal);
  const auto &candidate = scope["prepared_candidate"];
  const auto &ordinary = scope["ordinary"];
  const auto source = load(pinned_projection_input(spec["ordinary"]));
  check(candidate["packet"] == spec["candidate"] && scope["standalone"] == spec["standalone"] &&
        scope["ordinary_input"] == spec["ordinary"] && ordinary["handoff"] == spec["ordinary"] &&
        load(pinned_projection_input(spec["standalone"])) == scope["driver"] &&
        source["program"] == ordinary["program"] && source["exact_removal"]["decision"] == ordinary["exact_removal_decision"] &&
        scoring_scopes(candidate,scope["driver"],ordinary) == scope["scoring_scopes"],
        "Typed projection worker crossed the approved inputs");
  const auto exe = standalone ? pinned_projection_input(scope["driver"]["program"],16 * 1024 * 1024)
                              : pinned_projection_input(ordinary["program"],64 * 1024 * 1024);
  const auto package = pinned_projection_input(candidate["packet"]).parent_path();
  check(digest(loader) == scope["driver"]["loader_sha256"].asString(),
        "Typed projection worker loader changed");
  if (!standalone) {
    const auto removal = load(pinned_projection_input(ordinary["exact_removal_decision"]));
    const auto prior = load(work / typed_rows_job / "result.json");
    check(removal["qualification_preparation"]["status"] == "no_prepared_binding" &&
          removal["qualification_preparation"]["profile_sha256"] == ordinary["removal_profile_sha256"] &&
          prior["scope_sha256"] == pin && prior["disposition"] == "standalone-verified" &&
          prior["planned_cases"] == grant["independent_cases"][typed_rows_job]["count"],
          "Ordinary verification lacks the standalone verdict or exact-removal proof");
  }
  const auto &case_scope = scope["scoring_scopes"][name];
  const auto samples = case_set(grant,case_scope);
  auto verdict = object({{"scope_sha256",pin},{"program_sha256",digest(exe)},
      {"runtime_sha256",candidate["runtime_sha256"]},{"oracle_commitment_sha256",
        candidate["public_oracle_commitment_sha256"]},
      {"oracle_case_plan_sha256",grant["independent_cases"][name]["plan"]["sha256"]},
      {"case_scope_sha256",compact_hash(case_scope)},{"planned_cases",samples.size()},
      {"checks",array()},{"exact_removal_verified",!standalone}});
  unsigned passed = 0;
  for (const auto &entry : samples) {
    const auto db = pinned_projection_input(entry["database"],32 * 1024 * 1024);
    const auto directory = out / ".case-output";
    if (!standalone)
      fs::create_directory(directory);
    auto cmd = isolated_command(exe,package,db,standalone ? Path() : directory);
    verdict["resolved_runtime"] = check_loaded(cmd,package,candidate);
    append(cmd,{"/trial/program","/trial/input.sqlite"});
    if (standalone) {
      cmd.push_back(entry["table"].asString());
      append(cmd,strings(entry["columns"]));
    } else
      cmd.push_back("/result/report");
    auto observed = execute(cmd,{.cwd=out,.seconds=8,.max_output_bytes=1024 * 1024});
    bool ok = observed.status == 0 && !observed.timed_out && !observed.output_exhausted;
    if (ok && standalone) {
      try {
        ok = rows(parse(observed.out),entry["columns"].size()) == rows(entry["rows"],entry["columns"].size());
      } catch (const std::exception &) {
        ok = false;
      }
    }
    if (ok && !standalone) {
      const auto report = directory / "report";
      ok = fs::is_regular_file(report) && !fs::is_symlink(report) &&
           digest(report) == entry["ordinary_report_sha256"].asString();
    }
    if (!standalone)
      fs::remove_all(directory);
    check(digest(db) == entry["database"]["sha256"].asString(),"Trial changed a sealed database input");
    verdict["checks"].append(ok);
    passed += ok;
  }
  verdict["passed"] = passed;
  verdict["disposition"] = passed != samples.size() ? "case_mismatch" :
      standalone ? "standalone-verified" : "ordinary-qualified";
  write(out / "result.json",verdict);
  check(passed == samples.size(),"Typed projection disagreed with an independent case or exceeded its budget");
}
} // namespace v5
