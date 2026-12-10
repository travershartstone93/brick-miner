#include "bulk_qualification.hpp"
#include "boxed_qualification.hpp"
#include "json_program.hpp"
#include "native_file_program.hpp"
#include "bundle.hpp"
#include "database.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QByteArray>
#include <QTemporaryDir>
#include <algorithm>
#include <fstream>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr auto adapter = "fixtures/bulk-api-adapter.hpp";
constexpr auto probe = "fixtures/bulk-reference-probe.cpp";
constexpr auto compiler = "/usr/bin/g++-15";
constexpr auto unit = 1024 * 1024;

J file_ref(const Path &file) {
  return object({{"path",file.string()},{"sha256",digest(file)}});
}

J approval(const Path &file,const std::string &pin) {
  const auto registry = family_launch_registry();
  const auto &grant = registry["approvals"][pin];
  const auto input = object({{"path",file.string()},{"sha256",pin}});
  const auto spec = load(pinned_projection_input(input));
  const bool campaign = spec.isMember("source_campaign");
  check(campaign ? spec["schema"] == corpus_plan_schema :
        grant["kind"] == "scored-corpus-batch" &&
            (spec["schema"] == "unllm.evaluator-bounded-corpus-batch/1" || spec["schema"]==corpus_plan_schema),
        "No exact bulk execution authority");
  const auto decision = campaign ? source_campaign_decision(input,spec["source_campaign"]) :
      object({{"path",(file.parent_path() / "launch-decision.txt").string()},{"sha256",grant["decision_sha256"]}});
  check(!decision.isNull(),"No exact source campaign execution authority");
  const auto review = load(pinned_projection_input(decision));
  check(review["decision"] == "approved" && review["proposal"] == input &&
        review["kind"] == (campaign ? J("scored-source-campaign") : grant["kind"]) &&
        spec["acceptance"]["production_activation"] == false,"Bulk decision crossed its frozen proposal");
  if (spec["schema"]==corpus_plan_schema)
    check(review["worker_sha256"]==digest("/proc/self/exe") &&
          review["preflight_sha256"].isString() && review["preflight_sha256"].asString().size()==64,
          "Corpus execution decision crossed the worker or preflight");
  const auto &limits = spec["limits"];
  check(limits["max_attempted_candidates"].isUInt() && limits["max_attempted_candidates"].asUInt() <= 2500 &&
        limits["wall_seconds"].isUInt() && limits["wall_seconds"].asUInt() <= 43200 &&
        limits["cpu_seconds_per_process"].isUInt() && limits["cpu_seconds_per_process"].asUInt() <= 30 &&
        limits["worker_processes_max"].isUInt() && limits["worker_processes_max"].asUInt() <= 2 &&
        limits["memory_mib_per_worker"].isUInt() && limits["memory_mib_per_worker"].asUInt() <= 1024 &&
        limits["scratch_mib_total"].isUInt() && limits["scratch_mib_total"].asUInt() <= 8192 &&
        limits["retain_free_mib"].isUInt() && limits["retain_free_mib"].asUInt() >= 8192 &&
        limits["max_attempts_per_candidate"] == 1 && limits["network_bytes"] == 0,"Bulk limits crossed the approved envelope");
  return object({{"decision",decision},{"proposal",input},{"spec",spec}});
}

J read_catalog(const J &ref) {
  const Path path = ref["path"].asString();
  check_corpus(path);
  const auto manifest = load(path / "manifest.json");
  check(digest(path / "manifest.json") == ref["sha256"].asString() &&
        digest(path / "bundle/providers/contracts.json") == manifest["files"]["bundle/providers/contracts.json"].asString(),
        "Bulk comparison catalog differs from the pinned raw inventory");
  return load(path / "bundle/providers/contracts.json")["providers"];
}

std::string identifier(std::string value) {
  std::replace(value.begin(),value.end(),'-','_');
  return value;
}

J profile(const std::string &pkg,const J &row) {
  const auto name = row["symbol"].asString(), signature = row["signature"].asString();
  if (row["kind"] != "Function" || row["disposition"] != "pending_eligibility" ||
      row["language_linkage"] != "C" || !row["external_linkage"].asBool())
    return {};
  if (pkg == "libunistring" && name.starts_with("uc_is_property_") &&
      std::regex_match(signature,std::regex(R"((bool|_Bool) \((ucs4_t|uint32_t|unsigned int)\)( noexcept)?)")))
    return object({{"id","unicode-binary"},{"meaning",name.substr(15)},{"library","/usr/lib/libunistring.so.5"},
        {"member","usr/lib/libunistring.so.5.2.1"},{"from","application/json"}});
  if (pkg == "libdeflate" && std::regex_match(name,std::regex("libdeflate_(crc32|adler32)")) &&
      std::regex_match(signature,std::regex(R"((uint32_t|unsigned int) \((uint32_t|unsigned int), const void \*, size_t\)( noexcept)?)")))
    return object({{"id","checksum"},{"meaning",name.substr(11)},{"library","/usr/lib/libdeflate.so.0"},
        {"member","usr/lib/libdeflate.so.0"},{"from","application/octet-stream"}});
  return {};
}

std::string signed_member_sha(const J &archive,const std::string &member) {
  const Path local = archive["path"].asString();
  check(local.parent_path() == "/var/cache/pacman/pkg" && digest(local) == archive["sha256"].asString(),
        "Bulk native dependency archive differs");
  const auto result = run({"/usr/bin/bash","-c","set -o pipefail; bsdtar -xOf \"$1\" \"$2\" | sha256sum","bulk",
                          local,member},{.seconds=30,.max_output_bytes=200});
  return result.substr(0,64);
}

void pin_signed_declarations(J &candidates) {
  std::map<std::string,std::map<std::string,std::string>> headers;
  for (const auto &job : candidates.getMemberNames()) {
    auto &candidate=candidates[job];
    const auto &decl=candidate["declaration"], &source=candidate["source"];
    const auto& archive=source["archive"];
    const auto package=candidate["family"].asString(), member=decl["member"].asString();
    auto &package_headers=headers[package];
    if (!package_headers.contains(member)) {
      check(member.starts_with("usr/include/") && member.find("..") == member.npos &&
            digest(archive["path"].asString()) == archive["sha256"].asString(),"Bulk header crossed a signed input");
      package_headers[member]=packaged_evidence_members(archive["path"].asString(),{member}).at(member);
    }
    const auto &text=package_headers.at(member);
    const auto symbol=decl["symbol"].asString();
    check(sha(text) == decl["member_sha256"].asString() &&
          std::regex_match(symbol,std::regex("[A-Za-z_][A-Za-z0-9_]*")), "Bulk signed declaration hash differs");
    std::istringstream lines(text);
    std::string line,at;
    for (unsigned n=1; n<=decl["line"].asUInt() && std::getline(lines,line); ++n)
      if (n+1 >= decl["line"].asUInt())
        at+=line+"\n";
    if (std::getline(lines,line))
      at+=line;
    check(at.find(symbol+"(") != at.npos || at.find(symbol+" (") != at.npos,
          "Bulk scan location does not match the signed callable: " + symbol);
    if (candidate["profile"]["id"] == "unicode-binary") {
      const auto shape = "extern[ \\t]+bool[ \\t]+" + symbol + R"([ \t]*\([ \t]*ucs4_t[ \t]+[A-Za-z_0-9]+[ \t]*\))";
      check(at.find("_UC_ATTRIBUTE_CONST") != at.npos && std::regex_search(at,std::regex(shape)),
            "Signed unary Unicode declaration lacks its exact const-call ABI");
    } else {
      const auto shape = symbol + R"([ \t]*\(uint32_t [a-z]+, const void \*[a-z]+, size_t [a-z]+\))";
      check(std::regex_search(at,std::regex(shape)),"Signed checksum declaration lacks its exact ABI");
    }
    candidate["declaration_excerpt"]=at;
  }
}

