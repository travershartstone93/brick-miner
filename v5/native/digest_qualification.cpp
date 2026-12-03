#include "digest_qualification.hpp"
#include "bundle.hpp"
#include "queue.hpp"
#include <QTemporaryDir>
#include <algorithm>
#include <chrono>
#include <regex>
#include <tuple>

namespace v5 {
namespace {
constexpr auto decision_member = "launch-decision.json";
constexpr auto kind = "documented-digest-standalone";
constexpr auto executable_scope = "offline_bounded_caller_owned_digest_qualification";

J grant_for(const Path &proposal, const std::string &pin, J *allowed = nullptr) {
  const auto policy = load(v5_root() / "family-launch-authorities.json");
  check(policy["schema"] == "unllm.family-launch-authorities/1" && policy["approvals"].isObject(),
        "Invalid trusted family execution registry");
  const auto &grant = policy["approvals"][pin];
  if (grant.isNull())
    return {};
  const auto path = proposal.parent_path() / decision_member;
  check(grant.size() == 2 && grant["kind"] == kind && fs::is_regular_file(path) &&
        !fs::is_symlink(path) && digest(path) == grant["decision_sha256"].asString(),
        "Documented digest approval or decision crossed its proposal");
  const auto decision = load(path);
  check(decision["decision"] == "approved" && decision["permission"] == executable_scope &&
        decision["proposal_sha256"] == pin && decision["production_activation"] == false,
        "Decision did not authorize this offline digest proposal");
  if (allowed)
    *allowed = decision["allowed_algorithms"];
  return grant;
}

J read_proposal(const Path &proposal, const std::string &pin) {
  const auto text = bytes(proposal);
  check(sha(text) == pin,"Documented digest proposal pin differs");
  const auto spec = parse(text);
  const auto &files = spec["files"];
  check(spec["schema"] == digest_proposal_schema && spec["permission_requested"] == executable_scope &&
        spec["candidate_attempts"] == 0 && spec["qualification_authorized"] == false &&
        files.isObject() && files.size() <= 200 && files.isMember("references.json"),
        "Invalid documented digest preparation capsule");
  auto actual = tree_hashes(proposal.parent_path());
  actual.removeMember(proposal.filename().string());
  actual.removeMember(decision_member);
  check(actual == files,"Unexpected file or changed digest proposal artifact");
  for (const auto &name : files.getMemberNames()) {
    const auto member = project_file(proposal.parent_path(),name);
    check(member == proposal.parent_path() / name && fs::is_regular_file(member),
          "Unsafe digest proposal artifact: " + name);
  }
  for (const auto &name : spec["runtime_dependencies"].getMemberNames()) {
    const auto &link = spec["runtime_dependencies"][name];
    const Path path = link["path"].asString();
    check(path.parent_path() == "/usr/lib" && fs::canonical(Path("/usr/lib") / name) == path &&
          digest(path) == link["sha256"].asString(),"Signed digest runtime dependency changed: " + name);
  }
  check(spec["toolchain"]["compiler_sha256"] == digest("/usr/bin/g++-15") &&
        spec["toolchain"]["loader_sha256"] == digest("/usr/lib/ld-linux-x86-64.so.2"),
        "Digest qualification toolchain changed");
  return spec;
}

J cases_for(const Path &directory, const J &candidate) {
  const auto references = load(directory / "references.json");
  for (const auto &plan : references["plans"])
    if (compact_hash(plan) == candidate["reference_plan_sha256"].asString()) {
      check(plan["algorithm"] == candidate["algorithm"] && plan["declaration_sha256"] == candidate["declaration_sha256"] &&
            plan["candidate_execution_authorized"] == false,"Digest reference plan crossed its adapter");
      return plan["cases"];
    }
  throw std::runtime_error("No independent digest cases for the selected declaration");
}
} // namespace

J preflight_digest_qualification(const Path &parent, const std::string &pin,
                                 const Path &proposal, const std::string &proposal_pin) {
  check_corpus(proposal);
  check_corpus(parent);
  const auto spec = read_proposal(proposal,proposal_pin);
  check(spec["baseline"] == object({{"path",parent.string()},{"sha256",pin}}) &&
        digest(parent / "manifest.json") == pin,"Digest proposal crossed its comparison parent");
  const auto &caps = spec["limits"], &members = spec["candidates"];
  check(caps == object({{"workers",1},{"max_attempts_per_candidate",1},{"wall_seconds",600},
          {"cpu_seconds_per_process",60},{"address_space_mib",1024},{"disk_mib",512},{"download_bytes",0}}) &&
        members.isArray() && !members.empty() && members.size() <= 4,
        "Digest qualification exceeded its bounded scope");
  const auto directory = proposal.parent_path();
  std::set<std::string> algorithms;
  for (const auto &candidate : members) {
    const auto cases = cases_for(directory,candidate);
    check(algorithms.insert(candidate["algorithm"].asString()).second &&
          spec["files"][candidate["adapter"].asString()] == candidate["adapter_sha256"] &&
          cases.size() == candidate["known_test_cases"].asUInt() && cases.size() <= 16 &&
          candidate["max_bytes_per_record"].asUInt() == 4096,
          "Digest proposal adapter or case budget differs");
  }
  const auto scope = "v5-family-" + proposal_pin;
  const auto run = runs / scope, reservation = runs / ("." + scope + "-reservation.json");
  J allowed, eligible = array(), withheld = array();
  const auto grant = grant_for(proposal,proposal_pin,&allowed);
  std::set<std::string> selected;
  if (!allowed.isNull()) {
    check(allowed.isArray() && !allowed.empty(),"Expected a nonempty scoped digest algorithm selection");
    for (const auto &name : allowed)
      check(name.isString() && algorithms.contains(name.asString()) && selected.insert(name.asString()).second,
            "Digest decision selects an unprepared or duplicate algorithm");
  }
  for (const auto &candidate : members)
    if (grant.isNull() || (!selected.empty() && !selected.contains(candidate["algorithm"].asString())))
      withheld.append(candidate["algorithm"]);
    else
      eligible.append(candidate);
  return object({{"schema","unllm.family-batch-preflight/1"},{"dispatch_schema",digest_dispatch_schema},
      {"proposal_sha256",proposal_pin},{"parent_sha256",pin},{"launch_authority",grant},
      {"can_launch",!grant.isNull()},{"first_blocker",grant.isNull() ? "missing exact documented digest launch approval" : ""},
      {"limits",object({{"workers",1},{"wall_seconds",600},{"wall_seconds_per_step",120},
          {"cpu_seconds_per_process",60},{"address_space_mib_per_process",1024},{"disk_mib_per_run",512},
          {"reserve_mib",512},{"max_attempts",1},{"download_bytes",0}})},
      {"proposed_locations",object({{"root",run.string()},{"queue",(run / "scored").string()},
          {"reservation",reservation.string()}})},{"reserved",fs::exists(reservation)},{"candidate_attempts",0},
      {"scope","Standalone raw-byte reference observations. Ordinary construction and publication remain separate."},
      {"candidates",members},{"eligible",eligible},{"withheld",withheld},{"production_activation",false}});
}

J plan_digest_qualification(const J &preflight, const Path &parent, const Path &proposal,
                             const J &identity, Json::Int64 start) {
  const auto &pin = preflight["proposal_sha256"], &grant = preflight["launch_authority"];
  check(preflight["can_launch"] == true && grant == grant_for(proposal,pin.asString()) &&
        identity["grant_sha256"] == compact_hash(grant),"Expected a scoped digest launch authorization");
  auto jobs = object();
  for (auto candidate : preflight["eligible"]) {
    const auto id = "family-digest-" + candidate["algorithm"].asString();
    static const std::regex job_name("family-digest-[a-z0-9]+");
    check(std::regex_match(id,job_name),"Invalid documented digest job identity");
    candidate["family"] = kind;
    jobs[id] = candidate;
  }
  auto freeze = object({{"dispatch_grant_sha256",compact_hash(grant)},{"environment",environment_pins()},
      {"parent_sha256",preflight["parent_sha256"]},{"proposal_sha256",pin},{"packages",array()}});
  return object({{"schema",family_batch_schema},{"dispatch_schema",digest_dispatch_schema},
      {"proposal",proposal.string()},{"proposal_sha256",pin},{"parent",parent.string()},
      {"parent_sha256",preflight["parent_sha256"]},{"launch_identity",identity},{"freeze",freeze},
      {"freeze_sha256",sha(dump(freeze))},{"release_sha256",grant["decision_sha256"]},
      {"limits",preflight["limits"]},{"started_at",start},{"deadline",start + 600},
      {"development_controls",false},{"inventory",array()},{"candidates",jobs},
      {"nomination",object({{"comparison_package",parent.string()},{"comparison_manifest_sha256",preflight["parent_sha256"]},
          {"documented_digest_qualification",object({{"proposed",preflight["candidates"].size()},
              {"eligible",jobs.size()},{"withheld",preflight["withheld"]}})},
          {"family_batch",object({{"families",array()},{"jobs",jobs}})}})}});
}

void verify_digest_dispatch(const J &batch) {
  const Path proposal = batch["proposal"].asString(), parent = batch["parent"].asString();
  const auto report = preflight_digest_qualification(parent,batch["parent_sha256"].asString(),
                                                     proposal,batch["proposal_sha256"].asString());
  check(dump(plan_digest_qualification(report,parent,proposal,batch["launch_identity"],batch["started_at"].asInt64())) ==
        dump(batch),"Frozen digest job or approval changed");
}

std::vector<Path> digest_qualification_mounts(const J &batch, const Path &work) {
  const Path proposal = batch["proposal"].asString();
  const auto reservation = runs / (".v5-family-" + batch["proposal_sha256"].asString() + "-reservation.json");
  return {proposal.parent_path(),reservation,work.parent_path() / "request.json"};
}

void qualify_documented_digest(const J &batch, const std::string &name, const Path &work, const Path &out) {
  const Path proposal = batch["proposal"].asString(), directory = proposal.parent_path();
  const auto pin = batch["proposal_sha256"].asString();
  const auto grant = grant_for(proposal,pin);
  const auto &identity = batch["launch_identity"];
  const auto reservation = runs / (".v5-family-" + pin + "-reservation.json");
  check(!grant.isNull() && identity["grant_sha256"] == compact_hash(grant) &&
        load(reservation) == object({{"queue_root",work.parent_path().string()},{"identity",identity}}) &&
        load(work.parent_path() / "request.json") ==
            object({{"identity",identity},{"started_at",batch["started_at"]}}),
        "Documented digest worker crossed the spent grant");
  const auto spec = read_proposal(proposal,pin);
  const auto &candidate = batch["candidates"][name];
  const auto cases = cases_for(directory,candidate);
  const auto adapter = candidate["adapter"].asString(), call = candidate["call"].asString();
  const std::regex adapter_name(R"(digest_[a-z0-9]+_records[.]hpp)"), callable("brick_miner::digest_[a-z0-9]+_records"),
                   hex("[0-9a-f]*"), so_name(R"(lib[A-Za-z0-9_-]+\.so\.[0-9][.0-9]*)");
  const auto runtime_name = Path(spec["runtime_member"].asString()).filename().string();
  check(std::regex_match(adapter,adapter_name) && std::regex_match(call,callable) &&
        std::regex_match(runtime_name,so_name),"Invalid documented digest adapter symbol or library");
  const auto runtime = directory / "runtime" / runtime_name;
  std::string driver = "#include \"" + adapter + "\"\n#include <iostream>\n"
      "int main() {\n  const auto decode = [](const std::string& hex) {\n"
      "    std::string bytes;\n    for (std::size_t i = 0; i < hex.size(); i += 2)\n"
      "      bytes.push_back(static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16)));\n"
      "    return bytes;\n  };\n";
  auto inputs = Strings{};
  for (const auto &probe : cases) {
    const auto input = probe["input_hex"].asString(), expected = probe["expected_hex"].asString();
    check(input.size() == 2 * probe["bytes"].asUInt() && std::regex_match(input,hex) &&
          !expected.empty() && std::regex_match(expected,hex),"Invalid independent digest input encoding");
    inputs.push_back("decode(\"" + input + "\")");
  }
  driver += "  const auto observed = " + call + "({" + join(inputs,", ") + "});\n"
      "  for (const auto& row : observed) std::cout << row << '\\n';\n"
      "  if (!" + call + "({}).empty()) return 1;\n"
      "  try { (void)" + call + "({std::string(4097, 'x')}); }\n"
      "  catch (const std::runtime_error& error) {\n"
      "    if (std::string(error.what()) != \"Digest input exceeds the reviewed span\") return 3;\n"
      "    std::cout << \"oversize-refused\\n\"; return 0;\n"
      "  }\n"
      "  return 2;\n}\n";
  save(out / "client.cpp",driver);
  const auto program = probe_program(out / "program");
  run({"/usr/bin/g++-15","-std=c++20","-O1","-I",directory / "usr/include","-I",directory,
       out / "client.cpp",runtime,"-Wl,-rpath,/opt/brick-digest","-o",program},
      {.seconds=40,.max_output_bytes=256*1024});
  Strings mount{"bwrap","--unshare-net","--ro-bind","/usr","/usr",
                "--symlink","usr/lib","/lib","--symlink","usr/lib","/lib64",
                "--ro-bind",(directory / "runtime").string(),"/opt/brick-digest","--ro-bind",program,"/probe","--"};
  const auto linkage = run({"/usr/bin/readelf","-dW",program},{.seconds=10,.max_output_bytes=65536});
  check(linkage.find("[" + runtime_name + "]") != linkage.npos &&
        linkage.find("[/opt/brick-digest]") != linkage.npos,"Digest executable did not link the pinned runtime soname");
  append(mount,{"/usr/lib/ld-linux-x86-64.so.2","--list","/probe"});
  const auto resolved = run(mount,{.seconds=8,.max_output_bytes=65536});
  check(resolved.find(runtime_name + " => /opt/brick-digest/" + runtime_name) != resolved.npos,
        "Digest loader resolved an alternate implementation");
  auto args = sandbox(program,{});
  args.insert(args.end()-1,{"--ro-bind",(directory / "runtime").string(),"/opt/brick-digest"});
  const auto output = run(args,{.seconds=8,.probe_limits=true,.max_output_bytes=65536});
  auto expected = std::string{};
  for (const auto &probe : cases)
    expected += probe["expected_hex"].asString() + "\n";
  expected += "oversize-refused\n";
  check(output == expected,"Compiled digest output differs from the independent reference or oversize control");
  save(out / "resolved-runtime.txt",resolved);
  save(out / "observed.txt",output);
  write(out / "result.json",object({{"disposition","standalone-verified"},{"algorithm",candidate["algorithm"]},
      {"reference_plan_sha256",candidate["reference_plan_sha256"]},{"passed",cases.size()},
      {"oversize_refused",true},{"program_sha256",digest(program)},{"runtime_sha256",digest(runtime)},
      {"ordinary_qualified",false},{"staged",false},{"new_distinct_capabilities",0}}));
  run({"sync","-f",out / "result.json"});
  fs::remove_all(out / ".test-programs");
}

namespace {
constexpr auto ordinary_permission = "offline_ordinary_digest_qualification_and_isolated_reviewed_catalog";

Path checked_ref(const J &reference) {
  const Path path = reference["path"].asString();
  check_corpus(runs / "ordinary-digest-input");
  const auto relative = path.lexically_relative(runs.parent_path());
  check(!relative.empty() && *relative.begin() != ".." && path == fs::canonical(path) &&
        fs::is_regular_file(path) && digest(path) == reference["sha256"].asString(),
        "Digest evidence changed: " + path.string());
  return path;
}

void check_decision(const J &decision, const std::string &pin) {
  const auto pins = load(v5_root() / "family-launch-authorities.json")["ordinary_digest_decisions"];
  check(std::find(pins.begin(),pins.end(),J(pin)) != pins.end() &&
        decision["permission"] == ordinary_permission && decision["decision"] == "approved" &&
        decision["production_activation"] == false &&
        decision["scope"]["max_bytes_per_record"] == 4096 &&
        decision["scope"]["input"] == "caller-owned ordered byte records" &&
        decision["scope"]["output"] == "one lowercase hex digest per record in order" &&
        decision["algorithms"].isArray() && !decision["algorithms"].empty(),
        "Missing exact ordinary digest authority");
}

J digest_scope(const J &candidate, const J &spec, const J &decision) {
  const auto member = "runtime/" + Path(spec["runtime_member"].asString()).filename().string();
  check(spec["signed_source"]["package"]["sha256"] == decision["scope"]["source_sha256"] &&
        spec["runtime_member"] == decision["scope"]["runtime_member"] &&
        candidate["max_bytes_per_record"] == decision["scope"]["max_bytes_per_record"] &&
        std::count(decision["algorithms"].begin(),decision["algorithms"].end(),candidate["algorithm"]) == 1,
        "Digest scope crossed approved dependency, algorithm or record bound");
  return object({{"schema","unllm.bounded-record-digest/1"},{"algorithm",candidate["algorithm"]},
      {"input",object({{"role","ordered_byte_records"},{"max_bytes_per_record",candidate["max_bytes_per_record"]},
          {"ownership","caller_owned"},{"whole_file",false}})},
      {"output",object({{"role","digest_records"},{"encoding","lowercase_hex"},{"cardinality","one_per_input"},
          {"order","input_order"}})},{"runtime_member",spec["runtime_member"]},
      {"runtime_sha256",spec["files"][member]},{"source_sha256",spec["signed_source"]["package"]["sha256"]},
      {"declaration_sha256",candidate["declaration_sha256"]}});
}

std::string to_hex(const std::string &bytes) {
  static constexpr char digits[] = "0123456789abcdef";
  std::string encoded;
  encoded.reserve(bytes.size()*2);
  for (const unsigned char c : bytes) {
    encoded += digits[c >> 4];
    encoded += digits[c & 15];
  }
  return encoded;
}

bool names_algorithm(const J &value, const std::regex &name) {
  if (value.isString())
    return std::regex_search(value.asString(),name);
  return (value.isArray() || value.isObject()) &&
      std::any_of(value.begin(),value.end(),[&](const J &child){ return names_algorithm(child,name); });
}

J emitted_cases(const J &candidate, const J &references) {
  const auto &pins = references["reference_tools"];
  for (const auto *tool : {"/usr/bin/nettle-hash","/usr/lib/libnettle.so.9"})
    check(pins[tool] == digest(tool),"Independent reference changed: " + std::string(tool));
  std::map<std::string,std::string> cache;
  auto cases = array();
  for (const auto &[name,records,terminated] : std::vector<std::tuple<std::string,Strings,bool>>{
      {"zero-records",{},false},{"one-empty-record",{""},true},
      {"ordered-with-duplicates",{"first","","second","first"},true},
      {"binary-unterminated",{std::string("a\0\x80z",4),"abc"},false},
      {"maximum-record",{std::string(4096,'x')},true}}) {
    auto expected = array();
    std::string input;
    for (size_t i = 0; i < records.size(); ++i) {
      const auto &record = records[i];
      const auto [at,added] = cache.try_emplace(record);
      if (added)
        at->second = to_hex(run({"/usr/bin/nettle-hash","-a",candidate["algorithm"].asString(),"--raw"},
                               {.input=record,.seconds=3,.max_output_bytes=256}));
      expected.append(at->second);
      input += record;
      if (terminated || i + 1 < records.size())
        input += '\n';
    }
    cases.append(object({{"name",name},{"input_hex",to_hex(input)},{"json",expected}}));
  }
  for (const bool existing : {false,true})
    cases.append(object({{"name",existing ? "late-oversize-preserve" : "late-oversize-no-output"},
        {"input_hex",to_hex("first\n" + std::string(4097,'x') + "\n")},
        {"reject",true},{"existing_destination",existing}}));
  return cases;
}

J ordinary_emission(const Path &out, const Path &parent, const Path &capsule,
                    const J &spec, const J &task, const J &origin, const J &cases,
                    const std::string &adapter) {
  const auto id = task["id"].asString();
  const auto goal = spec_for("text/plain","application/json",
                            object({{"outcome",id},{"parameters",object()},{"uncovered",array()}}));
  write(out / "typed-goal.json",goal);
  auto catalog = register_tasks(read_tree(parent),array({task}),{{id,adapter}},object({{id,origin}}),out);
  const auto row = select_binding(parse(catalog.at("providers/contracts.json"))["providers"],
                                  id,"miner_" + id,"strings","strings");
  const auto draft = out / ".bundle";
  auto arms = object();
  for (const std::string arm : {"baseline","removed","staged"}) {
    const auto dir = out / arm;
    if (arm != "baseline")
      write_tree(draft,arm == "removed" ? remove_binding(catalog,row) : catalog);
    const auto emission = plan(arm == "baseline" ? parent : draft,goal,dir);
    fs::remove_all(draft);
    check(emission["clarifications"].empty() && emission["interpretation_errors"].empty(),
          "Ordinary digest request refused before planning");
    auto complete = array();
    for (const auto &p : emission["providers"])
      if (p["status"] == "complete" && p["uncovered"].empty())
        complete.append(p);
    arms[arm] = object({{"plans",complete.size()},{"emission_sha256",sha(dump(emission))}});
    check(complete.size() == (arm == "staged" ? 1u : 0u),"Digest did not pass ordinary exact removal: " + arm);
    if (arm != "staged")
      continue;
    auto chain = array();
    for (const auto &step : complete[0u]["plan"]["steps"])
      chain.append(step["provider"]);
    check(chain == array({"read_lines",id,"write_texts"}) &&
          complete[0u]["source"].asString().find(row["call"].asString()+"(") != std::string::npos,
          "Ordinary emitter selected the wrong digest or file endpoint");
    const auto soname = Path(spec["runtime_member"].asString()).filename().string();
    const auto library = capsule / "runtime" / soname;
    QTemporaryDir scratch(QString::fromStdString((dir / "program-XXXXXX").string()));
    check(scratch.isValid(),"Cannot allocate disposable ordinary program directory");
    const auto exe = Path(scratch.path().toStdString()) / "program";
    build_emission(complete[0u],dir,exe,"/usr/bin/g++-15",{},
                   {"-I",capsule / "usr/include",library,"-Wl,-rpath,/opt/brick-digest"});
    const auto linkage = run({"/usr/bin/readelf","-dW",exe},{.seconds=8,.max_output_bytes=65536});
    check(linkage.find("[" + soname + "]") != linkage.npos &&
          linkage.find("[/opt/brick-digest]") != linkage.npos,"Emitted digest crossed the approved ELF");
    auto run_sandbox = [&](const Path &data) {
      auto args = sandbox(exe,data);
      args.insert(args.end()-1,{"--ro-bind",(capsule / "runtime").string(),"/opt/brick-digest","--"});
      return args;
    };
    auto args = run_sandbox({});
    args.pop_back();
    append(args,{"/usr/lib/ld-linux-x86-64.so.2","--list","/probe"});
    const auto resolved = run(args,{.seconds=8,.max_output_bytes=65536});
    check(resolved.find(soname + " => /opt/brick-digest/" + soname) != resolved.npos,
          "Emitted digest resolved the wrong runtime");
    save(out / "resolved-runtime.txt",resolved);
    auto observations = array();
    for (const auto &test : cases) {
      const auto dir_case = dir / test["name"].asString();
      const auto out_file = dir_case / "output";
      const auto hex = test["input_hex"].asString();
      std::string raw;
      for (size_t i = 0; i < hex.size(); i += 2)
        raw += static_cast<char>(std::stoi(hex.substr(i,2),nullptr,16));
      save(dir_case / "input",raw);
      if (test["existing_destination"].asBool())
        save(out_file,"original");
      auto invocation = run_sandbox(dir_case);
      append(invocation,{"input","output"});
      const auto exit = execute(invocation,{.seconds=8,.probe_limits=true,.max_output_bytes=65536}).status;
      if (test["reject"].asBool()) {
        const bool preserved = test["existing_destination"].asBool() ? bytes(out_file) == "original" :
            !fs::exists(out_file);
        check(exit == 1 && preserved,"Oversize digest changed the destination");
        observations.append(object({{"exit",exit},{"destination_preserved",preserved}}));
      } else {
        check(exit == 0 && load(out_file) == test["json"],"Independent ordinary digest mismatch: " +
              test["name"].asString());
        observations.append(load(out_file));
      }
    }
    for (const auto *file : {"component.hpp","main.cpp"})
      fs::copy_file(dir / file,out / file);
    arms[arm]["observations"] = observations;
    arms[arm]["chain"] = chain;
    arms[arm]["binary_sha256"] = digest(exe);
    arms[arm]["runtime_sha256"] = digest(library);
  }
  return object({{"row",row},{"arms",arms}});
}
} // namespace

void verify_digest_ordinary_member(const Path &evidence, const J &member, const J &grant) {
  const auto capsule = evidence.parent_path() / "digest-capsule";
  const auto decision = load(capsule / "ordinary-decision.json");
  const auto &review = grant["digest_ordinary"];
  check_decision(decision,digest(capsule / "ordinary-decision.json"));
  check(decision["baseline"]["sha256"] == grant["parent_sha256"] &&
        decision["evidence"]["sha256"] == digest(capsule / "standalone-return.json"),
        "Ordinary digest decision crossed the checked parent or terminal evidence");
  const auto proof = load(capsule / "standalone-return.json");
  check(proof["proposal"]["sha256"] == digest(capsule / "proposal.json") &&
        proof["decision"]["sha256"] == digest(capsule / "launch-decision.json"),
        "Digest terminal proof crossed its proposal or launch decision");
  const auto spec = load(capsule / "proposal.json");
  auto candidate = member["declaration"];
  candidate.removeMember("job");
  candidate.removeMember("form");
  candidate.removeMember("family");
  const auto fingerprint = digest_scope(candidate,spec,decision);
  check(std::count(spec["candidates"].begin(),spec["candidates"].end(),candidate) == 1 &&
        fingerprint == load(evidence / "scope.json") &&
        fingerprint["runtime_sha256"] == review["capsule"]["runtime/" +
            Path(spec["runtime_member"].asString()).filename().string()] &&
        candidate["adapter_sha256"] == digest(evidence / "adapter.hpp") &&
        member["task"]["call"] == candidate["call"],
        "Digest adapter identity, runtime or bounded scope changed");
  const auto direct = load(evidence / "standalone.json");
  check(direct["algorithm"] == candidate["algorithm"] && direct["passed"] == candidate["known_test_cases"] &&
        direct["runtime_sha256"] == fingerprint["runtime_sha256"] && direct["oversize_refused"] == true,
        "Standalone evidence did not verify the selected digest and bounds");
  unsigned matched = 0;
  for (const auto &row : proof["rows"])
    if (row["algorithm"] == candidate["algorithm"]) {
      check(row["checkpoint"]["sha256"] == digest(evidence / "terminal-checkpoint.json") &&
            row["result"]["sha256"] == digest(evidence / "standalone.json"),
            "Terminal result crossed the approved algorithm");
      ++matched;
    }
  const auto integration = load(evidence / "integration.json");
  const auto programs = load(evidence / "tested-programs.json");
  const auto &actual = integration["arms"]["staged"];
  const auto cases = load(evidence / "cases.json");
  check(matched == 1 && actual["runtime_sha256"] == fingerprint["runtime_sha256"] &&
        programs["ordinary"] == actual["binary_sha256"] &&
        programs["source_sha256"] == digest(evidence / "main.cpp") &&
        programs["component_sha256"] == digest(evidence / "component.hpp") &&
        programs["runtime_resolution_sha256"] == digest(evidence / "resolved-runtime.txt") &&
        cases.size() == 7 && actual["observations"].size() == cases.size(),
        "Missing exact emitted digest evidence");
  for (Json::ArrayIndex i = 0; i < cases.size(); ++i)
    check(actual["observations"][i] == (cases[i]["reject"].asBool() ?
        object({{"exit",1},{"destination_preserved",true}}) : cases[i]["json"]),
        "Digest catalog oracle differs from emitted observations");
}

J select_qualified_record_digest(const Path &package, const std::string &pin,
                                 const std::string &algorithm, unsigned admitted_bound) {
  verify(package,pin);
  const auto manifest = load(package / "manifest.json");
  const auto review = manifest["interfaces"]["scoped_family_stage"]["digest_scopes"];
  const auto members = review.isNull() ? array() : load(project_file(package,review.asString()))["members"];
  auto selected = array();
  for (const auto &entry : members) {
    const auto scope = load(project_file(package,entry["scope"].asString()));
    if (scope["algorithm"] != algorithm || admitted_bound > scope["input"]["max_bytes_per_record"].asUInt())
      continue;
    const auto &identity = entry["binding"];
    Database index(package / "contracts.sqlite",true);
    const auto hits = index.query(
        "SELECT p.provider,p.contract_hash,p.level,v.input,v.output FROM provider p "
        "JOIN port v ON v.provider=p.provider WHERE p.capability=? AND p.provider=? AND p.contract_hash=?",
        {entry["capability"].asString(),identity["key"]["component_id"].asString(),entry["contract_sha256"].asString()});
    check(hits == std::vector<Strings>{Strings{identity["key"]["component_id"].asString(),entry["contract_sha256"].asString(),
                               "ordinary-emission-tested",identity["key"]["from"].asString(),
                               identity["key"]["to"].asString()}},"Digest scope differs from the qualified lookup");
    auto binding = identity;
    binding["contract_sha256"] = entry["contract_sha256"];
    binding["qualification"] = "ordinary-emission-tested";
    selected.append(object({{"binding",binding},{"scope",scope},{"scope_sha256",entry["scope_sha256"]},
        {"capsule","evidence/family-batch/digest-capsule"}}));
  }
  check(selected.size() <= 1,"More than one qualified digest matched the requested algorithm");
  return object({{"schema","unllm.bounded-record-digest-lookup/1"},{"manifest_sha256",pin},
      {"algorithm",algorithm},{"admitted_max_bytes_per_record",admitted_bound},{"matches",selected}});
}

J qualify_ordinary_digest_batch(const Path &decision_path, const std::string &pin) {
  const auto started = std::chrono::steady_clock::now();
  const auto decision = load(checked_ref(object({{"path",decision_path.string()},{"sha256",pin}})));
  check_decision(decision,pin);
  const auto terminal_path = checked_ref(decision["evidence"]);
  const auto terminal = load(terminal_path);
  const auto proposal = checked_ref(terminal["proposal"]);
  const auto proposal_pin = terminal["proposal"]["sha256"].asString();
  const auto spec = read_proposal(proposal,proposal_pin);
  check(decision["baseline"] == spec["baseline"] &&
        terminal["schema"] == "unllm.evaluator-digest-standalone-readback/1",
        "Ordinary qualification crossed the original parent");
  const Path queue = terminal["queue"].asString(), parent = spec["baseline"]["path"].asString();
  const auto parent_pin = spec["baseline"]["sha256"].asString();
  check(queue == runs / ("v5-family-" + proposal_pin) / "scored","Unexpected digest terminal queue");
  const auto queue_batch = load(queue / "batch.json");
  const auto ledger = verified_terminal_family_ledger(queue,queue_batch);
  check(queue_batch["dispatch_schema"] == digest_dispatch_schema &&
        queue_batch["proposal_sha256"] == proposal_pin && queue_batch["parent_sha256"] == parent_pin &&
        queue_batch["release_sha256"] == terminal["decision"]["sha256"],
        "Digest terminal queue crossed its proposal or grant");
  const auto approval = checked_ref(terminal["decision"]);
  const auto status = load(checked_ref(terminal["status"]));
  check(status["outcomes"]["digest_standalone_verified"].asUInt() == terminal["rows"].size(),
        "Terminal status disagrees with approved digest rows");
  const auto references = load(proposal.parent_path() / "references.json");
  const auto &comparison = references["comparison"];
  verify(parent,parent_pin);
  const auto detached = project_file(runs,comparison["detached_review"]["path"].asString());
  check(comparison["live_manifest_sha256"] == parent_pin &&
        digest(parent / "contracts.json") == comparison["live_contracts_sha256"].asString() &&
        digest(detached) == comparison["detached_review"]["sha256"].asString(),
        "Digest overlap inventory changed");
  const auto parent_raw = load(parent / "bundle/providers/contracts.json");
  const auto detached_inventory = load(detached);

  const auto work = fresh_run("v5-ordinary-record-digests");
  check_queue_space(work,queue_batch["limits"]);
  const auto capsule = work / "digest-capsule";
  for (const auto &name : spec["files"].getMemberNames())
    save(capsule / name,bytes(project_file(proposal.parent_path(),name)));
  save(capsule / "proposal.json",bytes(proposal));
  save(capsule / "launch-decision.json",bytes(approval));
  save(capsule / "ordinary-decision.json",bytes(decision_path));
  save(capsule / "standalone-return.json",bytes(terminal_path));
  const auto license = bytes(capsule / "notice");
  const auto metadata = bytes(capsule / "package-info");
  const std::regex version(R"((^|\n)pkgver = ([^\n]+)\n)");
  std::smatch found;
  check(std::regex_search(metadata,found,version) && license.find("Apache License") != license.npos,
        "Digest preparation lacks package version or license bytes");
  const auto &signed_source = spec["signed_source"];
  const auto source = object({{"id",signed_source["source_id"]},{"version",found[2].str()},
      {"sha256",signed_source["package"]["sha256"]},{"signer",signed_source["signer"]},{"license","Apache-2.0"}});
  const auto freeze = object({{"schema",family_batch_schema},{"parent_sha256",parent_pin},
      {"packages",array({source})},{"digest_ordinary",object({{"capsule",tree_hashes(capsule)},
          {"terminal_ledger",ledger},{"approval_sha256",pin}})}});

  auto jobs = object(), overlap = array();
  for (const auto &algorithm : decision["algorithms"]) {
    const auto name = algorithm.asString(), job = "family-digest-" + name;
    const auto original = std::find_if(spec["candidates"].begin(),spec["candidates"].end(),
        [&](const J &value){return value["algorithm"] == algorithm;});
    check(original != spec["candidates"].end() && ledger["checkpoints"][job]["attempts"].asUInt() == 1,
          "No committed single-attempt digest candidate for " + name);
    const auto scope = digest_scope(*original,spec,decision);
    const auto terminal_row = std::find_if(terminal["rows"].begin(),terminal["rows"].end(),
        [&](const J &entry){return entry["algorithm"] == algorithm;});
    check(terminal_row != terminal["rows"].end(),"No authorized terminal result for " + name);
    const auto checkpoint = checked_ref((*terminal_row)["checkpoint"]);
    const auto standalone = checked_ref((*terminal_row)["result"]);
    const auto actual = load(standalone);
    check(checkpoint == queue / job / "checkpoint.json" && standalone == queue / job / "result.json" &&
          (*terminal_row)["checkpoint"]["sha256"] == ledger["checkpoints"][job]["sha256"] &&
          actual["disposition"] == "standalone-verified" && actual["algorithm"] == algorithm &&
          actual["passed"] == (*original)["known_test_cases"] &&
          actual["reference_plan_sha256"] == (*original)["reference_plan_sha256"] &&
          actual["runtime_sha256"] == scope["runtime_sha256"] && actual["oversize_refused"] == true,
          "Standalone qualification did not join the selected digest");
    (void)cases_for(capsule,*original);
    const auto effect = "digest_" + name + "_records";
    const std::regex algorithm_name("(^|[^[:alnum:]])sha[-_ ]?" + name.substr(3) +
                                    "($|[^[:alnum:]])",std::regex::icase);
    const bool live_match = names_algorithm(parent_raw,algorithm_name),
               detached_match = names_algorithm(detached_inventory,algorithm_name);
    overlap.append(object({{"algorithm",algorithm},{"live_algorithm_mentions",live_match},
        {"detached_algorithm_mentions",detached_match},{"distinct_credit",0},
        {"reason",live_match || detached_match ? "Possible semantic overlap requires review" :
            "No named overlap in the checked inventories. Independent transfer is still pending."}}));
    check(!parent_raw["outcomes"].isMember(effect),"Digest outcome already exists in the parent");
    const auto out = work / job;
    const auto header = bytes(capsule / (*original)["adapter"].asString());
    const auto description = "For each ordered byte record of at most 4096 bytes, return the " + name +
        " digest in lowercase hexadecimal, in input order.";
    const auto profile = object({{"id",effect},{"description",description},{"output","strings"},{"category","algorithms"}});
    const auto task = object({{"id",effect},{"meaning",description},{"from","strings"},{"to","strings"},
        {"call",(*original)["call"]},{"packages",array()},{"args",object()}});
    const auto origin = object({{"source_id",source["id"]},{"archive_sha256",source["sha256"]},
        {"revision",source["version"]},{"declaration_sha256",(*original)["declaration_sha256"]},
        {"implementation_sha256",(*original)["adapter_sha256"]}});
    auto declaration = *original;
    declaration["job"] = job;
    declaration["form"] = digest_ordinary_form;
    declaration["family"] = "documented-digest";
    jobs[job] = declaration;
    write(out / "scope.json",scope);
    write(out / "provenance.json",origin);
    save(out / "adapter.hpp",header);
    save(out / "standalone.json",bytes(standalone));
    save(out / "terminal-checkpoint.json",bytes(checkpoint));
    save(out / "client.cpp",bytes(queue / job / "client.cpp"));
    save(out / "notices/LICENSE.txt",license);
    write(out / "inference.json",object({{"source_declaration_sha256",(*original)["declaration_sha256"]},
        {"reference_plan_sha256",(*original)["reference_plan_sha256"]},{"scope",scope}}));
    const auto cases = emitted_cases(*original,references);
    write(out / "cases.json",cases);
    const auto integration = ordinary_emission(out,parent / "bundle",capsule,spec,task,origin,cases,header);
    write(out / "integration.json",integration);
    write(out / "tested-programs.json",object({{"ordinary",integration["arms"]["staged"]["binary_sha256"]},
        {"source_sha256",digest(out / "main.cpp")},{"component_sha256",digest(out / "component.hpp")},
        {"runtime_resolution_sha256",digest(out / "resolved-runtime.txt")}}));
    write(out / "result.json",object({{"disposition","ordinary-qualified"},{"capability",effect},
        {"source",source},{"declaration",declaration},{"profile",profile},{"task",task}}));
  }

  const auto out = work / "reviewed";
  fs::create_directory(out);
  stage_family_batch(object({{"parent",parent.string()},{"parent_sha256",parent_pin},{"freeze",freeze},
      {"freeze_sha256",sha(dump(freeze))},{"development_controls",false},{"candidates",jobs}}),work,out);
  const auto package = out / "package";
  const auto manifest_pin = digest(package / "manifest.json");
  const auto result = load(out / "result.json");
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now()-started).count();
  const auto report = object({{"schema","unllm.ordinary-digest-return/1"},
      {"baseline",spec["baseline"]},{"package",object({{"path",package.string()},{"sha256",manifest_pin}})},
      {"decision",object({{"path",decision_path.string()},{"sha256",pin}})},
      {"standalone_proof",decision["evidence"]},{"staging",result},
      {"projection_readback",object({{"path",(out / "projection-readback.json").string()},
                                    {"sha256",digest(out / "projection-readback.json")}})},
      {"overlap_review",overlap},{"standalone_passes_reused",terminal["rows"].size()},
      {"ordinary_qualified",result["members"].size()},{"locally_staged",result["members"].size()},
      {"new_distinct_capabilities_credited",0},{"candidate_attempts",0},{"wall_ms",Json::Int64(elapsed)},
      {"production_activation",false}});
  write(out / "return.json",report);
  run({"sync","-f",out / "return.json"});
  return report;
}
} // namespace v5
