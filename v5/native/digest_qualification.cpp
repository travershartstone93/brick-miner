#include "digest_qualification.hpp"
#include "bundle.hpp"
#include <algorithm>
#include <regex>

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
} // namespace v5