J native_environment(const J &sources,const J &profiles) {
  auto runtime = object();
  for (const auto &pkg : profiles.getMemberNames()) {
    const auto &profile = profiles[pkg];
    const auto path = profile["library"].asString();
    check(digest(path) == signed_member_sha(sources[pkg]["archive"],profile["member"].asString()),
          "Installed bulk provider differs from its signed member: " + pkg);
    runtime[pkg] = file_ref(path);
  }
  if (profiles.isMember("libunistring")) {
    for (const auto *name : {"libicuuc.so.78.3","libicudata.so.78.3"}) {
      const Path path = Path("/usr/lib") / name;
      check(digest(path) == signed_member_sha(sources["icu"]["archive"],"usr/lib/" + std::string(name)),
            "Independent Unicode data runtime differs from its signed package");
      runtime[name] = file_ref(path);
    }
    for (const auto *name : {"libicuuc","libicudata"}) {
      const auto path = Path("/usr/lib") / (std::string(name) + ".so.78");
      check(digest(path) == runtime[std::string(name)+".so.78.3"]["sha256"].asString(),
            "The Unicode reference loader alias differs from the verified archive member");
      runtime[path.string()]=file_ref(path);
    }
  }
  for (const auto *path : {"/usr/lib/libQt6Core.so.6","/usr/lib/libc.so.6","/usr/lib/libm.so.6",
                         "/usr/lib/libstdc++.so.6","/usr/lib/libgcc_s.so.1","/usr/lib/ld-linux-x86-64.so.2"})
    runtime[path] = file_ref(path);
  return runtime;
}

J archived_inventory(const Path &file,const std::string &pin,const J &authority) {
  check_corpus(file);
  const auto manifest=load(pinned_projection_input(object({{"path",file.string()},{"sha256",pin}})));
  const auto &config=manifest["inputs"], &totals=manifest["stage_counts"];
  check(manifest["schema"] == "unllm.bulk-declaration-inventory/1" && manifest["state"] == "complete" &&
        config["batch"] == authority["proposal"] && config["decision"] == authority["decision"] &&
        config["catalogs"][0u]["catalog"] == authority["spec"]["qualification_baseline"] &&
        config["catalogs"][1u]["catalog"] == authority["spec"]["comparison_catalogs"][0u] &&
        totals["signed_headers"] == 863 && totals["packages_admitted"] == 26 &&
        totals["candidate_attempts"] == 0 && totals["model_calls"] == 0,
        "Terminal inventory crossed the approved cohort or discovery boundary");
  auto sources=object(), counts=object();
  const auto &approved=authority["spec"]["sources"];
  check(manifest["sources"].size() == approved.size(),"Bulk discovery omitted a source");
  for (Json::ArrayIndex i=0; i<approved.size(); ++i) {
    const auto &source=manifest["sources"][i]["source"];
    check(source == approved[i],"Terminal discovery changed an immutable signed source");
    sources[source["package"].asString()]=source;
  }
  const auto read=[&](const char *name) {
    return pinned_projection_input(object({{"path",(file.parent_path() / name).string()},
        {"sha256",manifest["outputs"][name]}}),128*unit);
  };
  std::map<std::pair<std::string,std::string>,std::string> headers;
  const auto header_file=read("headers.jsonl");
  std::ifstream input(header_file);
  for (std::string line; std::getline(input,line);) {
    const auto row=parse(line);
    const auto pkg=row["package"].asString(), member=row["member"].asString(), state=row["disposition"].asString();
    check(sources.isMember(pkg) && row["sha256"].isString() && !state.empty() && state != "pending" &&
          headers.emplace(std::make_pair(pkg,member),row["sha256"].asString()).second,"Unapproved or repeated signed header row");
    counts[pkg][state]=counts[pkg][state].asUInt()+1;
    counts[pkg]["total"]=counts[pkg]["total"].asUInt()+1;
  }
  check(input.eof() && headers.size() == 863,"Incomplete signed header readback");
  for (const auto &name : sources.getMemberNames())
    check(counts[name]["total"].asUInt() == sources[name]["public_header_count"].asUInt(),"Bulk header count differs from batch approval");
  const auto declarations=read("declarations.jsonl");
  std::ifstream records(declarations);
  auto rows=array();
  std::set<std::string> seen,candidates;
  for (std::string line; std::getline(records,line);) {
    auto row=parse(line);
    const auto pkg=row["package"].asString(), member=row["member"].asString(), id=row["site_id"].asString();
    const auto found=headers.find({pkg,member});
    check(found != headers.end() && row["header_sha256"] == found->second &&
          row["archive_sha256"] == sources[pkg]["archive"]["sha256"] && seen.insert(id).second,
          "Bulk declaration crossed a signed header or repeated its site");
    const auto stable=object({{"archive_sha256",row["archive_sha256"]},{"member",row["member"]},{"line",row["line"]},
        {"column",row["column"]},{"symbol",row["symbol"]},{"kind",row["kind"]},{"signature",row["signature"]}});
    check(id == compact_hash(stable),"Bulk declaration site identity differs");
    if (row["candidate_id"].isString())
      candidates.insert(row["candidate_id"].asString());
    row["source"]=pkg;
    row["member_sha256"]=row["header_sha256"];
    rows.append(row);
  }
  check(records.eof() && rows.size() == totals["declaration_sites"].asUInt64() &&
        candidates.size() == totals["candidate_identities"].asUInt64() &&
        digest(declarations) == manifest["outputs"]["declarations.jsonl"].asString() &&
        digest(header_file) == manifest["outputs"]["headers.jsonl"].asString(),"Bulk declaration counts or payload pins changed");
  return object({{"rows",rows},{"sources",sources},{"headers",counts},{"discovery_counts",totals}});
}

J register_member(const J &candidate) {
  if (candidate["profile"]["id"]==native_file_profile)
    return native_file_task(candidate);
  auto task=object({{"id",candidate["operation"]},
      {"call","brick_miner::" + candidate.get("wrapper",candidate["operation"]).asString()},
      {"from","in:" + candidate["profile"]["from"].asString()},{"to","out:application/json"},
      {"meaning",candidate["description"]},{"packages",array({"Qt6Core"})}});
  if (candidate["profile"]["id"]==corpus_program_profile || candidate["profile"]["id"]==boxed_profile ||
      candidate["profile"]["id"]==json_program_profile)
    task["origin"]="mined_application";
  return task;
}

