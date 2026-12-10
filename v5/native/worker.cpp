#include "queue.hpp"
#include "digest_qualification.hpp"
#include "frame_qualification.hpp"
#include "png_qualification.hpp"
#include "bulk_qualification.hpp"
#include "native_file_program.hpp"
#include "family_batch.hpp"
#include "sqlite_projection.hpp"
#include "exploratory.hpp"
#include <QProcess>
#include <algorithm>
#include <chrono>
#include <sched.h>
#include <sys/resource.h>

namespace v5 {
namespace {
Path integrated() { return main_repo / "experiments/boilerplate/integrated"; }
std::vector<Path> mime_inputs() {
  std::vector<Path> files = {
      main_repo /
      "experiments/boilerplate/component-trial/expanded/mime-defaults.txt"};
  for (const auto *path :
       {"/etc/mime.types", "/etc/httpd/mime.types",
        "/etc/httpd/conf/mime.types", "/etc/apache/mime.types",
        "/etc/apache2/mime.types", "/usr/local/etc/httpd/conf/mime.types",
        "/usr/local/lib/netscape/mime.types", "/usr/local/etc/mime.types"})
    if (fs::is_regular_file(path))
      files.emplace_back(path);
  return files;
}
const Strings stage_files = {"provider-stage.sh",     "effective-contracts.sh",
                             "stage-headers.sh",      "public-contracts.jq",
                             "row-outcomes.json",     "row-sources.json",
                             "population-handoff.jq", "cli-guarantees.json"};
const Strings native_tools = {"brick-provider-plan", "brick-index-formats",
                              "brick-header-emit", "unllm_logic_worker",
                              "libunllm_native_logic.so"};
void materialize(const Path &work, const Path &out) {
  auto observations = object();
  for (const auto &job : pilot_jobs(load(v5_root() / "sources.json"))) {
    if (!job.name.starts_with("extract-"))
      continue;
    auto extracted = work / job.name;
    for (const auto &e : fs::directory_iterator(extracted)) {
      const auto name = e.path().filename();
      if (name == "notices")
        fs::copy(e.path(), out / "extract/notices",
                 fs::copy_options::recursive | fs::copy_options::skip_existing);
      else if (e.path().extension() == ".hpp" ||
               (e.path().extension() == ".json" && name != "checkpoint.json" &&
                name != "resource-use.json"))
        fs::copy_file(e.path(), out / "extract" / name);
    }
    auto tested = work / ("test-" + job.name.substr(8));
    if (fs::exists(tested / "lifecycle.json")) {
      fs::create_directories(out / "standalone");
      fs::copy_file(tested / "lifecycle.json",
                    out / "standalone/lifecycle.json");
    }
    auto values = load(tested / "standalone.json");
    for (const auto &k : values.getMemberNames()) {
      check(!observations.isMember(k), "duplicate evidence");
      observations[k] = values[k];
    }
  }
  write(out / "standalone/standalone.json", observations);
}
double secs(timeval t) {
  return double(t.tv_sec) + double(t.tv_usec) / 1000000;
}
} // namespace
Path probe_program(const Path &logical_output) {
  auto attempt = fs::current_path();
  auto relative = logical_output.lexically_relative(attempt);
  check(!relative.empty() && *relative.begin() != ".." &&
            !relative.is_absolute(),
        "test program outside worker attempt");
  auto file = attempt / ".test-programs" / relative;
  fs::create_directories(file.parent_path());
  return file;
}
std::vector<Job> pilot_jobs(const J &registry) {
  std::vector<Job> jobs = {
      {"inventory", "registry", "", "foundational", 0, {}}};
  Strings required;
  const std::map<std::string, std::pair<std::string, std::string>> reviewed = {
      {"std-reverse", {"gcc-libstdcxx", "api"}},
      {"xxh32-records", {"xxhash", "api"}},
      {"lzip-number-prefix", {"gnu-lzip", "direct"}},
      {"lzip-index-reverse", {"gnu-lzip", "composition"}},
      {"retained-keyed-latch", {"retained-keyed-latch", "direct"}},
      {"retained-unique-fifo", {"retained-unique-fifo", "direct"}},
      {"retained-text-measures", {"retained-text-measures", "direct"}}};
  std::set<std::string> selected;
  for (const auto &source : registry["sources"]) {
    if (!source.isMember("jobs"))
      continue;
    check(source["approval"] == "local-pilot" &&
              !source["approval_reference"].asString().empty() &&
              !source["rights"]["scope"].asString().empty() &&
              !source["revision"].asString().empty() &&
              source["sha256"].asString().size() == 64,
          "unapproved or unpinned job source");
    auto id = source["id"].asString();
    for (const auto &config : source["jobs"]) {
      auto selector = config["selector"].asString(),
           route = config["route"].asString(),
           stream = config["stream"].asString();
      check(reviewed.contains(selector) &&
                reviewed.at(selector) == std::make_pair(id, route) &&
                selected.insert(selector).second,
            "unreviewed or duplicate source route");
      check(registry["queue_policy"]["stream_weights"][stream].isUInt() &&
                registry["queue_policy"]["stream_weights"][stream].asUInt() > 0,
            "unknown stream");
      check(stream != "demand-driven",
            "a reviewed missing-capability receipt is required before "
            "scheduling a demand pilot");
      auto cost = config["cost_units"].asUInt();
      check(cost > 0, "missing qualification estimate");
      auto score =
          100 * (config["coverage_gain"].asUInt() + config["reuse"].asUInt()) /
          cost;
      auto unit = route;
      if (selector == "xxh32-records")
        unit = "xxhash";
      if (selector == "retained-keyed-latch")
        unit = "latch";
      if (selector == "retained-unique-fifo")
        unit = "fifo";
      if (selector == "retained-text-measures")
        unit = "measures";
      jobs.push_back(
          {"extract-" + unit, id, route, stream, score, {"inventory"}});
      Strings test_inputs{"extract-" + unit};
      if (route == "api")
        test_inputs.push_back("inventory");
      jobs.push_back(
          {"test-" + unit, id, route, stream, score, test_inputs});
      required.push_back("test-" + unit);
    }
  }
  check(selected.size() == reviewed.size(),
        "staged pilot requires all reviewed selectors");
  jobs.push_back({"materials", "registry", "", "foundational", 0, required});
  jobs.push_back(
      {"integration", "registry", "", "foundational", 0, {"materials"}});
  jobs.push_back({"stage", "registry", "", "foundational", 0, {"integration"}});
  return jobs;
}
J environment_pins() {
  auto p = object();
  const auto program = fs::canonical("/proc/self/exe");
  p["worker"] = digest(program);
  p["registry"] = digest(v5_root() / "sources.json");
  auto reviewed = sources();
  for (const auto &s : reviewed) {
    if (s["approval"] == "local-pilot") {
      Path arc = s["archive"].asString();
      check(digest(arc) == s["sha256"].asString(),
            "changed source archive " + arc.string());
      if (s.isMember("prior_profile"))
        check(digest(s["prior_profile"]["file"].asString()) ==
                  s["prior_profile"]["sha256"].asString(),
              "changed upstream consumer profile");
      if (s["method"] == "signed-local-package")
        p["package_signatures"][s["id"].asString()] =
            digest(arc.string() + ".sig");
      for (const auto &f : s["files"].getMemberNames())
        check(digest(f) == s["files"][f].asString(),
              "changed pinned input " + f);
    } else if (s.isMember("local_snapshot"))
      check(digest(s["local_snapshot"].asString()) == s["sha256"].asString(),
            "changed discovery snapshot");
  }
  p["source_tree"] = sha(dump(tree_hashes(sample_application() / "source")));
  for (const auto &f : mime_inputs())
    p["mime_inputs"][f.string()] = digest(f);
  p["baseline"] = digest(verified_base() / "SHA256SUMS");
  auto dir = tantivy_reference();
  for (auto *name : {"unllm_index", "libunllm_search.a"})
    p["comparator"][name] = digest(dir / name);
  for (const auto &f : stage_files)
    p["planner"][f] = digest(integrated() / f);
  for (const auto &f : native_tools)
    p["planner"][f] = digest(main_repo / "build/native" / f);
  for (const auto &path :
       std::vector<Path>{root / ".build/brick-scan",
                         root / ".build/brick-mine",
                         root / "one-brick/check.cpp",
                         root / "tests/client.cpp",
                         root / "contracts/tasks.json",
                         v5_root() / "contract.schema.json",
                         v5_root() / "vocabulary.json",
                         v5_root() / "facts.dl",
                         main_repo / ".deps/bin/souffle",
                         v5_root() / "class-interface.schema.json",
                         v5_root() / "semantic-vocabulary.json",
                         main_repo / "docs/UNLLM_MASTER_PLAN_V5.md",
                         main_repo / ".deps/native/usr/bin/souffle",
                         main_repo / "reasoning/prolog/rules.pl",
                         sample_application() / "build/compile_commands.json",
                         sample_application() / "provenance.json",
                         "/usr/bin/g++-15",
                         "/usr/bin/c++",
                         "/usr/bin/clang++",
                         "/usr/bin/bwrap",
                         "/usr/bin/ld"})
    p["files"][path.string()] = digest(path);
  p["fixtures"] = tree_hashes(v5_root() / "fixtures");
  auto backend = run({"g++-15", "-print-prog-name=cc1plus"});
  backend.erase(backend.find_last_not_of("\r\n") + 1);
  p["compiler_backend"] = digest(backend);
  // The local package database records the environment shared by the compiler
  // and its helpers.
  Strings packages = command_args(object({{"command", run({"pacman", "-Q"})}}));
  p["installed_packages"] = sha(join(packages, "\n"));
  p["architecture"] = run({"uname", "-m"});
  return p;
}
J worker_step(const std::string &name, const Path &work, const Path &out) {
  const auto start = std::chrono::steady_clock::now();
  const auto batch_config = fs::is_regular_file(work / "batch.json") ? load(work / "batch.json") : J();
  const auto replay = exploratory_replay(batch_config);
  const auto &approval = replay["approval"];
  if (batch_config["schema"] == family_batch_schema) {
    if (batch_config["dispatch_schema"] == sqlite_projection_dispatch)
      qualify_sqlite_projection(batch_config,name,work,out);
    else if (name == "family-stage")
      stage_family_batch(batch_config,work,out);
    else {
      check(batch_config["candidates"].isMember(name),"Unscheduled family worker");
      try {
        if (batch_config["dispatch_schema"] == digest_dispatch_schema)
          qualify_documented_digest(batch_config,name,work,out);
        else if (batch_config["dispatch_schema"] == frame_dispatch_schema)
          qualify_frame_metadata(batch_config,name,work,out);
        else if (batch_config["dispatch_schema"] == png_dispatch_schema)
          qualify_png_dimensions(batch_config,name,work,out);
        else if (batch_config["dispatch_schema"] == bulk_dispatch)
          qualify_bulk_member(batch_config,name,work,out);
        else
          qualify_family_declaration(batch_config,name,out);
      } catch (const std::exception &error) {
        auto result = object({{"disposition","pending"},{"reason",std::string(error.what()).substr(0,8192)}});
        if (batch_config["dispatch_schema"] == bulk_dispatch) {
          result["candidate"] = batch_config["candidates"][name];
          result["candidate_executed"] = fs::is_regular_file(out / "standalone.json") &&
              load(out / "standalone.json")["candidate_executed"].asBool();
          if (fs::is_regular_file(out / "direct-cases/observations.json"))
            for (const auto &observation : load(out / "direct-cases/observations.json")) {
              if (observation["exit"] == 0) {
                result["candidate_executed"] = true;
                if (!observation["native_mismatches"].empty())
                  result["reason_kind"]="reference_mismatch";
              }
            }
          result["disposition"] = "qualification_worker_pending";
        }
        if (fs::is_directory(out / ".test-programs")) {
          result["program_sha256"] = tree_hashes(out / ".test-programs");
          write(out / "result.json",result);
          run({"sync","-f",out / "result.json"});
          fs::remove_all(out / ".test-programs");
        } else
          write(out / "result.json",result);
        fs::remove_all(out / ".bundle");
      }
    }
  } else if (name.starts_with("qualify-")) {
    const auto batch = load(work / "batch.json");
    check(batch["candidates"].isMember(name), "Unscheduled batch worker");
    try {
      qualify_batch_member(batch, name, out);
    } catch (const std::exception &e) {
      // The queue can commit diagnostic evidence and try the next binding.
      // A failure after sealing must be recovered as a worker failure.
      check(!fs::exists(out / "stage"), e.what());
      auto result = object({{"binding", batch["candidates"][name]["record"]["key"]},
                            {"origin", batch["candidates"][name]["origin"]}, {"disposition", "pending"},
                            {"control", batch["candidates"][name]["control"]},
                            {"reason", std::string(e.what()).substr(0, 8192)}});
      const auto scratch = out / ".test-programs";
      if (fs::is_directory(scratch)) {
        result["program_sha256"] = tree_hashes(scratch);
        fs::remove_all(scratch);
      }
      write(out / "result.json", result);
    }
  } else if (name == "inventory")
    inventory(out, approval["source"].asString());
  else if (name == "test-api")
    qualify_pilot_api(work, out);
  else if (name == "extract-xxhash")
    extract_xxhash(out);
  else if (name == "test-xxhash") {
    if (!replay.isNull()) {
      const auto extraction = load(work / "extract-xxhash/xxhash-source.json");
      const auto inputs = load(work / "inventory/inputs.json");
      const auto &source = approval["source"];
      check(source == extraction["source_id"] && approval["package_sha256"] == extraction["archive_sha256"] &&
                approval["symbol"] == extraction["discovery"]["symbol"] &&
                approval["signature"] == extraction["discovery"]["signature"] &&
                approval["adapter_sha256"] == extraction["implementation_sha256"] &&
                approval["member_sha256"] == extraction["members"]["/" + approval["member"].asString()] &&
                inputs["package_signers"][source.asString()] == approval["signer"],
            "Exploratory worker extraction differs from the approved declaration");
    }
    qualify_xxhash(work, out);
  } else if (name == "extract-latch")
    extract_latch(out);
  else if (name == "test-latch")
    qualify_latch(work / "extract-latch", out);
  else if (name == "extract-fifo")
    extract_fifo(out);
  else if (name == "test-fifo")
    qualify_fifo(work / "extract-fifo", out);
  else if (name == "extract-measures")
    extract_measures(out);
  else if (name == "test-measures")
    qualify_measures(work / "extract-measures", out);
  else if (name.starts_with("extract-"))
    extract(out, name.substr(8));
  else if (name.starts_with("test-"))
    standalone(work / ("extract-" + name.substr(5)), out, name.substr(5));
  else if (name == "materials") {
    fs::create_directories(out / "extract");
    materialize(work, out);
  } else if (name == "integration")
    integrate(work / "materials/extract", out);
  else if (name == "stage")
    assemble(work, out);
  else
    throw std::runtime_error("unrecognized qualification step");
  rusage self{}, children{};
  check(getrusage(RUSAGE_SELF, &self) == 0 &&
            getrusage(RUSAGE_CHILDREN, &children) == 0,
        "missing process accounting");
  return object(
      {{"wall_seconds",
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
            .count()},
       {"cpu_seconds", secs(self.ru_utime) + secs(self.ru_stime) +
                           secs(children.ru_utime) + secs(children.ru_stime)},
       {"largest_process_rss_kib",
        Json::Int64(std::max(self.ru_maxrss, children.ru_maxrss))},
       {"download_bytes", 0}});
}
Result launch(const Job &job, const Path &work, const Path &out,
              const J &limits) {
  const auto batch = fs::is_regular_file(work / "batch.json") ? load(work / "batch.json") : J();
  const auto replay = job.stream == "exploratory" ? exploratory_replay(batch) : J();
  cpu_set_t mask;
  CPU_ZERO(&mask);
  check(sched_getaffinity(0, sizeof(mask), &mask) == 0,
        "cannot determine CPU allocation");
  int cpu = 0;
  while (cpu < CPU_SETSIZE && !CPU_ISSET(cpu, &mask))
    ++cpu;
  check(cpu < CPU_SETSIZE, "empty CPU allocation");
  Strings cmd = {
      "taskset",
      "-c",
      std::to_string(cpu),
      "prlimit",
      "--core=0",
      "--as=" +
          std::to_string(limits["address_space_mib_per_process"].asUInt64() *
                         1048576),
      "--cpu=" + limits["cpu_seconds_per_process"].asString(),
      "--fsize=" +
          std::to_string(limits["disk_mib_per_run"].asUInt64() * 1048576),
      "--",
      "bwrap",
      "--die-with-parent",
      "--unshare-all",
      "--new-session",
      "--clearenv",
      "--setenv",
      "PATH",
      "/usr/bin",
      "--setenv",
      "LC_ALL",
      "C",
      "--setenv",
      "HOME",
      "/tmp",
      "--setenv",
      "UNLLM_TANTIVY_REFERENCE_DIR",
      "/opt/brick-reference",
      "--ro-bind",
      "/usr",
      "/usr",
      "--symlink",
      "usr/bin",
      "/bin",
      "--symlink",
      "usr/lib",
      "/lib",
      "--symlink",
      "usr/lib",
      "/lib64",
      "--dev",
      "/dev",
      "--proc",
      "/proc",
      "--tmpfs",
      "/tmp"};
  if (batch["dispatch_schema"] == frame_dispatch_schema || batch["dispatch_schema"] == png_dispatch_schema ||
      batch["dispatch_schema"] == bulk_dispatch)
    append(cmd,{"--setenv","UNLLM_MODEL","off","--setenv","UNLLM_NO_SERVER","1"});
  auto ro = [&](const Path &a) { append(cmd, {"--ro-bind", a, a}); };
  for (const auto &f : std::vector<Path>{
           "/etc/ld.so.cache", root / "v5", root / "src",
           main_repo / "docs/UNLLM_MASTER_PLAN_V5.md",
           root / "one-brick/check.cpp", root / ".build/brick-scan",
           root / ".build/brick-mine", root / "contracts/tasks.json",
           root / "tests/client.cpp", sample_application() / "source",
           sample_application() / "build",
           sample_application() / "provenance.json", main_repo / ".deps",
           main_repo / "reasoning", integrated()})
    ro(f);
  const auto dependencies=main_repo/".deps";
  const auto resolved_dependencies=fs::canonical(dependencies);
  // Build-time ELF RUNPATHs may still name the canonical checkout when the
  // installed planner is reached through a worktree-relative alias.
  if (resolved_dependencies!=dependencies)
    ro(resolved_dependencies);
  for (const auto &f : native_tools) {
    const auto tool=main_repo/"build/native"/f;
    ro(tool);
    const auto resolved=fs::canonical(tool);
    if (resolved!=tool) ro(resolved);
  }
  for (const auto &f : mime_inputs())
    ro(f);
  ro(verified_base());
  auto registry = sources();
  for (auto &s : registry) {
    if (batch["schema"] == family_batch_schema)
      break;
    if (!replay.isNull() && s["id"] != replay["approval"]["source"])
      continue;
    if (s["approval"] == "local-pilot") {
      Path arc = s["archive"].asString();
      ro(arc);
      if (s.isMember("prior_profile"))
        ro(s["prior_profile"]["file"].asString());
      if (s["method"] == "signed-local-package")
        ro(arc.string() + ".sig");
    }
    if (s.isMember("local_snapshot"))
      ro(s["local_snapshot"].asString());
  }
  for (auto *name : {"unllm_index", "libunllm_search.a"})
    append(cmd, {"--ro-bind", tantivy_reference() / name,
                 Path("/opt/brick-reference") / name});
  // Only dependencies committed by the parent enter the worker namespace.
  if (batch["schema"] == family_batch_schema) {
    ro(work / "batch.json");
    ro(batch["parent"].asString());
    if (batch["dispatch_schema"] == sqlite_projection_dispatch)
      for (const auto &file : sqlite_projection_mounts(batch,work,job.name))
        ro(file);
    else if (batch["dispatch_schema"] == digest_dispatch_schema)
      for (const auto &file : digest_qualification_mounts(batch,work))
        ro(file);
    else if (batch["dispatch_schema"] == frame_dispatch_schema)
      for (const auto &file : frame_qualification_mounts(batch,work))
        ro(file);
    else if (batch["dispatch_schema"] == png_dispatch_schema)
      for (const auto &file : png_qualification_mounts(batch,work))
        ro(file);
    else if (batch["dispatch_schema"] == bulk_dispatch) {
      ro(work.parent_path() / "preflight.json");
      // qualify_candidate verifies the whole frozen runtime registry, before it
      // can use the selected member's additional materialization files.
      for (const auto &file : bulk_runtime_files(batch["freeze"]["runtime"]))
        ro(file);
      const auto &reused=batch["freeze"]["standalone_reuse"][job.name];
      if (!reused.isNull()) ro(reused["path"].asString());
      const auto &reserved=batch["candidates"][job.name];
      if (reserved["profile"]["id"]==native_file_profile) {
        const auto stage=native_file_header_stage(batch["freeze"]["runtime"]["native-file-header-stage"]);
        append(cmd,{"--ro-bind",stage,integrated()/"stage-headers.sh"});
        for (const auto &[name,path] : native_file_artifacts(reserved))
          ro(path);
      }
      if (batch["freeze"]["runtime"].isMember("boxed-gnumeric"))
        ro(Path(batch["freeze"]["runtime"]["boxed-gnumeric"]["path"].asString()).parent_path());
      if (batch["freeze"]["runtime"].isMember("jq-program")) {
        const auto discovery=Path(batch["freeze"]["runtime"]["jq-program"]["path"].asString());
        ro(discovery.parent_path());
      }
    }
    else
      ro(runs / family_detached_review);
    for (const auto &f : batch["freeze"]["packages"])
      if (job.source == f["id"].asString()) {
        const auto archive = f["archive"].asString();
        ro(archive);
        ro(archive + ".sig");
      }
    for (const auto &parent : job.parents)
      ro(work / parent);
  } else if (!replay.isNull()) {
    ro(work / "batch.json");
    for (const auto &parent : job.parents)
      ro(work / parent);
  } else if (job.name.starts_with("qualify-")) {
    ro(work / "batch.json");
    ro(batch["parent"].asString());
    if (batch["profile"]["probe_schema"] == tar_alias_probes) {
      const auto &candidate = batch["candidates"][job.name];
      const auto prior = project_file(runs, candidate["predecessor"]["manifest"].asString());
      const auto rt = registry[job.source]["runtime"]["archive"].asString();
      ro(prior.parent_path());
      ro(rt);
      ro(rt + ".sig");
    }
    if (batch["profile"]["probe_schema"] == decoded_text_probes) {
      const auto &profile = batch["profile"];
      ro(project_file(main_repo, profile["h3"]["path"].asString()));
      ro(project_file(volume / "unllm", profile["h3_lock"]["path"].asString()));
      ro(project_file(runs, profile["preflight"]["path"].asString()));
    }
  } else {
    for (const auto &stage : pilot_jobs(load(v5_root() / "sources.json")))
      if (stage.name != job.name && fs::exists(work / stage.name))
        ro(work / stage.name);
  }
  append(cmd, {"--ro-bind", fs::canonical("/proc/self/exe"),
               "/opt/brick-worker", "--bind", out, out, "--chdir", out,
               "/opt/brick-worker", "--worker", job.name, work, out});
  QProcess child;
  QStringList args;
  for (size_t i = 1; i < cmd.size(); ++i)
    args.append(QString::fromStdString(cmd[i]));
  child.start(QString::fromStdString(cmd.front()), args);
  check(child.waitForStarted(), "cannot start isolated qualification worker");
  const auto deadline =
      std::chrono::steady_clock::now() +
      std::chrono::seconds(limits["wall_seconds_per_step"].asUInt());
  std::uintmax_t peak = 0;
  while (!child.waitForFinished(250)) {
    std::error_code ec;
    std::uintmax_t size = 0;
    for (fs::recursive_directory_iterator it(work, ec), end; !ec && it != end;
         it.increment(ec)) {
      if (it->is_regular_file(ec)) {
        auto n = it->file_size(ec);
        if (!ec)
          size += n;
      }
    }
    // A compiler may rename a transient output while it is being sampled.
    if (ec && ec != std::errc::no_such_file_or_directory) {
      child.kill();
      child.waitForFinished();
      throw std::runtime_error("cannot monitor corpus storage: " +
                               ec.message());
    }
    peak = std::max(peak, size);
    bool expired = std::chrono::steady_clock::now() >= deadline;
    if (expired || size > limits["disk_mib_per_run"].asUInt64() * 1048576 ||
        fs::space(work).available <
            limits["reserve_mib"].asUInt64() * 1048576) {
      child.kill();
      child.waitForFinished();
      return {expired ? -1 : 125, "",
              expired ? "wall-time budget exhausted"
                      : "corpus storage budget exhausted"};
    }
  }
  int code = child.exitStatus() == QProcess::NormalExit ? child.exitCode() : -1;
  if (!code) {
    auto resources = load(out / "resource-use.json");
    resources["sampled_run_disk_bytes"] = Json::UInt64(peak);
    write(out / "resource-use.json", resources);
  }
  return {code, child.readAllStandardOutput().toStdString(),
          child.readAllStandardError().toStdString()};
}
} // namespace v5
