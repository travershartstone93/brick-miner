#include "sqlite_projection.hpp"
#include "gap_batch.hpp"
#include <algorithm>
#include <regex>

namespace v5 {
namespace {
Path experiments() { return runs.parent_path(); }
const Path loader = "/usr/lib/ld-linux-x86-64.so.2";
constexpr auto library = "libsqlite_typed_projection_trial.so";
constexpr auto runtime = "runtime/lib/libsqlite3.so.0";

Path pinned(const J &ref, std::uintmax_t max_bytes = 1024 * 1024) {
  check(ref.isObject() && ref.size() == 2 && ref["path"].isString() &&
        ref["sha256"].isString(), "Expected a pinned typed projection input");
  const auto name = ref["path"].asString();
  const auto file = project_file(experiments(),name);
  check(file == experiments() / name && fs::is_regular_file(file) &&
        fs::file_size(file) <= max_bytes && digest(file) == ref["sha256"].asString(),
        "Missing or changed typed projection input: " + name);
  return file;
}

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

void verify_link(const Path &exe) {
  const auto tags = run({"/usr/bin/readelf","-dW",exe},{.seconds=8,.max_output_bytes=65536});
  const auto symbols = run({"/usr/bin/nm","-uCD",exe},{.seconds=8,.max_output_bytes=65536});
  check(tags.find(std::string("Shared library: [") + library + "]") != tags.npos &&
        symbols.find(" U unllm_row_trial_v1::read_projection(") != symbols.npos,
        "Executable does not import the pinned typed projection ABI");
}

J check_ordinary(const J &input, const J &candidate, const J &demand) {
  const auto proof = load(pinned(input));
  check(proof["schema"] == "unllm.prepared-typed-projection-emission/1" &&
        proof["candidate_manifest_sha256"] == candidate["packet"]["sha256"] &&
        proof["gap_id"] == demand["gap_id"] && proof["origins"] == demand["origins"] &&
        proof["abi_sha256"] == candidate["abi_sha256"] &&
        proof["library_sha256"] == candidate["library_sha256"] &&
        proof["runtime_sha256"] == candidate["runtime_sha256"] &&
        proof["callable"] == candidate["callable"],
        "Main preparation proof crossed the typed projection binding or demand");
  const auto receipt = load(pinned(proof["ordinary_plan"]));
  const auto removal = load(pinned(proof["exact_removal_plan"]));
  const auto selection = object({{"binding_id",proof["binding_id"]},{"callable",candidate["callable"]},
      {"library_sha256",candidate["library_sha256"]},{"abi_sha256",candidate["abi_sha256"]},
      {"gap_id",demand["gap_id"]}});
  check(proof["binding_id"].isString() && !proof["binding_id"].asString().empty() &&
        receipt["selected"] == selection && receipt["status"] == "built_compile_only" &&
        receipt["program_sha256"] == proof["program"]["sha256"] &&
        removal["removed"] == selection && removal["status"] == "no_executable" &&
        removal["program_sha256"].isNull() && receipt["program_invocations"] == 0 &&
        removal["program_invocations"] == 0,
        "Main preparation did not prove ordinary selection and exact removal");
  const auto program = pinned(proof["program"],64 * 1024 * 1024);
  pinned(proof["emitter"],64 * 1024 * 1024);
  pinned(proof["generated_source"],8 * 1024 * 1024);
  verify_link(program);
  const auto args = strings(proof["argv"]);
  check(args.size() <= 24 && std::count(args.begin(),args.end(),"$db") == 1 &&
        std::count(args.begin(),args.end(),"$output") <= 1 &&
        std::count(args.begin(),args.end(),"$columns") <= 1 &&
        std::all_of(args.begin(),args.end(),[](const auto &arg) {
          return arg.size() <= 512 && arg.find('\0') == arg.npos;
        }), "Invalid ordinary typed projection invocation template");
  return proof;
}

J cases(const J &grant, const J &candidate) {
  const auto &source = grant["independent_cases"];
  const auto file = pinned(source);
  const auto plan = load(file);
  check(plan["schema"] == "unllm.independent-typed-projection-cases/1" &&
        plan["oracle_commitment_sha256"] == candidate["public_oracle_commitment_sha256"] &&
        plan["candidate_manifest_sha256"] == candidate["packet"]["sha256"] &&
        plan["cases"].isArray() && !plan["cases"].empty(),
        "Independent cases do not bind the typed projection and frozen commitment");
  static const std::regex identifier("[A-Za-z_][A-Za-z0-9_]{0,127}"), hash("[a-f0-9]{64}");
  for (const auto &entry : plan["cases"]) {
    const auto db = pinned(entry["database"],32 * 1024 * 1024);
    for (const auto *suffix : {"-wal","-shm","-journal"})
      check(!fs::exists(db.string() + suffix) && !fs::is_symlink(db.string() + suffix),
            "An independent case has a SQLite sidecar");
    const auto columns = strings(entry["columns"]);
    check(entry["table"].isString() && std::regex_match(entry["table"].asString(),identifier) &&
          !columns.empty() && columns.size() <= 16 &&
          std::all_of(columns.begin(),columns.end(),[&](const auto &name) {
            return std::regex_match(name,identifier);
          }) && entry["rows"].isArray() &&
          std::regex_match(entry["ordinary_report_sha256"].asString(),hash),
          "Invalid independent typed projection case");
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

J preflight_sqlite_projection(const Path &parent, const std::string &pin,
                              const Path &proposal, const std::string &proposal_pin) {
  const auto spec = load(pinned(object({{"path",proposal.lexically_relative(experiments()).generic_string()},
                                      {"sha256",proposal_pin}})));
  check(spec.size() == 8 && spec["schema"] == family_proposal_schema &&
        spec["profile"] == sqlite_projection_profile && spec["parent_sha256"] == pin &&
        spec["worker_sha256"] == digest("/proc/self/exe"), "Typed projection proposal crossed its parent or worker");
  check(digest(parent / "manifest.json") == pin,"Typed projection comparison parent changed");
  const auto registry = load(v5_root() / "sources.json");
  const auto batch = pinned(spec["gap_batch"]);
  const auto packet = pinned(spec["candidate"]);
  const auto reviewed = preflight_relational_gap_batch(registry,batch,spec["gap_batch"]["sha256"].asString(),
                                                     packet,spec["candidate"]["sha256"].asString());
  const auto &candidate = reviewed["prepared_candidate"], &demand = reviewed["demand"];
  const auto build = load(packet.parent_path() / "build-inputs.json");
  const auto driver_manifest = load(pinned(spec["standalone"]));
  check(driver_manifest.size() == 7 && driver_manifest["schema"] == "unllm.typed-projection-driver/1" &&
        driver_manifest["candidate_manifest_sha256"] == spec["candidate"]["sha256"] &&
        driver_manifest["abi_sha256"] == candidate["abi_sha256"] &&
        driver_manifest["source_sha256"] == digest(v5_root() / "fixtures/sqlite-typed-rows-driver.cpp") &&
        driver_manifest["compiler_sha256"] == build["tools"]["/usr/bin/g++-15"] &&
        driver_manifest["loader_sha256"] == build["native_dependencies"][loader.string()],
        "Standalone driver crossed its source, toolchain or candidate");
  const auto executable = pinned(driver_manifest["program"],16 * 1024 * 1024);
  verify_link(executable);
  const auto ordinary = spec["ordinary"].isNull() ? J() : check_ordinary(spec["ordinary"],candidate,demand);
  const auto grant = authority(proposal,proposal_pin);
  check(grant.isNull() || !ordinary.isNull(),"Cannot grant a typed projection proposal without Main's proof");
  if (!grant.isNull())
    cases(grant,candidate);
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
  for (const auto &job : family_batch_jobs(object({{"dispatch_schema",sqlite_projection_dispatch}})))
    planned_jobs.append(object({{"job",job.name},{"requires",string_array(job.parents)}}));
  return object({{"schema","unllm.family-batch-preflight/1"},{"dispatch_schema",sqlite_projection_dispatch},
      {"profile",family_profile(object({{"form",sqlite_projection_form}}))},
      {"proposal_sha256",proposal_pin},{"proposal_ready",!ordinary.isNull()},
      {"first_blocker",blocker},{"can_launch",!ordinary.isNull() && !grant.isNull()},
      {"prepared_candidate",candidate},{"gap_id",demand["gap_id"]},{"origins",demand["origins"]},
      {"gap_batch",spec["gap_batch"]},{"standalone",spec["standalone"]},{"driver",driver_manifest},
      {"ordinary",ordinary},{"ordinary_input",spec["ordinary"]},{"launch_authority",grant},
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
          {"standalone",report["standalone"]}})}});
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

std::vector<Path> sqlite_projection_mounts(const J &batch, const Path &work) {
  const auto &scope = batch["typed_projection"];
  const Path proposal = batch["proposal_path"].asString();
  const auto grant = authority(proposal,batch["proposal_sha256"].asString());
  check(!grant.isNull() && compact_hash(grant) == batch["freeze"]["dispatch_grant_sha256"].asString(),
        "Typed projection worker lacks its exact launch grant");
  std::vector<Path> files = {proposal,proposal.parent_path() / "launch-decision.txt",work.parent_path() / "request.json",
      runs / (".v5-family-" + batch["proposal_sha256"].asString() + "-reservation.json"),
      pinned(scope["prepared_candidate"]["packet"]).parent_path(),
      pinned(scope["standalone"]),pinned(scope["ordinary_input"]),
      pinned(scope["driver"]["program"],16 * 1024 * 1024),
      pinned(scope["ordinary"]["program"],64 * 1024 * 1024),
      pinned(scope["ordinary"]["exact_removal_plan"]),pinned(grant["independent_cases"])};
  for (const auto &entry : cases(grant,scope["prepared_candidate"])) {
    const auto db = pinned(entry["database"],32 * 1024 * 1024);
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
  check(candidate["packet"] == spec["candidate"] && scope["standalone"] == spec["standalone"] &&
        scope["ordinary_input"] == spec["ordinary"] && load(pinned(spec["standalone"])) == scope["driver"] &&
        load(pinned(spec["ordinary"])) == scope["ordinary"],
        "Typed projection worker crossed the approved inputs");
  const auto &ordinary = scope["ordinary"];
  const auto exe = standalone ? pinned(scope["driver"]["program"],16 * 1024 * 1024)
                              : pinned(ordinary["program"],64 * 1024 * 1024);
  const auto package = pinned(candidate["packet"]).parent_path();
  check(digest(loader) == scope["driver"]["loader_sha256"].asString(),
        "Typed projection worker loader changed");
  if (!standalone) {
    const auto removal = load(pinned(ordinary["exact_removal_plan"]));
    check(removal["status"] == "no_executable" && removal["program_sha256"].isNull() &&
          removal["removed"]["binding_id"] == ordinary["binding_id"] &&
          load(work / typed_rows_job / "result.json")["disposition"] == "standalone-verified",
          "Ordinary verification lacks the standalone verdict or exact-removal proof");
  }
  const auto samples = cases(grant,candidate);
  const auto args = standalone ? Strings{"$db","$table","$columns"} : strings(ordinary["argv"]);
  const bool writes = std::count(args.begin(),args.end(),"$output") == 1;
  auto verdict = object({{"scope_sha256",pin},{"program_sha256",digest(exe)},
      {"runtime_sha256",candidate["runtime_sha256"]},{"oracle_commitment_sha256",
        candidate["public_oracle_commitment_sha256"]},{"oracle_case_plan_sha256",grant["independent_cases"]["sha256"]},
      {"checks",array()},{"exact_removal_verified",!standalone}});
  for (const auto &entry : samples) {
    const auto db = pinned(entry["database"],32 * 1024 * 1024);
    const auto directory = out / ".case-output";
    if (writes)
      fs::create_directory(directory);
    auto cmd = isolated_command(exe,package,db,writes ? directory : Path());
    verdict["resolved_runtime"] = check_loaded(cmd,package,candidate);
    cmd.push_back("/trial/program");
    for (const auto &arg : args) {
      if (arg == "$columns")
        append(cmd,strings(entry["columns"]));
      else if (arg == "$table")
        cmd.push_back(entry["table"].asString());
      else if (arg == "$db")
        cmd.push_back("/trial/input.sqlite");
      else
        cmd.push_back(arg == "$output" ? "/result/report" : arg);
    }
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
      ok = writes ? fs::is_regular_file(report) && !fs::is_symlink(report) &&
                    digest(report) == entry["ordinary_report_sha256"].asString()
                  : sha(observed.out) == entry["ordinary_report_sha256"].asString();
    }
    if (writes)
      fs::remove_all(directory);
    check(digest(db) == entry["database"]["sha256"].asString(),"Trial changed a sealed database input");
    verdict["checks"].append(ok);
    if (!ok) {
      write(out / "result.json",verdict);
      throw std::runtime_error("Typed projection disagreed with an independent case or exceeded its budget");
    }
  }
  verdict["disposition"] = standalone ? "standalone-verified" : "ordinary-qualified";
  write(out / "result.json",verdict);
}
} // namespace v5