std::string candidate_header(const J &candidate,const J &runtime) {
  const auto &profile = candidate["profile"];
  const auto unicode = profile["id"] == "unicode-binary";
  const auto symbol = candidate["declaration"]["symbol"].asString();
  const auto method = unicode ? "unicode_property" : "checksum";
  const auto extra = unicode ? "" : profile["meaning"] == "crc32" ? ",0" : ",1";
  return bytes(v5_root() / adapter) + "\nnamespace brick_miner {\ninline void " +
      candidate["operation"].asString() + "(const char *input,const char *output) {\n  bulk::" + method +
      "(input,output,\"" + runtime["path"].asString() + "\",\"" + runtime["sha256"].asString() +
      "\",\"" + symbol + "\"" + extra + ");\n}\n}\n";
}

J complete(const Path &bundle,const J &goal,const Path &out) {
  const auto result = plan(bundle,goal,out);
  check(result["clarifications"].empty() && result["interpretation_errors"].empty(),"Bulk ordinary request refused before planning");
  auto passed = array();
  for (const auto &p : result["providers"])
    if (p["status"] == "complete" && p["uncovered"].empty())
      passed.append(p);
  return passed;
}

J oracle(const J &candidate,const J &runtime,const Path &out) {
  const auto &profile = candidate["profile"];
  const auto executable = probe_program(out / "standalone");
  save(out / "reference-probe.cpp",bytes(v5_root() / probe));
  save(out / "bulk-adapter.hpp",bytes(v5_root() / adapter));
  Strings command{compiler,"-std=c++20","-O2","-fPIC",out / "reference-probe.cpp","-o",executable};
  append(command,flags({"Qt6Core","icu-uc"}));
  run(command,{.seconds=20,.max_output_bytes=65536});
  auto resolve=sandbox(executable);
  resolve.pop_back();
  append(resolve,{"/usr/lib/ld-linux-x86-64.so.2","--list","/probe"});
  const auto loaded=run(resolve,{.seconds=5,.max_output_bytes=65536});
  save(out / "standalone-runtime.txt",loaded);
  if (profile["id"] == "unicode-binary")
    for (const auto *version : {"libicuuc.so.78","libicudata.so.78"})
      check(loaded.find(std::string(version) + " => /usr/lib/" + version + " ") != loaded.npos,
            "Unicode independent reference resolved a different runtime");
  auto args = sandbox(executable);
  append(args,{profile["id"].asString(),profile["meaning"].asString(),runtime["path"].asString(),
      runtime["sha256"].asString(),candidate["declaration"]["symbol"].asString()});
  write(out / "probe-start.json",object({{"profile",profile["id"]},{"executable_sha256",digest(executable)}}));
  const auto result=execute(args,{.seconds=12,.max_output_bytes=65536});
  save(out / "standalone.stdout",result.out);
  save(out / "standalone.stderr",result.err);
  auto observations=array();
  auto disposition = object({{"exit",result.status},{"program_sha256",digest(executable)},
                             {"candidate_executed",result.status == 0 || result.status == 4}});
  if (result.status != 0)
    return disposition;
  std::istringstream output(result.out);
  if (profile["id"] == "unicode-binary") {
    std::string property,fingerprint; unsigned yes,no,errors;
    check(bool(output >> property >> yes >> no >> errors >> fingerprint) && yes && no &&
          yes+no == 1112064 && errors == 0 && fingerprint.size() == 64,"Invalid independent Unicode fingerprint");
    disposition["canonical_property"] = property;
    disposition["behavior_sha256"] = fingerprint;
    disposition["scalars"] = yes+no;
    std::uint32_t scalar{};
    unsigned expected{};
    while (output >> scalar >> expected)
      observations.append(object({{"bytes",std::to_string(scalar)},{"expected",expected == 1}}));
    check(observations.size() >= 2 && observations[0u]["bytes"] == "0","Missing discriminatory Unicode examples");
    observations.append(object({{"bytes","-0"},{"expected",observations[0u]["expected"]}}));
    observations.append(object({{"bytes","55296"},{"refuse",true}}));
    observations.append(object({{"bytes","01"},{"refuse",true}}));
  } else {
    for (const auto &bytes : {std::string{},std::string("123456789"),std::string("\0\xff\rX",4),std::string(4096,'a')}) {
      std::uint32_t answer;
      check(bool(output >> answer),"Missing independent checksum observation");
      observations.append(object({{"bytes_hex",QByteArray::fromStdString(bytes).toHex().toStdString()},{"expected",answer}}));
    }
    disposition["behavior_sha256"] = sha(dump(observations));
    observations.append(object({{"bytes",std::string(4097,'a')},{"refuse",true}}));
  }
  disposition["cases"] = observations;
  return disposition;
}

J exercise_cases(const Path &executable,const J &cases,const Path &work,bool diagnostic,const Path &native_module={},
                 const Path &boxed_runtime={},const Path &json_runtime={},const std::string &json_service={},
                 const J &file_service={}) {
  auto observed=array();
  unsigned n=0;
  for (const auto &test : cases) {
    const auto data=work / std::to_string(n++);
    const auto raw=test.isMember("bytes_hex") ? QByteArray::fromHex(QByteArray::fromStdString(
        test["bytes_hex"].asString())).toStdString() : test["bytes"].asString();
    save(data / "input",raw);
    const bool refuse=test["refuse"].asBool();
    const bool prior=refuse && test.get("existing_destination",true).asBool();
    if (prior)
      save(data / "output","prior");
    auto args=sandbox(executable,data);
    if (!native_module.empty())
      args.insert(args.end()-1,{"--ro-bind",native_module,native_module});
    if (!boxed_runtime.empty())
      args.insert(args.end()-1,{"--ro-bind",boxed_runtime,boxed_mount,"--setenv","HOME","/tmp",
                               "--setenv","GSETTINGS_BACKEND","memory"});
    if (!json_runtime.empty())
      for (const auto *asset : {"file-part.so","libjq.so.1"})
        args.insert(args.end()-1,{"--ro-bind",json_runtime/asset,Path(json_program_mount)/json_service/asset});
    if (!file_service.isNull()) {
      bind_native_file(args,file_service);
      const auto &limit=file_service["profile"]["output_file_limit_bytes"];
      if (!limit.isNull()) {
        check(limit.isUInt() && limit.asUInt()>0 && limit.asUInt()<=4*1024*1024,
              "Native file output cap exceeds its sandbox");
        const auto size=std::to_string(limit.asUInt());
        args.insert(args.end()-1,{"/usr/bin/prlimit","--fsize="+size+":"+size,"--"});
      }
    }
    append(args,{"input","output"});
    const auto result=execute(args,{.seconds=boxed_runtime.empty() ? 4 : 12,.probe_limits=true,.max_output_bytes=65536});
    const auto observed_value=refuse || !fs::exists(data / "output") ? J() : load(data / "output");
    const auto output_type=fs::symlink_status(data / "output").type();
    const bool preserved=refuse && (prior ? output_type==fs::file_type::regular && bytes(data / "output")=="prior" :
                                            output_type==fs::file_type::not_found);
    auto witness=object({{"input_sha256",sha(raw)},{"exit",result.status},{"value",observed_value},
                          {"destination_preserved",preserved}});
    const bool native=test.isMember("native_comparators");
    const bool boxed=test["boxed_comparator"].asBool();
    const bool json=test["json_program_comparator"].asBool();
    const auto differences=native ? native_mismatches(test,observed_value) :
        boxed ? boxed_mismatches(test["expected"],observed_value) : array();
    if (native) {
      witness["native_cases"]=test["expected"].size();
      witness["native_mismatches"]=differences;
    }
    if (boxed) witness["boxed_mismatches"]=differences;
    if (diagnostic)
      witness["diagnostic"] = result.err;
    observed.append(witness);
    const bool same = native || boxed ? differences.empty() : json ? json_program_equal(observed_value,test["expected"]) :
        dump(observed_value)==dump(test["expected"]);
    if (diagnostic || ((native || boxed || json || !file_service.isNull()) && !same))
      write(work / "observations.json",observed);
    const auto refusal_message=test["refusal_reason"].asString()+"\n";
    const bool diagnostic_matches=!file_service.isNull() ? result.err.ends_with(refusal_message) :
                                                            result.err==refusal_message;
    check(bytes(data / "input") == raw &&
          (refuse ? result.status == 1 && preserved :
           result.status == 0 && same) &&
          (!diagnostic || !refuse || diagnostic_matches),
          "Bulk output or input preservation differs from independent observation at case " + std::to_string(n-1));
  }
  return observed;
}

