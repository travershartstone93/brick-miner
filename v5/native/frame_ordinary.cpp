#include "frame_ordinary.hpp"
#include "bundle.hpp"
#include "sqlite_projection.hpp"
#include "queue.hpp"
#include "regular_release.hpp"
#include <algorithm>
#include <QByteArray>
#include <QTemporaryDir>
#include <chrono>
#include <ctime>

namespace v5 {
namespace {
constexpr auto compiler = "/usr/bin/g++-15";
constexpr auto runtime_mount = "/opt/brick-frame";
constexpr auto loader = "/usr/lib/ld-linux-x86-64.so.2";
constexpr auto input_type = "application/zstd";
constexpr auto output_type = "application/json";

J pin_file(const Path &p) {
  return object({{"path",p.string()},{"sha256",digest(p)}});
}

J inputs(const Path &decision, const std::string &pin) {
  const auto grant = reviewed_release_decision(decision,pin,"frame_ordinary_qualification",
      "unllm.evaluator-frame-ordinary-qualification-decision/1");
  const auto proposal = load(pinned_projection_input(grant["proposal"]));
  const auto terminal = load(pinned_projection_input(grant["terminal_evidence"]));
  for (const auto *field : {"parent","terminal_evidence","contract"})
    check(proposal[field] == grant[field],"Frame proposal crossed the grant: " + std::string(field));
  check(grant["contract"]["max_input_bytes"] == 4096 && grant["contract"]["skippable_frames"] == "out_of_scope" &&
        terminal["operations"].size() == grant["members"].size() && grant["members"].size() == 2,
        "Unexpected frame qualification scope");
  const Path parent = grant["parent"]["path"].asString(), queue = terminal["queue"].asString();
  check_corpus(parent);
  check_corpus(queue);
  const auto batch = load(queue / "batch.json");
  const auto checkpoint = load(pinned_projection_input(terminal["terminal"]));
  check(dump(checkpoint["frame_terminal"]) == dump(verified_terminal_family_ledger(queue,batch)),
        "Frame terminal queue evidence changed");
  const auto &source = proposal["source"];
  const Path archive = source["package"]["path"].asString();
  check(archive.parent_path() == "/var/cache/pacman/pkg" && digest(archive) == source["package"]["sha256"].asString(),
        "Signed frame package no longer matches the terminal batch");
  for (const auto *field : {"license","archive_header","adapter","runtime","oracle"})
    (void)pinned_projection_input(source[field],2 * 1024 * 1024);
  check(source["dependency_pins"]["loader"] == digest(loader) &&
        source["dependency_pins"]["libc.so.6"] == digest("/usr/lib/libc.so.6") &&
        source["runtime"]["sha256"] == batch["freeze"]["materials"]["runtime/libzstd.so.1"],
        "Frame native runtime closure changed");
  auto jobs = array();
  for (const auto &job : grant["members"]) {
    const auto name = job.asString();
    auto entry = J();
    for (const auto &row : terminal["operations"])
      if (row["job"] == job) {
        check(entry.isNull(),"Duplicate approved frame job");
        entry = row;
      }
    const auto matching_proposal = std::find_if(proposal["members"].begin(),proposal["members"].end(),
        [&](const J &entry) { return entry["job"] == job; });
    check(matching_proposal != proposal["members"].end() && !entry.isNull() &&
          (*matching_proposal)["candidate"] == entry["candidate"] && (*matching_proposal)["result"] == entry["result"] &&
          (*matching_proposal)["checkpoint"] == entry["checkpoint"] && entry["candidate"] == batch["candidates"][name] &&
          entry["checkpoint"]["sha256"] == digest(queue / name / "checkpoint.json") &&
          entry["result"]["sha256"] == digest(queue / name / "result.json"),
          "Frame worker result crossed its source or terminal job");
    (void)pinned_projection_input(entry["checkpoint"]);
    (void)pinned_projection_input(entry["observations"]);
    const auto observed = load(pinned_projection_input(entry["result"]));
    const auto field = observed["oracle_field"].asString();
    const bool declared = field == "declared_size";
    const auto id = "zstd_frame_" + field;
    check((declared || field == "compressed_extent") && entry["candidate"]["oracle_field"] == field &&
          observed["symbol"] == entry["candidate"]["symbol"] &&
          observed["disposition"] == "standalone-verified" && observed["guard_controls_passed"] == true &&
          observed["reference_cases_passed"] == observed["declared_cases"] &&
          observed["oracle_sha256"] == source["oracle"]["sha256"] &&
          observed["runtime_sha256"] == source["runtime"]["sha256"] &&
          observed["adapter_sha256"] == source["adapter"]["sha256"],"Missing verified independent frame evidence");
    const auto task = object({{"id",id},{"call","brick_miner::" + id},{"from","in:application/zstd"},
        {"to","out:application/json"},{"packages",array({"Qt6Core"})},{"meaning",declared ?
        "Read first standard Zstandard frame declared uncompressed size" :
        "Read first complete standard Zstandard frame compressed extent"}});
    jobs.append(object({{"job",job},{"task",task},{"field",field},{"symbol",observed["symbol"]},
        {"standalone",entry["result"]},{"declaration",entry["candidate"]},
        {"unit",declared ? "declared_uncompressed_bytes" : "compressed_first_frame_bytes"}}));
  }
  const auto adapter = v5_root() / "fixtures/frame-metadata-file.hpp";
  auto toolchain = object({{"compiler",pin_file(compiler)},{"planner",pin_file(main_repo / "build/native/brick-provider-plan")},
      {"logic_worker",pin_file(main_repo / "build/native/unllm_logic_worker")},{"file_adapter",pin_file(adapter)},
      {"qtcore",pin_file("/usr/lib/libQt6Core.so.6")},{"language","C++20"}});
  return object({{"schema",frame_profile},{"decision",pin_file(decision)},{"parent",grant["parent"]},
      {"terminal_evidence",grant["terminal_evidence"]},{"proposal",grant["proposal"]},{"source",source},
      {"contract",grant["contract"]},{"jobs",jobs},{"toolchain",toolchain},
      {"limits",object({{"wall_seconds",600},{"workers",1},{"attempts_per_member",1},{"download_bytes",0}})},
      {"production_activation",false}});
}

} // namespace

J frame_ordinary_cases(const J &source, const J &job) {
  auto selected = array();
  const auto oracle = load(pinned_projection_input(source["oracle"]));
  for (const auto &test : oracle["cases"]) {
    auto expected = test[job["field"].asString()];
    check(expected["status"] == "known" ? expected["bytes"].isUInt64() :
          (expected["status"] == "invalid" || (expected["status"] == "unknown" && job["field"] == "declared_size")),
          "Invalid tagged oracle value");
    if (expected["status"] != "known")
      expected.removeMember("bytes");
    expected["unit"] = job["unit"];
    selected.append(object({{"name",test["name"]},{"hex",test["frame_hex"]},{"expected",expected}}));
  }
  for (const bool existing : {false,true}) {
    selected.append(object({{"name","input limit"},{"hex",std::string(8194,'0')},{"seed",existing},{"refuse",true}}));
    selected.append(object({{"name","skippable"},{"hex","502a4d1800000000"},{"seed",existing},{"refuse",true}}));
  }
  return selected;
}

namespace {
J complete_plan(const Path &bundle, const J &goal, const Path &out) {
  const auto emission = plan(bundle,goal,out);
  check(emission["clarifications"].empty() && emission["interpretation_errors"].empty(),
        "Ordinary frame request failed to reach planning: " + dump(emission));
  auto complete = array();
  for (const auto &item : emission["providers"])
    if (item["status"] == "complete" && item["uncovered"].empty())
      complete.append(item);
  return complete;
}

J prepare_member(const Path &parent, const Path &draft, const Files &catalog,
                 const J &job, const Path &out) {
  const auto &task = job["task"];
  const auto id = task["id"].asString();
  const auto row = select_binding(parse(catalog.at("providers/contracts.json"))["providers"],id,
      "miner_" + id,task["from"].asString(),task["to"].asString());
  const auto goal = spec_for(input_type,output_type,object({{"outcome",id},{"parameters",object()},{"uncovered",array()}}));
  write(out / "goal.json",goal);
  const auto removed = out / ".removed-bundle";
  write_tree(removed,remove_binding(catalog,row));
  const auto baseline = complete_plan(parent / "bundle",goal,out / "baseline");
  const auto exact_removal = complete_plan(removed,goal,out / "removed");
  const auto ordinary = complete_plan(draft,goal,out / "ordinary");
  check(baseline.empty() && exact_removal.empty() && ordinary.size() == 1,"Frame effect failed exact removal");
  const auto &p = ordinary[0u];
  const auto &steps = p["plan"]["steps"];
  check(steps.size() == 1 && steps[0u]["provider"] == id &&
        p["source"].asString().find(row["call"].asString()+"(") != std::string::npos,
        "Frame plan selected a different callable");
  fs::remove_all(removed);
  auto evidence = object({{"raw",row},{"baseline_complete",baseline.size()},
      {"exact_removal_complete",exact_removal.size()},{"ordinary_complete",ordinary.size()},
      {"plan_sha256",sha(dump(p["plan"]))},{"call",row["call"]}});
  write(out / "preparation.json",evidence);
  return p;
}

void run_member(const J &review, const J &job, const J &p, const Path &draft,
                const Path &work, const Path &out) {
  const auto &source = review["source"];
  const auto material = Path(source["archive_header"]["path"].asString()).parent_path();
  const auto library = pinned_projection_input(source["runtime"],2 * 1024 * 1024);
  const auto program_dir = out / "ordinary";
  QTemporaryDir scratch(QString::fromStdString((work / "frame-program-XXXXXX").string()));
  check(scratch.isValid(),"Cannot allocate disposable frame build directory");
  const auto executable = Path(scratch.path().toStdString()) / "program";
  build_emission(p,program_dir,executable,compiler,{},{"-std=c++20","-I",material,library,"-Wl,-rpath,/opt/brick-frame"});
  const auto linkage = run({"/usr/bin/readelf","-dW",executable},{.seconds=8,.max_output_bytes=65536});
  const auto symbols = run({"/usr/bin/readelf","--dyn-syms","-W",executable},{.seconds=8,.max_output_bytes=131072});
  const bool declared = job["field"] == "declared_size";
  check(linkage.find("[libzstd.so.1]") != linkage.npos && linkage.find("[/opt/brick-frame]") != linkage.npos &&
        symbols.find(" " + job["symbol"].asString() + "\n") != symbols.npos &&
        symbols.find(declared ? " ZSTD_findFrameCompressedSize\n" : " ZSTD_getFrameContentSize\n") == symbols.npos &&
        (symbols.find(" ZSTD_isError\n") != symbols.npos) == !declared,
        "Emitted frame binary references an unapproved runtime or function");
  auto invocation = [&](const Path &data) {
    auto args = sandbox(executable,data);
    args.insert(args.end()-1,{"--ro-bind",library.parent_path(),runtime_mount,"--"});
    return args;
  };
  auto resolve = invocation({});
  resolve.pop_back();
  append(resolve,{loader,"--list","/probe"});
  const auto linked = run(resolve,{.seconds=8,.max_output_bytes=65536});
  check(linked.find("libzstd.so.1 => /opt/brick-frame/libzstd.so.1") != linked.npos,
        "Loader selected a different Zstandard runtime");
  save(out / "resolved-runtime.txt",linked);
  auto ordered = frame_ordinary_cases(source,job), observed = array();
  write(out / "cases.json",ordered);
  write(out / "attempt.json",object({{"attempt",1},{"job",job["job"]},
      {"program_sha256",digest(executable)},{"decision",review["decision"]}}));
  unsigned n = 0;
  for (const auto &test : ordered) {
    const auto data = out / "inputs" / std::to_string(n++);
    const auto destination = data / "output";
    const auto hex = test["hex"].asString();
    const auto raw = QByteArray::fromHex(QByteArray::fromStdString(hex));
    check(raw.toHex().toStdString() == hex,"Invalid frozen frame fixture bytes");
    save(data / "input",raw.toStdString());
    const auto seeded = test["seed"].asBool();
    if (seeded)
      save(destination,"frame destination sentinel\n");
    auto args = invocation(data);
    append(args,{"input","output"});
    const auto result = execute(args,{.seconds=8,.probe_limits=true,.max_output_bytes=65536});
    save(data / "stderr",result.err);
    auto row = object({{"name",test["name"]},{"exit",result.status},{"input_sha256",digest(data / "input")}});
    if (test["refuse"].asBool()) {
      row["destination_preserved"] = seeded ? fs::is_regular_file(destination) &&
          bytes(destination) == "frame destination sentinel\n" : !fs::exists(destination);
      write(data / "verdict.json",row);
      check(result.status == 1 && row["destination_preserved"] == true,"Guard changed the frame destination");
    } else {
      row["value"] = load(destination);
      write(data / "verdict.json",row);
      check(result.status == 0 && dump(row["value"]) == dump(test["expected"]),
            "Frame oracle mismatch: " + test["name"].asString());
    }
    observed.append(row);
  }
  auto evidence = load(out / "preparation.json");
  evidence["observations"] = observed;
  evidence["program_sha256"] = digest(executable);
  evidence["header_sha256"] = digest(draft / "headers" / evidence["raw"]["header"].asString());
  evidence["runtime_sha256"] = digest(library);
  write(out / "integration.json",evidence);
  save(out / "standalone.json",bytes(pinned_projection_input(job["standalone"])));
}
} // namespace

J qualify_frame_ordinary(const Path &decision, const std::string &pin, bool preflight) {
  auto review = inputs(decision,pin);
  const Path parent = review["parent"]["path"].asString();
  (void)verify(parent,review["parent"]["sha256"].asString());
  const auto work = runs / ("v5-frame-ordinary-" + pin);
  const auto returned = work / "handoff.json";
  const auto sealed_return = work / "stage/handoff.json";
  if (!preflight && (fs::is_regular_file(returned) || fs::is_regular_file(sealed_return))) {
    const auto source = fs::is_regular_file(returned) ? returned : sealed_return;
    auto receipt = load(source);
    const auto package = work / "stage/package";
    check(receipt["decision"] == review["decision"] &&
          receipt["catalog"] == object({{"path",package.string()},{"sha256",digest(package / "manifest.json")}}),
          "Frame return crossed the reserved job or output");
    (void)verify(package,receipt["catalog"]["sha256"].asString());
    const auto guard = load(pinned_projection_input(receipt["conditional_return"]));
    check(guard["package"] == package.string() && guard["manifest_sha256"] == receipt["catalog"]["sha256"] &&
          digest(work / "stage/receipt.json") == guard["receipt_sha256"].asString(),
          "Frame return crossed its conditional proof");
    if (source == sealed_return) {
      write(returned,receipt);
      run({"sync","-f",work});
    }
    receipt["attempts_this_invocation"] = 0;
    return receipt;
  }
  check_corpus(work);
  const auto terminal = work / "ordinary-terminal.json";
  const auto export_terminal = [&](J result, unsigned attempts) {
    const auto reservation = load(pinned_projection_input(result["reservation"]));
    auto original = result;
    for (const auto *field : {"reservation","prepared","results"})
      original.removeMember(field);
    check(result["decision"] == review["decision"] &&
          reservation["review_sha256"] == sha(dump(original)) &&
          result["results"].size() == result["jobs"].size(),
          "Frame export crossed the terminal ordinary attempts");
    for (const auto &job : result["jobs"]) {
      const auto name = job["job"].asString();
      const auto &evidence = result["results"][name];
      check(Path(evidence["path"].asString()) == Path(result["prepared"].asString()) / name / "integration.json",
            "Frame terminal receipt crossed its result path");
      (void)pinned_projection_input(evidence);
    }
    const auto elapsed = reservation["ordinary_elapsed_seconds"].asDouble();
    check(elapsed >= 0 && elapsed < 600,"Frame qualification exhausted its approved budget");
    const auto begin = std::chrono::steady_clock::now();
    auto handoff = publish_frame_ordinary(parent,work,result);
    check(elapsed + std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count() < 600,
          "Frame export exhausted its approved budget");
    (void)verify(work / "stage/package",handoff["catalog"]["sha256"].asString());
    write(work / "handoff.json",handoff);
    run({"sync","-f",work});
    handoff["attempts_this_invocation"] = attempts;
    return handoff;
  };
  if (!preflight && fs::is_regular_file(terminal))
    return export_terminal(load(terminal),0);
  check(preflight || !fs::exists(work),"Frame approval already reserved; inspect its incomplete job");
  const auto plan_dir = fresh_run("v5-frame-ordinary-preparation");
  const auto raw_adapter = bytes(pinned_projection_input(review["source"]["adapter"]));
  const auto wrapper = bytes(review["toolchain"]["file_adapter"]["path"].asString());
  auto tasks = array(), provenance = object();
  Files headers;
  for (const auto &job : review["jobs"]) {
    const auto &task = job["task"];
    const auto id = task["id"].asString();
    tasks.append(task);
    provenance[id] = object({{"source",review["source"]["package"]},{"declaration",job["declaration"]},
                            {"notice",review["source"]["license"]},{"grant",review["decision"]}});
    headers.emplace(id,raw_adapter + "\n" + wrapper);
  }
  const auto bundle = register_tasks(read_tree(parent / "bundle"),tasks,headers,provenance,plan_dir);
  const auto draft = plan_dir / "bundle";
  write_tree(draft,bundle);
  auto plans = object();
  for (const auto &job : review["jobs"]) {
    const auto name = job["job"].asString();
    plans[name] = prepare_member(parent,draft,bundle,job,plan_dir / name);
  }
  write(plan_dir / "review.json",review);
  if (preflight)
    return object({{"status","preflight-ready"},{"preparation",plan_dir.string()},{"review",review},
        {"candidate_attempts",0},{"production_activation",false}});
  check(!fs::is_symlink(work) && fs::create_directory(work),
        "Frame approval already reserved; inspect the retained work instead of rerunning");
  const auto clock = std::chrono::steady_clock::now();
  const auto reservation = object({{"review_sha256",sha(dump(review))},
      {"worker",pin_file(fs::canonical("/proc/self/exe"))},{"prepared",pin_file(plan_dir / "review.json")},
      {"reserved_at",Json::Int64(std::time(nullptr))}});
  write(work / "reservation.json",reservation);
  run({"sync","-f",work});
  for (const auto &job : review["jobs"]) {
    const auto name = job["job"].asString();
    run_member(review,job,plans[name],draft,work,plan_dir / name);
  }
  auto completion = reservation;
  completion["reservation"] = pin_file(work / "reservation.json");
  completion["ordinary_elapsed_seconds"] = std::chrono::duration<double>(std::chrono::steady_clock::now() - clock).count();
  write(work / "completion.json",completion);
  review["prepared"] = plan_dir.string();
  review["reservation"] = pin_file(work / "completion.json");
  for (const auto &job : review["jobs"]) {
    const auto name = job["job"].asString();
    review["results"][name] = pin_file(plan_dir / name / "integration.json");
  }
  write(terminal,review);
  run({"sync","-f",work});
  return export_terminal(review,review["jobs"].size());
}
} // namespace v5
