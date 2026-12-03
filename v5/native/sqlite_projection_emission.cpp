#include "sqlite_projection.hpp"
#include <algorithm>
#include <regex>
#include <sstream>
#include <tuple>

namespace v5 {
namespace {
constexpr auto library = "libsqlite_typed_projection_trial.so";
constexpr auto staged_library = "prepared-reader/libsqlite_typed_projection_trial.so";
constexpr auto staged_runtime = "prepared-reader/runtime/lib/libsqlite3.so.0";
constexpr auto staged_header = "typed_row_trial_v1.hpp";

J reference(const Path &path, const J &pin) {
  return object({{"path",path.string()},{"sha256",pin}});
}

bool compile_only(const J &record) {
  return record["public_admission"] == false && record["runtime_authorized"] == false &&
         record["application_delivered"] == false;
}

J verified_evidence(const J &ref) {
  std::istringstream in(bytes(pinned_projection_input(ref)));
  auto files = object();
  static const std::regex hex("[a-f0-9]{64}");
  for (std::string line; std::getline(in,line);) {
    check(line.size() > 66 && line.substr(64,2) == "  " &&
          std::regex_match(line.substr(0,64),hex), "Invalid Main evidence index line");
    const auto path = line.substr(66), pin = line.substr(0,64);
    const auto member = pinned_projection_input(reference(path,pin),64 * 1024 * 1024);
    check(member == path && !files.isMember(path),"Invalid or repeated Main evidence member");
    files[path] = pin;
  }
  check(!files.empty(),"Empty Main evidence index");
  return files;
}

Path verified_experiment_file(const J &files, const J &ref) {
  const auto path = ref["path"].asString();
  check(ref["sha256"].isString() && files[path] == ref["sha256"],"Input is outside the Main evidence seal: " + path);
  return Path(path);
}

void verify_build_argv(const J &arm, const J &files, const J &proof, const J &profile,
                       const Path &job, int exit_code) {
  const auto argv = array({proof["builder"]["path"],"build",proof["catalog"]["path"],
      proof["catalog"]["sha256"],proof["task"]["path"],job.string(),"--prepare-typed-projection",
      profile["path"],profile["sha256"]});
  const auto run = job.parent_path();
  const auto stored = run / "build.argv.json", status = run / "build.exit";
  check(arm["argv"] == argv && arm["fresh_directory_argument_index"] == 5 &&
        arm["expected_exit"] == exit_code && files[stored.string()].isString() &&
        files[status.string()].isString() && load(stored) == argv &&
        bytes(status) == std::to_string(exit_code) + "\n", "Main build argv or outcome crossed its preparation arm");
}

J verify_baselines(const J &proof, const J &demand, const J &files) {
  const auto &baselines = proof["ordinary_baselines"];
  check(baselines.isArray() && baselines.size() == demand["origins"].size(),
        "Main proof does not cover the original catalog pair");
  auto seen = object();
  for (const auto &arm : baselines) {
    const auto &catalog = arm["catalog"], &checked_ref = arm["checked"];
    const auto pin = catalog["sha256"].asString();
    const auto &origins = demand["origins"];
    const auto it = std::find_if(origins.begin(),origins.end(),[&](const auto &origin) {
      return origin["catalog_sha256"] == pin;
    });
    check(it != origins.end() && !seen.isMember(pin),"Main proof crossed or repeated a catalog origin");
    const auto &origin = *it, &producer = origin["producer_evidence"];
    const auto manifest = pinned_projection_input(producer["origin"]["manifest"],16 * 1024 * 1024);
    const auto checked_path = verified_experiment_file(files,checked_ref);
    const auto checked = load(checked_path);
    const auto decision = checked_path.parent_path() / "job/decision.json";
    const auto gap = checked_path.parent_path() / "job/gap.json";
    check(catalog["path"] == manifest.parent_path().string() &&
          checked_ref["sha256"] == producer["checked_sha256"] &&
          checked["artifacts"]["decision.json"] == producer["decision_sha256"] &&
          checked["artifacts"]["gap.json"] == origin["gap_sha256"] &&
          files[decision.string()] == producer["decision_sha256"] &&
          files[gap.string()] == origin["gap_sha256"] &&
          checked["gap_id"] == demand["gap_id"] && checked["application_delivered"] == false &&
          checked["diagnosis"]["kind"] == "no_qualified_provider" &&
          checked["diagnosis"]["relation_reader_lookup"]["qualified_matches"] == array() &&
          proof["task_sha256"] == origin["lookup_task_sha256"] &&
          proof["task"]["sha256"] == producer["task"]["sha256"],
          "Main baseline differs from the validated gap or typed task");
    seen[pin] = object({{"catalog",catalog},{"checked",checked_ref},
        {"decision",reference(decision,producer["decision_sha256"])},{"gap",reference(gap,origin["gap_sha256"])}});
  }
  return seen;
}
} // namespace

void verify_projection_link(const Path &exe) {
  const auto tags = run({"/usr/bin/readelf","-dW",exe},{.seconds=8,.max_output_bytes=65536});
  const auto symbols = run({"/usr/bin/nm","-uCD",exe},{.seconds=8,.max_output_bytes=65536});
  check(tags.find(std::string("Shared library: [") + library + "]") != tags.npos &&
        symbols.find(" U unllm_row_trial_v1::read_projection(") != symbols.npos,
        "Executable does not import the pinned typed projection ABI");
}

J verify_projection_emission(const J &handoff, const J &candidate, const J &demand) {
  const auto proof = load(pinned_projection_input(handoff));
  const auto &chosen = proof["selected_declaration"];
  const auto packet = pinned_projection_input(candidate["packet"]);
  const auto &catalog = proof["catalog"];
  check(proof["schema"] == "unllm.prepared-typed-emission/1" &&
        proof["status"] == "compiled_unexecuted" && proof["job"] == typed_emission_job &&
        proof["build_scope"] == "compile-link-only" && compile_only(proof) &&
        proof["reader_invocations"] == 0 && proof["worker_launches"] == 0 &&
        proof["gap_id"] == demand["gap_id"] &&
        pinned_projection_input(proof["candidate_manifest"]) == packet &&
        proof["candidate_manifest"]["sha256"] == candidate["packet"]["sha256"] &&
        proof["oracle_commitment_sha256"] == candidate["public_oracle_commitment_sha256"] &&
        proof["qualification_budget"] == candidate["qualification_budget"] &&
        chosen["abi"] == "unllm.typed-row-trial/1" &&
        chosen["candidate_sha256"] == candidate["packet"]["sha256"] &&
        chosen["header_sha256"] == candidate["abi_sha256"] &&
        chosen["library_sha256"] == candidate["library_sha256"] &&
        chosen["sqlite_runtime_sha256"] == candidate["runtime_sha256"] &&
        chosen["callable"] == candidate["callable"] && chosen["library"] == library &&
        chosen["id"].isString() && !chosen["id"].asString().empty() &&
        chosen["from"] == "in:application/vnd.sqlite3" && chosen["to"] == "rows" &&
        chosen["access"] == "read_only",
        "Main preparation proof crossed the typed projection binding or demand");
  const auto &scope = proof["scope"];
  check(scope == object({{"access","read_only"},{"columns",object({{"max",16},{"min",1},{"names","ascii_identifier"}})},
        {"concurrent_writers","absent"},{"file_format","stable_rollback_database"},{"file_type","regular"},
        {"ordering","unspecified"},{"relation","stored_table"},{"schema","main"},{"sidecars","absent"},
        {"storage_classes",array({"integer","text","null"})}}),
        "Main preparation scope differs from the prepared reader");
  const auto files = verified_evidence(proof["evidence"]);
  const auto baselines = verify_baselines(proof,demand,files);
  const auto &baseline = baselines[catalog["sha256"].asString()];
  check(baseline["catalog"] == catalog && !baseline.isNull(),"Main preparation has no matching ordinary baseline");
  pinned_projection_input(proof["builder"],64 * 1024 * 1024);
  check(pinned_projection_input(proof["candidate_build_inputs"]) == packet.parent_path() / "build-inputs.json" &&
        proof["candidate_build_inputs"]["sha256"] == candidate["toolchain_sha256"],
        "Main preparation names a different candidate build");
  pinned_projection_input(proof["main_build_inputs"]);
  const auto task = load(verified_experiment_file(files,proof["task"]));
  const auto program = verified_experiment_file(files,proof["program"]);
  const auto job = program.parent_path();
  const auto &build = proof["build"], &remove = proof["exact_removal"];
  const auto &full_profile = proof["preparation_profile"], &removal_profile = remove["profile"];
  auto profile = load(verified_experiment_file(files,full_profile));
  check(profile == object({{"schema","unllm.typed-projection-preparation/1"},{"build_scope","compile-link-only"},
        {"candidate",proof["candidate_manifest"]},{"gap_id",proof["gap_id"]},{"origin_catalog_sha256",catalog["sha256"]},
        {"task_sha256",proof["task_sha256"]},{"scope",scope},{"bindings",array({chosen})}}),
        "Main preparation profile differs from the selected binding");
  profile["bindings"] = array();
  check(load(verified_experiment_file(files,removal_profile)) == profile,
        "Main exact removal changed more than the selected binding");

  const auto removal_decision = verified_experiment_file(files,remove["decision"]);
  const auto removal_job = removal_decision.parent_path();
  verify_build_argv(build,files,proof,full_profile,job,0);
  verify_build_argv(remove,files,proof,removal_profile,removal_job,2);
  const auto conditional = load(Path(baseline["decision"]["path"].asString()));
  auto positive = load(verified_experiment_file(files,build["decision"]));
  auto negative = load(removal_decision);
  J selected, removed;
  check(positive.removeMember("qualification_preparation",&selected) &&
        negative.removeMember("qualification_preparation",&removed) &&
        positive == conditional && negative == conditional &&
        selected["status"] == "selected_for_compile_only" && removed["status"] == "no_prepared_binding" &&
        selected["selected_declaration"] == chosen && !removed.isMember("selected_declaration") &&
        selected["profile_sha256"] == full_profile["sha256"] && removed["profile_sha256"] == removal_profile["sha256"] &&
        selected["scope"] == scope && removed["scope"] == scope &&
        selected["candidate"] == proof["candidate_manifest"] && removed["candidate"] == proof["candidate_manifest"] &&
        compile_only(selected) && compile_only(removed),"Main inclusion or removal changed the ordinary decision");
  const auto removal_trace = verified_experiment_file(files,remove["trace"]);
  const auto trace = bytes(removal_trace);
  static const std::regex compiler(R"trace(execve\("[^"]*/(g\+\+-15|cc1plus|collect2|as|ld|pkg-config)",)trace");
  check(remove["compiler_launches"] == 0 && remove["expected_preparation_status"] == "no_prepared_binding" &&
        removal_trace == removal_job.parent_path() / "build.process.log" && !std::regex_search(trace,compiler) &&
        files[(removal_job / "gap.json").string()] == baseline["gap"]["sha256"],
        "Main exact removal did not stop with the original gap before compilation");
  for (const auto *member : {"program","compiler-argv.json","emission.json"})
    check(!fs::exists(removal_job / member) && !fs::is_symlink(removal_job / member),
          "Main exact removal contains a compiled or emitted artifact");

  const auto receipt = load(verified_experiment_file(files,build["receipt"]));
  const auto plan = load(verified_experiment_file(files,build["plan"]));
  check(receipt["schema"] == "unllm.typed-projection-compile/1" &&
        receipt["status"] == "compiled_unexecuted" && receipt["reader_invocations"] == 0 &&
        receipt["builder_sha256"] == proof["builder"]["sha256"] && receipt["gap_id"] == proof["gap_id"] &&
        receipt["task_sha256"] == proof["task_sha256"] && receipt["catalog_sha256"] == catalog["sha256"] &&
        receipt["preparation"] == selected && receipt["files"]["program"] == proof["program"]["sha256"] &&
        receipt["files"]["decision.json"] == build["decision"]["sha256"] &&
        receipt["files"]["emission.json"] == build["plan"]["sha256"] &&
        receipt["files"]["compiler-argv.json"] == build["compiler_argv"]["sha256"] &&
        plan["providers"].size() == 1 && plan["providers"][0u]["status"] == "complete" &&
        plan["providers"][0u]["plan"]["kind"] == "prepared_typed_projection" &&
        plan["providers"][0u]["plan"]["steps"][0u]["prepared_declaration"] == chosen,
        "Main compiled program or emission plan differs from the exact declaration");
  const auto &artifacts = receipt["files"];
  for (const auto &member : artifacts.getMemberNames())
    verified_experiment_file(files,reference(job / member,artifacts[member]));
  const auto compiler_argv = strings(load(verified_experiment_file(files,build["compiler_argv"])));
  check(!compiler_argv.empty() && compiler_argv[0] == "/usr/bin/g++-15" &&
        std::count(compiler_argv.begin(),compiler_argv.end(),staged_library) == 1 &&
        std::count(compiler_argv.begin(),compiler_argv.end(),staged_runtime) == 1,
        "Main compiler invocation did not link the prepared dependencies");
  for (const auto &[name,member,pin] : {std::tuple{"candidate_library",staged_library,chosen["library_sha256"]},
         std::tuple{"sqlite_runtime",staged_runtime,chosen["sqlite_runtime_sha256"]},
         std::tuple{"header",staged_header,chosen["header_sha256"]}})
    check(proof["staged_inputs"][name] == reference(job / member,pin) && artifacts[member] == pin,
          "Main staged dependency differs from the prepared candidate");
  verify_projection_link(program);
  const auto dynamic = [](const Path &file) {
    return run({"/usr/bin/readelf","-dW",file},{.seconds=8,.max_output_bytes=65536});
  };
  const auto tags = dynamic(program);
  const auto sqlite_needed = "Shared library: [libsqlite3.so.0]";
  check(tags.find(sqlite_needed) != tags.npos &&
        tags.find("[$ORIGIN/prepared-reader:$ORIGIN/prepared-reader/runtime/lib]") != tags.npos &&
        dynamic(job / staged_library).find(sqlite_needed) != std::string::npos &&
        dynamic(job / staged_runtime).find("Library soname: [libsqlite3.so.0]") != std::string::npos,
        "Main ELF linkage differs from the pinned SQLite dependency chain");
  check(proof["trial_program_argv_template"] == array({program.string(),"{INPUT_DB}","{OUTPUT_TSV}"}) &&
        task["operation"]["format"]["invocation"] == "input_output_paths",
        "Main app does not have the pinned DB OUTPUT invocation");
  return object({{"handoff",handoff},{"main_revision",proof["main_revision"]},{"program",proof["program"]},
      {"argv",array({"$db","$output"})},{"binding",chosen},{"baselines",baselines},
      {"ordinary_plan",build["plan"]},{"exact_removal_decision",remove["decision"]},
      {"removal_profile_sha256",removal_profile["sha256"]},{"removal_trace",remove["trace"]},
      {"runtime_scope",scope},{"task",proof["task"]},{"task_sha256",proof["task_sha256"]},
      {"input_schema",task["operation"]["source"]},{"report_format",task["operation"]["format"]}});
}
} // namespace v5