J inspect_native_payload(const Path &executable,const J &runtimes,bool stdlib,bool gsl=false) {
  const auto elf=run({"/usr/bin/readelf","-h",executable},{.seconds=10,.max_output_bytes=8192});
  check(elf.find("ELF64")!=elf.npos && elf.find("X86-64")!=elf.npos,"Native payload uses a different ELF ABI");
  auto resolve=sandbox(executable);
  resolve.pop_back();
  append(resolve,{"/usr/lib/ld-linux-x86-64.so.2","--list","/probe"});
  const auto loaded=run(resolve,{.seconds=5,.max_output_bytes=65536});
  auto result=object();
  std::istringstream lines(loaded);
  for (std::string line;std::getline(lines,line);) {
    std::istringstream entry(line);
    std::string name,arrow,path;
    if (!(entry>>name>>arrow>>path) || arrow!="=>")
      continue;
    if (name!="libc.so.6" && name!="libm.so.6" &&
        !(stdlib && (name=="libstdc++.so.6" || name=="libgcc_s.so.1")))
      continue;
    const auto &pinned=runtimes[name];
    check(fs::canonical(path)==Path(pinned["path"].asString()) && pinned["sha256"]==digest(path),
          "Native payload resolved a different signed runtime");
    result[name]=pinned;
  }
  check(result.size()==(stdlib ? 4 : 2),"Native payload did not resolve the signed runtime closure");
  if (gsl) {
    const auto &loader=runtimes["ld-linux-x86-64.so.2"], &module=runtimes["libgsl.so.28"];
    const auto path=module["path"].asString();
    auto args=sandbox(executable);
    args.pop_back();
    append(args,{"--ro-bind",path,path,loader["path"].asString(),"--list",path});
    std::istringstream libs(run(args,{.seconds=5,.max_output_bytes=65536}));
    for (std::string line;std::getline(libs,line);) {
      std::istringstream entry(line);
      std::string name,arrow,resolved;
      if (!(entry>>name>>arrow>>resolved) || arrow!="=>") continue;
      const auto &pin=runtimes[name];
      check(pin.isObject() && fs::canonical(resolved)==Path(pin["path"].asString()) &&
            pin["sha256"]==digest(resolved),"GSL sandbox loader crossed a signed runtime");
      result[name]=pin;
    }
    result["ld-linux-x86-64.so.2"]=loader;
    result["libgsl.so.28"]=module;
    check(result.size()==9,"GSL sandbox runtime closure is incomplete");
  }
  return result;
}

J exercise(const J &candidate,const J &direct,const Path &parent,const Path &out,const std::string &header,
           const Path &compile_only_output = {},const J &runtimes = {}) {
  const auto id = candidate["operation"].asString();
  const auto task = register_member(candidate);
  const auto goal = spec_for(candidate["profile"]["from"].asString(),"application/json",
      object({{"outcome",id},{"parameters",object()},{"uncovered",array()}}));
  write(out / "goal.json",goal);
  const auto bundle=register_tasks(read_tree(parent / "bundle"),array({task}),{{id,header}},
       object({{id,candidate["declaration"]}}),out);
  const auto meta = parse(bundle.at("providers/contracts.json"));
  const auto row=select_binding(meta["providers"],id,"miner_"+id,task["from"].asString(),task["to"].asString());
  const auto draft=out / ".bundle";
  write_tree(draft,bundle);
  const auto run_dir=out / "ordinary";
  const auto plans=complete(draft,goal,run_dir);
  write_tree(draft,remove_binding(bundle,row));
  check(complete(draft,goal,out / "removed").empty() && plans.size() == 1 &&
        plans[0u]["plan"]["steps"].size() == 1 && plans[0u]["plan"]["steps"][0u]["provider"] == id,
        "Bulk candidate failed ordinary selection or exact removal");
  fs::remove_all(draft);
  const auto executable=compile_only_output.empty() ? probe_program(out / "ordinary-program") : compile_only_output;
  const bool native_file=candidate["profile"]["id"]==native_file_profile;
  build_emission(plans[0u],run_dir,executable,compiler,{},native_file ? native_file_link(candidate) : Strings{});
  const bool complex=candidate["profile"]["method"]=="complex";
  const bool stdlib=candidate["profile"]["id"]==stdlib_bulk_profile;
  const bool gsl=candidate["profile"]["id"]==gsl_bulk_profile;
  const auto payload=native_file ? native_file_dependencies(executable,candidate) :
      complex || stdlib || gsl ? inspect_native_payload(executable,runtimes,stdlib || gsl,gsl) : J{};
  const Path module=gsl ? runtimes["libgsl.so.28"]["path"].asString() : "";
  const Path boxed=candidate["profile"]["id"]==boxed_profile ? boxed_runtime_directory(runtimes["boxed-gnumeric"]) : Path{};
  const Path json=candidate["profile"]["id"]==json_program_profile ? json_program_runtime(candidate) : Path{};
  if (!boxed.empty())
    write(out/"ordinary-launch.json",object({{"program_sha256",digest(executable)},{"runtime",runtimes["boxed-gnumeric"]}}));
  const auto observed=exercise_cases(executable,direct["cases"],out / "case-data",false,module,boxed,json,
      candidate["materialization"]["file_service"]["sha256"].asString(),native_file ? candidate : J{});
  auto receipt=object({{"row",row},{"ordinary_complete",1},{"exact_removal_complete",0},{"observations",observed},
      {"header_sha256",sha(header)},{"program_sha256",digest(executable)}});
  if (!payload.isNull())
    receipt["linked_payload"]=payload;
  return receipt;
}

Path numeric_probe(const J &candidate,const std::string &header,const Path &out,const Path &compile_only_output = {}) {
  const bool native_file=candidate["profile"]["id"]==native_file_profile;
  const auto call=native_file ? std::string(native_file_call) :
      "brick_miner::" + candidate.get("wrapper",candidate["operation"]).asString();
  auto source = "#include \"adapter.hpp\"\n#include <iostream>\n"
      "int main(int argc,char **argv) {\n"
      "  if (argc != 3) return 2;\n"
      "  try { " + call + "(argv[1], argv[2]); }\n"
      "  catch (const std::exception &e) { std::cerr << e.what() << '\\n'; return 1; }\n}\n";
  save(out / "adapter.hpp",header);
  save(out / "direct.cpp",source);
  const auto executable=compile_only_output.empty() ? probe_program(out / "standalone") : compile_only_output;
  Strings command{compiler,"-std=c++17","-pedantic-errors","-O2","-fPIC",out / "direct.cpp","-o",executable};
  if (native_file)
    append(command,native_file_link(candidate));
  append(command,flags({"Qt6Core"}));
  run(command,{.seconds=20,.max_output_bytes=65536});
  return executable;
}

J numeric_observations(const J &candidate,const std::string &header,const Path &out,const J &runtimes) {
  const auto executable = numeric_probe(candidate,header,out);
  const bool complex=candidate["profile"]["method"]=="complex";
  const bool stdlib=candidate["profile"]["id"]==stdlib_bulk_profile;
  const bool gsl=candidate["profile"]["id"]==gsl_bulk_profile;
  const bool native_file=candidate["profile"]["id"]==native_file_profile;
  const auto payload=native_file ? native_file_dependencies(executable,candidate) :
      complex || stdlib || gsl ? inspect_native_payload(executable,runtimes,stdlib || gsl,gsl) : J{};
  write(out / "probe-start.json",object({{"profile",candidate["profile"]["id"]},{"executable_sha256",digest(executable)}}));
  const auto &cases = candidate["cases"];
  const Path module=gsl ? runtimes["libgsl.so.28"]["path"].asString() : "";
  const Path boxed=candidate["profile"]["id"]==boxed_profile ? boxed_runtime_directory(runtimes["boxed-gnumeric"]) : Path{};
  const Path json=candidate["profile"]["id"]==json_program_profile ? json_program_runtime(candidate) : Path{};
  const auto observed = exercise_cases(executable,cases,out / "direct-cases",true,module,boxed,json,
      candidate["materialization"]["file_service"]["sha256"].asString(),native_file ? candidate : J{});
  // Compare observed input, return and refusal behavior without identities or planned output roles.
  auto behavior = array();
  for (const auto &row : observed)
    behavior.append(object({{"input",row["input_sha256"]},{"result",row["value"]},{"exit",row["exit"]},
                           {"diagnostic",row["diagnostic"]}}));
  auto receipt=object({{"exit",0},{"program_sha256",digest(executable)},{"candidate_executed",true},
      {"behavior_sha256",sha(dump(behavior))},{"cases",cases},{"observations",observed}});
  if (!payload.isNull())
    receipt["linked_payload"]=payload;
  return receipt;
}
} // namespace

J source_campaign_decision(const J &plan,const J &campaign) {
  const auto request = load(pinned_projection_input(campaign,4*unit));
  check((request["schema"] == "unllm.source-campaign/1" || request["schema"] == "unllm.program-mining-request/1") &&
        request["execution_authority"] == "source_campaign" && request["production_activation"] == false,
        "Corpus plan crosses the opted-in source campaign");
  const auto directory = runs / ("v5-source-campaign-" + campaign["sha256"].asString());
  check(plan["path"] == (directory / "qualification-plan.json").string(),
        "Derived corpus plan is outside its source campaign");
  const auto preparation = load(directory / "preparation.json");
  const bool ordinary = preparation["schema"] == "unllm.source-campaign-preparation/1" &&
      preparation["campaign_sha256"] == campaign["sha256"] && preparation["derived_plan"] == plan;
  const bool offline = preparation["schema"] == "unllm.relational-offline-preparation/1" &&
      preparation["request"] == campaign && preparation["plan"] == plan;
  check((ordinary || offline) && preparation["candidate_attempts"] == 0 &&
        preparation["production_activation"] == false,"Derived plan crosses its source preparation");
  const auto registry = family_launch_registry();
  const auto &grant = registry["approvals"][campaign["sha256"].asString()];
  if (grant.isNull())
    return {};
  check(grant["kind"] == "scored-source-campaign","Wrong authority for source campaign execution");
  const auto decision = grant["decision"];
  const auto review = load(pinned_projection_input(decision));
  check(review["schema"] == "unllm.scored-source-campaign-decision/1" &&
        review["kind"] == grant["kind"] && review["decision"] == "approved" &&
        review["source_campaign"] == campaign && review["proposal"] == plan &&
        review["production_activation"] == false,"Campaign decision crossed its source request or derived plan");
  return decision;
}

J reviewed_bulk_discovery(const Path &discovery,const std::string &pin) {
  const auto manifest = load(pinned_projection_input(object({{"path",discovery.string()},{"sha256",pin}})));
  const auto &original = manifest["inputs"]["batch"];
  return archived_inventory(discovery,pin,approval(original["path"].asString(),original["sha256"].asString()));
}

J bulk_preflight(const Path &file,const std::string &pin,const Path &discovery,const std::string &discovery_pin) {
  const auto run=approval(file,pin);
  const auto &spec=run["spec"], &limits=spec["limits"], &parent=spec["qualification_baseline"];
  if (spec["schema"]==corpus_plan_schema) {
    check(file==discovery && pin==discovery_pin,"Corpus source plan must be the frozen discovery input");
    auto report=corpus_discovery_preflight(file,pin);
    const auto decision=load(pinned_projection_input(run["decision"]));
    check(decision["preflight_sha256"]==sha(dump(report)),"Corpus decision crossed prospectively derived eligibility");
    check(report["counts"]["eligible"].asUInt()>=spec["acceptance"]["minimum_distinct"].asUInt(),
          "Corpus source evidence falls below the authorized minimum");
    report["decision"]=run["decision"];
    return report;
  }
  const bool gsl = spec["profile_families"]==array({"gsl_finite_scalar_return","gsl_successful_result_val"});
  const bool native = gsl || (spec.isMember("reference_handoff") && spec.isMember("test_evidence_only"));
  const bool sequence = spec["profile_families"]==array({"bounded_owned_integer_sequence","stdlib_algorithm"});
  const bool stdlib = sequence || spec["profile_families"]==array({"stdlib_algorithm","stdlib_byte_sequence"});
  const bool mpfr = spec["profile_families"] == array({"bounded_mpfr_rounded_result"});
  if (native || mpfr || spec.isMember("preparation")) {
    auto report = gsl ? gsl_dispatch_preflight(run,discovery,discovery_pin) :
                  sequence ? stdlib_sequence_preflight(run,discovery,discovery_pin) :
                  stdlib ? stdlib_dispatch_preflight(run,discovery,discovery_pin) :
                  native ? native_dispatch_preflight(run,discovery,discovery_pin) :
                  mpfr ? mpfr_dispatch_preflight(run,discovery,discovery_pin) : gmp_dispatch_preflight(run,discovery,discovery_pin);
    const auto pattern = runs / "v5-bulk-emission-control-XXXXXX";
    check_corpus(pattern);
    QTemporaryDir scratch(QString::fromStdString(pattern.string()));
    check(scratch.isValid(),"Cannot reserve numeric ordinary compile-only scratch");
    const Path work = scratch.path().toStdString();
    const auto candidate = *report["candidates"].begin();
    const auto &runtime = report["runtime"];
    const auto header = gsl ? gsl_candidate_header(candidate,runtime) :
                        stdlib ? stdlib_candidate_header(candidate) :
                        native ? native_candidate_header(candidate,runtime[candidate["runtime_id"].asString()]) :
                        mpfr ? mpfr_candidate_header(candidate,runtime["mpfr"],runtime["gmp"]) :
                              gmp_candidate_header(candidate,runtime["gmp"]);
    if (mpfr) {
      std::string translation;
      for (const auto &member : report["candidates"]) {
        const auto name = member["operation"].asString()+".hpp";
        save(work / name,mpfr_candidate_header(member,runtime["mpfr"],runtime["gmp"]));
        translation += "#include \""+name+"\"\n";
      }
      save(work / "all.cpp",translation);
      Strings syntax{compiler,"-std=c++17","-fPIC","-pedantic-errors","-fsyntax-only",work / "all.cpp"};
      append(syntax,flags({"Qt6Core"}));
      miner::run(syntax,{.seconds=20,.max_output_bytes=131072});
    }
    const auto probe = numeric_probe(candidate,header,work,work / "standalone");
    const auto ordinary = exercise(candidate,object({{"cases",array()}}),parent["path"].asString(),work,header,work / "ordinary-program",runtime);
    report[native ? "native_scope" : "numeric_scope"]["compile_only"] = object({{"operation",candidate["operation"]},{"direct_sha256",digest(probe)},
        {"ordinary_sha256",ordinary["program_sha256"]},{"exact_removal_complete",ordinary["exact_removal_complete"]}});
    if (stdlib || gsl || candidate["profile"]["method"]=="complex") {
      auto &link=report["native_scope"]["compile_only"];
      link["direct_payload"]=inspect_native_payload(probe,runtime,stdlib || gsl,gsl);
      link["ordinary_payload"]=ordinary["linked_payload"];
    }
    return report;
  }
  const auto inventory=archived_inventory(discovery,discovery_pin,run);
  std::set<std::string> existing;
  auto comparison=spec["comparison_catalogs"];
  comparison.append(parent);
  for (const auto &catalog : comparison)
    for (const auto &row : read_catalog(catalog))
      for (const auto *field : {"id","call","effect"})
        if (row[field].isString())
          existing.insert(row[field].asString());
  auto candidates=object(), records=array(), counts=object(), profiles=object();
  auto seen=std::set<std::pair<std::string,std::string>>{};
  const auto &sources=inventory["sources"];
  for (const auto &decl : inventory["rows"]) {
    const auto pkg=decl["source"].asString(), symbol=decl["symbol"].asString();
    const auto matched=profile(pkg,decl);
    auto row=object({{"site",decl["site_id"]},{"candidate",decl["candidate_id"]},{"source",pkg},{"symbol",symbol}});
    std::string disposition;
    if (decl["disposition"] != "pending_eligibility")
      disposition=decl["disposition"].asString();
    else if (matched.isNull())
      disposition="no_reusable_reference_profile";
    else {
      const auto meaning=matched["meaning"].asString();
      const auto name=matched["id"] == "unicode-binary" ? "unicode_property_" + identifier(meaning) : meaning + "_bytes";
      if (existing.contains(name) || existing.contains(symbol) || existing.contains("::" + symbol))
        disposition="existing_catalog_overlap";
      else if (!seen.emplace(pkg,symbol).second)
        disposition="declaration_alias_or_redeclaration";
      else if (candidates.size() >= limits["max_attempted_candidates"].asUInt())
        disposition="approved_candidate_cap";
      else {
        disposition="eligible";
        const auto id="family-bulk-" + sha(pkg + "/" + symbol).substr(0,24);
        const auto description=matched["id"] == "unicode-binary" ?
            "Check Unicode 17.0 binary property " + meaning + " on one Unicode scalar" :
            "Compute the " + meaning + " checksum of a byte file";
        candidates[id]=object({{"family",pkg},{"profile",matched},{"declaration",decl},{"operation",name},
                               {"description",description},{"source",sources[pkg]}});
        profiles[pkg]=matched;
        row["job"]=id;
      }
    }
    row["disposition"]=disposition;
    counts[disposition]=counts[disposition].asUInt()+1;
    records.append(row);
  }
  pin_signed_declarations(candidates);
  return object({{"schema","unllm.bulk-qualification-preflight/1"},{"approval",run["proposal"]},{"decision",run["decision"]},
      {"discovery",object({{"path",discovery.string()},{"sha256",discovery_pin}})},{"parent",parent},
      {"limits",limits},{"discovery_counts",inventory["discovery_counts"]},{"header_dispositions",inventory["headers"]},{"site_dispositions",records},
      {"counts",counts},{"candidates",candidates},{"runtime",native_environment(sources,profiles)},
      {"adapter",file_ref(v5_root() / adapter)},{"probe",file_ref(v5_root() / probe)},
      {"compiler",file_ref(compiler)},{"production_activation",false}});
}

J bulk_queue_batch(const J &preflight,const J &identity,Json::Int64 started,const J &recovery) {
  const auto &limits=preflight["limits"], &pin=preflight["approval"]["sha256"], &parent=preflight["parent"];
  auto frozen=object({{"dispatch_grant_sha256",identity["grant_sha256"]},{"environment",environment_pins()},
      {"preflight_sha256",identity["preflight_sha256"]},{"runtime",preflight["runtime"]},
      {"adapter",preflight["adapter"]},{"probe",preflight["probe"]},{"compiler",preflight["compiler"]},{"packages",array()},
      {"predispatch_recovery",recovery}});
  if (preflight.isMember("numeric_scope"))
    frozen["numeric_scope"] = preflight["numeric_scope"];
  if (preflight.isMember("native_scope"))
    frozen["native_scope"] = preflight["native_scope"];
  if (preflight.isMember("standalone_reuse"))
    frozen["standalone_reuse"]=preflight["standalone_reuse"];
  const auto jobs=preflight["candidates"];
  return object({{"schema",family_batch_schema},{"dispatch_schema",bulk_dispatch},{"proposal",preflight["approval"]["path"]},
      {"proposal_sha256",pin},{"launch_identity",identity},{"parent",parent["path"]},{"parent_sha256",parent["sha256"]},
      {"freeze",frozen},{"freeze_sha256",sha(dump(frozen))},{"release_sha256",preflight["decision"]["sha256"]},
      {"started_at",started},{"deadline",started+limits["wall_seconds"].asInt64()},{"development_controls",false},
      {"limits",object({{"wall_seconds",limits["wall_seconds"]},{"wall_seconds_per_step",90},
          {"cpu_seconds_per_process",limits["cpu_seconds_per_process"]},{"address_space_mib_per_process",limits["memory_mib_per_worker"]},
          {"disk_mib_per_run",limits["scratch_mib_total"]},{"reserve_mib",limits["retain_free_mib"]},
          {"max_attempts",1},{"workers",1},{"download_bytes",0}})},
      {"inventory",array()},{"candidates",jobs},{"nomination",object({{"bulk",preflight["counts"]},
          {"comparison_package",parent["path"]},{"comparison_manifest_sha256",parent["sha256"]},
          {"family_batch",object({{"families",array()},{"jobs",jobs}})}})}});
}

void verify_bulk_dispatch(const J &batch,const Path &work) {
  const auto freeze=work.parent_path() / "preflight.json";
  const auto &recovery=batch["freeze"]["predispatch_recovery"];
  if (!recovery.isNull()) {
    const auto path=work.parent_path() / "predispatch-recovery.json";
    check(digest(path) == recovery["sha256"].asString() && load(path)["prior_identity"] == batch["launch_identity"] &&
          load(path)["worker_sha256"] == recovery["worker_sha256"],"Bulk predispatch recovery receipt changed");
  }
  const auto worker=recovery.isNull() ? batch["launch_identity"]["worker_sha256"] : recovery["worker_sha256"];
  check(digest(freeze) == batch["freeze"]["preflight_sha256"].asString() &&
        digest("/proc/self/exe") == worker.asString(),"Bulk worker or measured preflight changed");
  const auto report=load(freeze);
  const auto authority=approval(report["approval"]["path"].asString(),report["approval"]["sha256"].asString());
  check(authority["decision"] == report["decision"] &&
        digest(report["discovery"]["path"].asString()) == report["discovery"]["sha256"].asString(),"Bulk trusted launch inputs changed");
  for (const auto *type : {"adapter","probe","compiler"})
    check(digest(report[type]["path"].asString()) == report[type]["sha256"].asString(),"Measured bulk profile changed");
  for (const auto &entry : report["runtime"])
    check(digest(entry["path"].asString()) == entry["sha256"].asString(),"Measured bulk runtime changed");
  check(dump(bulk_queue_batch(report,batch["launch_identity"],batch["started_at"].asInt64(),recovery)) == dump(batch),
        "Bulk candidate set differs from the spent reservation");
}

namespace {
void qualify_candidate(const J &candidate,const J &runtimes,const Path &parent,const Path &out,const J &reused = {}) {
  const auto &runtime=runtimes[candidate.get("runtime_id",candidate["family"]).asString()];
  check(candidate.isObject() && runtime.isObject(),"Bulk attempt has no authorized candidate or runtime");
  for (const auto &entry : runtimes)
    check(digest(entry["path"].asString()) == entry["sha256"].asString(),"Bulk worker runtime changed");
  const bool mpfr = candidate["profile"]["id"] == "mpfr-rounded";
  const bool native = candidate["profile"]["id"] == "native-abi-batch";
  const bool stdlib = candidate["profile"]["id"] == stdlib_bulk_profile;
  const bool gsl = candidate["profile"]["id"] == gsl_bulk_profile;
  const bool program = candidate["profile"]["id"] == corpus_program_profile;
  const bool boxed = candidate["profile"]["id"] == boxed_profile;
  const bool json = candidate["profile"]["id"] == json_program_profile;
  const bool native_file = candidate["profile"]["id"] == native_file_profile;
  const bool numeric = native || stdlib || gsl || mpfr || program || boxed || json || native_file ||
      candidate["profile"]["id"] == "gmp-integer";
  std::string header;
  if (numeric) {
    header = native_file ? native_file_header_bytes() :
             boxed ? boxed_candidate_header(candidate) : json ? json_program_header(candidate) :
             program ? corpus_program_header(candidate) :
             gsl ? gsl_candidate_header(candidate,runtimes) :
             stdlib ? stdlib_candidate_header(candidate) :
             native ? native_candidate_header(candidate,runtime) :
             mpfr ? mpfr_candidate_header(candidate,runtime,runtimes["gmp"]) :
                    gmp_candidate_header(candidate,runtime);
    check(candidate["adapter_sha256"] == sha(header),"Numeric adapter bytes crossed the execution freeze");
  }
  const bool reuse=!reused.isNull();
  const auto direct=reuse ? load(pinned_projection_input(reused)) :
      numeric ? numeric_observations(candidate,header,out,runtimes) : oracle(candidate,runtime,out);
  if (reuse) {
    check(native_file && direct["exit"]==0 && direct["cases"]==candidate["cases"] &&
          direct["linked_payload"]["runtime"]==candidate["standard_program"]["runtime"],
          "Reused standalone observation crossed its frozen candidate");
    write(out / "reused-standalone.json",reused);
  }
  write(out / "standalone.json",direct);
  auto result=object({{"candidate",candidate},{"ordinary_qualified",false},{"candidate_executed",direct["candidate_executed"]},
      {"disposition",direct["exit"] == 3 ? "missing_independent_property" : "reference_mismatch_or_probe_error"}});
  if (reuse) result["standalone_reused"]=reused;
  if (direct["exit"] == 0) {
    if (!numeric)
      header=candidate_header(candidate,runtime);
    save(out / "adapter.hpp",header);
    const auto integration=exercise(candidate,direct,parent,out,header,{},runtimes);
    write(out / "integration.json",integration);
    result["ordinary_qualified"]=true;
    result["disposition"]="ordinary-qualified";
    result["behavior_sha256"]=direct["behavior_sha256"];
  }
  write(out / "result.json",result);
}
} // namespace

void qualify_bulk_member(const J &batch,const std::string &id,const Path &work,const Path &out) {
  const auto preflight=work.parent_path() / "preflight.json";
  const auto &worker=batch["freeze"]["environment"]["worker"];
  check(digest(preflight) == batch["freeze"]["preflight_sha256"].asString() &&
        digest("/proc/self/exe") == worker.asString(),"Bulk attempt crossed its pinned worker");
  const auto &candidate=batch["candidates"][id], &profile=candidate["profile"]["id"];
  const bool native=profile=="native-abi-batch" || profile==stdlib_bulk_profile || profile==gsl_bulk_profile;
  const bool numeric=native || profile=="mpfr-rounded" || profile=="gmp-integer" ||
      profile==corpus_program_profile || profile==boxed_profile || profile==json_program_profile || profile==native_file_profile;
  check(!numeric || batch["freeze"][native ? "native_scope" : "numeric_scope"].isObject(),"The worker requires its scope freeze");
  qualify_candidate(candidate,batch["freeze"]["runtime"],batch["parent"].asString(),out,
                   batch["freeze"]["standalone_reuse"][id]);
}

J exercise_boxed_development(const J &candidate,const J &runtime,const Path &parent,const Path &out) {
  check(candidate["profile"]["id"]==boxed_profile,"Development hook only accepts a boxed worker");
  const auto origin=fs::current_path();
  fs::current_path(out);
  try {
    qualify_candidate(candidate,object({{"boxed-gnumeric",runtime}}),parent,out);
    fs::current_path(origin);
    fs::remove_all(out/".test-programs");
    return load(out/"result.json");
  } catch (...) {
    fs::current_path(origin);
    throw;
  }
}

namespace {
J finish_bulk_status(const Path &work,const J &status,const J &batch,const J &externally_verified = {}) {
  check(batch["dispatch_schema"] == bulk_dispatch,"Expected a measured bulk qualification queue");
  auto summary=object({{"schema","unllm.bulk-qualification-summary/1"},{"approval",batch["proposal_sha256"]},
      {"process_environment",batch["launch_identity"]},{"site_dispositions",batch["nomination"]["bulk"]},
      {"predispatch_recovery",batch["freeze"]["predispatch_recovery"]},
      {"queue",work.string()},{"jobs",status["jobs"]},{"production_activation",false}});
  auto selected=array(), dispositions=object();
  auto native_funnel=object();
  std::set<std::string> fingerprints;
  std::map<std::string,std::vector<J>> expression_groups;
  unsigned attempts=0, executed=0, qualified=0, terminal=0, reused=0;
  for (const auto &job : status["jobs"]) {
    attempts+=job["attempts"].asUInt();
    terminal+=job["state"] == "done";
    const auto &result=job["qualification"];
    const auto disposition=result.isObject() ? result["disposition"].asString() : job["state"].asString();
    dispositions[disposition]=dispositions[disposition].asUInt()+1;
    executed+=result["candidate_executed"].asBool();
    reused+=!result["standalone_reused"].isNull();
    const auto &profile = result["candidate"]["profile"];
    if (profile["id"]=="native-abi-batch" || profile["id"]==stdlib_bulk_profile || profile["id"]==gsl_bulk_profile) {
      auto &family=native_funnel[profile["method"].asString()];
      family[disposition]=family[disposition].asUInt()+1;
      family["attempts"]=family["attempts"].asUInt()+job["attempts"].asUInt();
      family["candidate_executed"]=family["candidate_executed"].asUInt()+result["candidate_executed"].asBool();
    }
    if (disposition != "ordinary-qualified")
      continue;
    ++qualified;
    const auto record = object({{"job",job["name"]},{"checkpoint_sha256",job["receipt_sha256"]},{"result",result}});
    if (profile["id"] == "mpfr-rounded") {
      expression_groups[profile["expression_sha256"].asString()].push_back(record);
      continue;
    }
    if (fingerprints.insert(result["behavior_sha256"].asString()).second)
      selected.append(record);
    else
      dispositions["equivalent_behavior"]=dispositions["equivalent_behavior"].asUInt()+1;
  }
  if (!expression_groups.empty()) {
    auto report = array();
    for (const auto &[expression,variants] : expression_groups) {
      const auto breadth = [](const J &row) { return row["result"]["candidate"]["profile"]["breadth"].asInt(); };
      const auto best = std::ranges::max_element(variants,{},breadth);
      const auto sample = [&](const J &row) {
        auto observed = load(work / row["job"].asString() / "integration.json")["observations"];
        check(observed.size()==16,"MPFR group comparison lacks frozen observations");
        observed.resize(5);
        return observed;
      };
      const auto reference = sample(*best);
      auto aliases = array();
      for (const auto &variant : variants) {
        if (&variant == &*best)
          continue;
        check(dump(sample(variant)) == dump(reference),"MPFR aliases disagree on common ordinary inputs");
        aliases.append(variant["result"]["candidate"]["operation"]);
      }
      selected.append(*best);
      report.append(object({{"expression_sha256",expression},{"selected",(*best)["result"]["candidate"]["operation"]},
                            {"aliases",aliases},{"shared_cases_per_alias",5}}));
    }
    summary["expression_deduplication"] = report;
    summary["equivalent_variants"] = qualified-selected.size();
  }
  summary["execution"]=object({{"scheduled",status["jobs"].size()},{"attempts",attempts},{"native_candidate_executions",executed},
      {"ordinary_qualified",qualified},{"distinct_new_provisional",selected.size()},
      {"terminal_jobs",terminal},{"dispositions",dispositions},{"model_calls",0},{"per_symbol_manual_decisions",0}});
  if (batch["freeze"].isMember("standalone_reuse")) summary["execution"]["reused_standalone_receipts"]=reused;
  summary["selected"]=selected;
  if (batch["freeze"].isMember("native_scope")) {
    for (const auto &selected_row : selected) {
      const auto &record=selected_row["result"]["candidate"]["profile"];
      auto &family=native_funnel[record["method"].asString()];
      family["admitted"]=family["admitted"].asUInt()+1;
    }
    summary["native_funnel"]=native_funnel;
    summary["native_scope"]=batch["freeze"]["native_scope"];
  }
  if (batch["freeze"].isMember("numeric_scope"))
    summary["numeric_scope"] = batch["freeze"]["numeric_scope"];
  if (!externally_verified.isNull())
    summary["terminal"]=externally_verified;
  else if (!status["jobs"].empty() && terminal == status["jobs"].size())
    summary["terminal"]=verified_terminal_family_ledger(work,batch);
  else if (!status["jobs"].empty())
    return summary;
  return publish_bulk_catalog(work,summary,batch);
}
} // namespace

J finish_bulk_qualification(const Path &work) {
  return finish_bulk_status(work,queue_status(work),load(work/"batch.json"));
}

J export_measured_bulk(const Path &work,const Path &worker) {
  check_corpus(work);
  check_corpus(worker);
  const auto batch=load(work/"batch.json");
  check(batch["dispatch_schema"] == bulk_dispatch &&
        digest(worker) == batch["freeze"]["environment"]["worker"].asString(),
        "Export requires the one reserved measurement worker");
  const auto status=parse(run({worker,"status",work},{.seconds=120,.max_output_bytes=16*unit}));
  check(status["jobs"].size() == batch["candidates"].size() &&
        std::all_of(status["jobs"].begin(),status["jobs"].end(),
                    [](const J &job){return job["state"] == "done" && job["attempts"] == 1;}),
        "Read-only export requires every reserved candidate to have a committed verdict");
  const auto terminal=verified_terminal_family_ledger(work,batch);
  return finish_bulk_status(work,status,batch,terminal);
}
} // namespace v5
