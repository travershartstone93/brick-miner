#include "png_qualification.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QTemporaryDir>
#include <algorithm>
#include <sstream>

namespace v5 {
namespace {
constexpr auto job = "family-png-dimensions";
constexpr auto family = "png-header-dimensions";
constexpr auto adapter = "fixtures/png-dimensions-adapter.hpp";
constexpr auto probe = "fixtures/png-dimensions-probe.cpp";
constexpr auto compiler = "/usr/bin/g++-15";
constexpr auto loader = "/usr/lib/ld-linux-x86-64.so.2";
constexpr auto runtime_mount = "/opt/brick-png";
constexpr auto png_soname = "libpng16.so.16";
constexpr auto zlib_soname = "libz.so.1";
constexpr auto header_prefix = "usr/include/libpng16/";
constexpr auto zlib_member = "usr/lib/libz.so.1.3.1.zlib-ng";
const Strings native_images = {"/usr/lib/libz.so.1","/usr/lib/libm.so.6","/usr/lib/libc.so.6",loader};
const Strings symbols = {"png_sig_cmp","png_image_begin_read_from_memory","png_image_free"};

J file_ref(const Path &path) {
  return object({{"path",path.string()},{"sha256",digest(path)}});
}

Path refs(const J &spec, const char *name) {
  return pinned_projection_input(spec[name]);
}

J pins(const Path &pinset) {
  auto result = object();
  std::istringstream input(bytes(pinset));
  std::string pin,path;
  while (input >> pin >> path) {
    check(pin.size() == 64 && pin.find_first_not_of("0123456789abcdef") == pin.npos &&
          !result.isMember(path) && Path(path).is_absolute() && digest(path) == pin,
          "PNG source or dependency checksum changed: " + path);
    result[path] = pin;
  }
  check(input.eof() && !result.empty(),"Malformed PNG checksum list");
  return result;
}

std::string signed_package(const Path &archive, const Path &ring, const J &hashes) {
  const auto sig = archive.string() + ".sig";
  check(archive.parent_path() == "/var/cache/pacman/pkg" && hashes[archive.string()].isString() &&
        hashes[sig].isString(),"PNG dependency is outside the pinned signed archives");
  const auto result = run({"gpgv","--keyring",ring,"--status-fd","1",sig,archive},
                          {.seconds=8,.max_output_bytes=65536});
  const std::string token = "[GNUPG:] VALIDSIG ";
  const auto at = result.find(token);
  check(at != result.npos,"Missing valid package signer: " + archive.string());
  const auto start = at + token.size(), end = result.find(' ',start);
  check(end == start + 40,"Invalid package signer");
  return result.substr(start,40);
}

std::string fixture_name(Json::ArrayIndex i) { return "cases/" + std::to_string(i) + ".bin"; }

J fixture_cases(const J &spec, std::map<std::string,std::string> &materials) {
  const auto ref = refs(spec,"oracle");
  const auto reference = load(ref);
  materials["oracle.json"] = bytes(ref);
  auto cases = array();
  unsigned readable = 0, signature_only = 0;
  const std::string signature("\x89\x50\x4e\x47\x0d\x0a\x1a\x0a",8);
  auto fixture_hashes = std::set<std::string>();
  for (const auto &item : reference["cases"]) {
    const auto path = pinned_projection_input(item["input"],4096);
    const auto raw = bytes(path);
    const auto success = item["outcome"] == "header_readable";
    const auto &dimensions = item["dimensions"];
    check(path.parent_path() == ref.parent_path() && fixture_hashes.insert(item["input"]["sha256"].asString()).second &&
          (success ? raw.starts_with(signature) && dimensions.size() == 2 &&
             dimensions[0u].isUInt() && dimensions[1u].isUInt() && dimensions[0u].asUInt() && dimensions[1u].asUInt() :
             item["outcome"] == "unreadable_header" && dimensions.isNull()),
          "Invalid PNG independent reference case");
    const auto fixture = fixture_name(cases.size());
    materials[fixture] = raw;
    cases.append(object({{"name",path.filename().string()},{"file",fixture},{"input_sha256",sha(raw)},
        {"bytes",Json::UInt64(raw.size())},{"recognizable_signature",raw.starts_with(signature)},
        {"outcome",item["outcome"]},{"dimensions",dimensions},{"frozen",true}}));
    readable += success;
    signature_only += !success && raw.starts_with(signature);
  }
  check(cases.size() == 6 && readable == 4 && signature_only == 1,"Missing independent PNG contrast");
  const auto first = cases[0u];
  auto boundary = materials.at(first["file"].asString());
  check(first["outcome"] == "header_readable","Missing readable boundary template");
  boundary.resize(4096,'\0');
  for (const bool oversized : {false,true}) {
    if (oversized)
      boundary += '\0';
    const auto fixture = fixture_name(cases.size());
    materials[fixture] = boundary;
    cases.append(object({{"name",oversized ? "oversize" : "padded-boundary"},{"file",fixture},
        {"input_sha256",sha(boundary)},{"bytes",Json::UInt64(boundary.size())},{"recognizable_signature",!oversized},
        {"outcome",oversized ? J("out_of_scope") : first["outcome"]},
        {"dimensions",oversized ? J() : first["dimensions"]},{"frozen",false}}));
  }
  return cases;
}

using Materials = std::map<std::string,std::string>;
struct Preparation { J report; Materials materials; };

Preparation prepare(const Path &parent, const std::string &pin, const Path &proposal, const std::string &proposal_pin) {
  const auto input = pinned_projection_input(object({{"path",proposal.string()},{"sha256",proposal_pin}}));
  const auto spec = load(input);
  auto registry = family_launch_registry();
  const J authority = registry["approvals"].get(proposal_pin,J());
  const auto &limits = spec["limits"];
  check(spec["schema"] == png_proposal_schema && spec["baseline"] == object({{"path",parent.string()},{"sha256",pin}}) &&
        digest(parent / "manifest.json") == pin &&
        limits == object({{"input_bytes_max",4096},{"workers",1},{"candidate_cap",1},{"max_attempts",1},
            {"cpu_seconds_per_process",15},{"wall_seconds_per_step",30},{"wall_seconds",240},
            {"address_space_mib_per_process",512},{"disk_mib_per_run",128},{"download_bytes",0},{"model_calls",0}}),
        "PNG preflight crossed its parent or bounded resource scope");
  if (!authority.isNull()) {
    const auto decision = load(pinned_projection_input(object({{"path",(proposal.parent_path() / "launch-decision.txt").string()},
        {"sha256",authority["decision_sha256"]}})));
    check(authority["kind"] == "scored-png-header" && decision["kind"] == authority["kind"] && decision["decision"] == "approved" &&
          decision["proposal"] == file_ref(proposal) && decision["limits"] == limits,
          "PNG launch decision crossed its authorized proposal or caps");
  }
  const auto screen = load(refs(spec,"screen"));
  const auto snapshot = load(refs(screen,"snapshot"));
  const auto &packet = snapshot["packet"], &source = packet["source"];
  const auto declarations = load(refs(spec,"declarations"));
  check(screen["schema"] == "unllm.discovery-followup/1" && packet["module"] == "libpng-package-headers" &&
        snapshot["packet_sha256"] == sha(dump(packet,false)) && source["source_id"] == "libpng" &&
        source["approval"] == "discovery-only" && declarations.size() == symbols.size(),
        "PNG preflight crossed the signed discovery cohort");
  auto selected = object();
  for (const auto &decl : declarations) {
    const auto symbol = decl["symbol"].asString();
    check(std::count(packet["scanned_callables"].begin(),packet["scanned_callables"].end(),decl) == 1 &&
          std::count(symbols.begin(),symbols.end(),symbol) == 1 && !selected.isMember(symbol) &&
          decl["member"] == std::string(header_prefix) + "png.h","PNG declaration differs from its signed scan");
    selected[symbol] = decl;
  }
  const auto source_pins = pins(refs(spec,"verified_signed_inputs"));
  const auto closure = pins(refs(spec,"runtime_closure"));
  const auto &runtime = spec["runtime"];
  const Path archive = runtime["archive"].asString(), ring = source["keyring"]["path"].asString();
  check(source["package"]["path"] == archive.string() && source["package"]["sha256"] == source_pins[archive.string()] &&
        source["keyring"]["sha256"] == source_pins[ring.string()] && source_pins.size() == 3 &&
        signed_package(archive,ring,source_pins) == source["signer"].asString() &&
        runtime["member"] == screen["runtime_member"],"PNG source and library identity differ");
  Path zlib_archive;
  for (const auto &name : closure.getMemberNames())
    if (name.starts_with("/var/cache/pacman/pkg/zlib-ng-compat-") && name.ends_with(".pkg.tar.zst"))
      zlib_archive = name;
  check(closure.size() == 6 && !zlib_archive.empty(),"Missing pinned zlib archive or native closure");
  const auto zlib_signer = signed_package(zlib_archive,ring,closure);
  auto dependencies = object();
  for (const auto &name : native_images) {
    check(closure[name].isString(),"Missing PNG native dependency: " + name);
    dependencies[name] = closure[name];
  }
  auto members = packaged_evidence_members(archive,{std::string(header_prefix) + "png.h",
      std::string(header_prefix) + "pngconf.h",std::string(header_prefix) + "pnglibconf.h",
      "usr/share/licenses/libpng/LICENSE",runtime["member"].asString()});
  check(sha(members.at(runtime["member"].asString())) == runtime["member_sha256"].asString() &&
        sha(members.at("usr/share/licenses/libpng/LICENSE")) == digest(refs(spec,"license")) &&
        sha(members.at(std::string(header_prefix) + "png.h")) == selected["png_sig_cmp"]["member_sha256"].asString(),
        "Changed signed PNG header, rights notice or runtime bytes");
  auto zlib = packaged_evidence_members(zlib_archive,{zlib_member});
  check(sha(zlib.at(zlib_member)) == closure["/usr/lib/libz.so.1"].asString(),"Signed zlib differs from the pinned closure");
  Materials material;
  for (const auto *header : {"png.h","pngconf.h","pnglibconf.h"})
    material["include/" + std::string(header)] = std::move(members.at(std::string(header_prefix) + header));
  material["runtime/" + std::string(png_soname)] = std::move(members.at(runtime["member"].asString()));
  material["runtime/" + std::string(zlib_soname)] = std::move(zlib.at(zlib_member));
  material["LICENSE"] = std::move(members.at("usr/share/licenses/libpng/LICENSE"));
  material["adapter.hpp"] = bytes(v5_root() / adapter);
  material["probe.cpp"] = bytes(v5_root() / probe);
  const auto cases = fixture_cases(spec,material);
  const auto manifest = load(parent / "manifest.json");
  auto duplicates = array();
  auto raw = parent / "bundle/providers/contracts.json";
  check(digest(raw) == manifest["files"]["bundle/providers/contracts.json"].asString(),
        "PNG duplicate inventory is unpinned");
  const auto definitions = load(raw);
  for (const auto &row : definitions["providers"]) {
    const auto id = row["id"].asString(), call = row["call"].asString();
    if (row["from"] == "in:image/png" || id.find("png") != id.npos || call.find("png_") != call.npos)
      duplicates.append(row);
  }
  auto checksums = object();
  for (const auto &[name, raw] : material)
    checksums[name] = sha(raw);
  const auto id = "v5-family-" + proposal_pin;
  const auto root = runs / id;
  auto candidate = object({{"family",family},{"declarations",selected},{"scope",spec["scope"]}});
  const bool ready = !authority.isNull() && duplicates.empty();
  auto report = object({{"schema","unllm.family-batch-preflight/1"},{"dispatch_schema",png_dispatch_schema},
      {"proposal_sha256",proposal_pin},{"parent_sha256",pin},{"launch_authority",authority},
      {"can_launch",ready},{"first_blocker",authority.isNull() ? "No exact PNG launch grant" :
          duplicates.empty() ? "" : "Existing compatible PNG bindings need a duplicate review"},
      {"limits",limits},{"candidate",candidate},{"cases",cases},{"candidate_attempts",0},{"production_activation",false},
      {"duplicate_review",object({{"catalog_sha256",pin},{"raw_rows_checked",definitions["providers"].size()},
          {"compatible_png_rows",duplicates},{"policy","exact callable, named PNG operation and image/png input inventory"}})},
      {"material_sha256",checksums},{"source",source},{"runtime",runtime},
      {"zlib",object({{"package",file_ref(zlib_archive)},{"signer",zlib_signer},{"member",zlib_member},{"dependencies",dependencies}})},
      {"proposed_locations",object({{"root",root.string()},{"queue",(root / "scored").string()},
          {"reservation",(runs / ("." + id + "-reservation.json")).string()}})}});
  return {report,std::move(material)};
}
} // namespace

Path png_worker_receipt_path(const std::string &pin) {
  return runs / (".v5-family-" + pin + "-png-worker.json");
}

J png_worker_receipt(const Path &proposal, const J &report) {
  const auto &pin = report["proposal_sha256"], &authority = report["launch_authority"];
  const auto path = png_worker_receipt_path(pin.asString());
  const auto worker_pin = digest("/proc/self/exe");
  const auto tools = object({{"adapter_sha256",digest(v5_root() / adapter)},
      {"probe_sha256",digest(v5_root() / probe)},{"compiler_sha256",digest(compiler)}});
  if (fs::exists(path)) {
    check(!fs::is_symlink(path),"Unsafe PNG worker receipt");
    const auto saved = load(path);
    check(saved["worker_sha256"] == worker_pin && saved["proposal_sha256"] == pin &&
          saved["decision_sha256"] == authority["decision_sha256"] && saved["tools"] == tools,
          "PNG grant is already pinned to a different worker, fixture or approval");
    return saved;
  }
  run({"git","-C",root,"diff","--quiet","HEAD","--","Makefile","src","v5"},{.seconds=5,.max_output_bytes=8192});
  auto revision = run({"git","-C",root,"rev-parse","HEAD"},{.seconds=5,.max_output_bytes=128});
  revision.erase(revision.find_last_not_of("\r\n")+1);
  return object({{"schema","unllm.png-worker-pin/1"},{"worker_revision",revision},{"worker_sha256",worker_pin},
      {"proposal",proposal.string()},{"proposal_sha256",pin},{"decision_sha256",authority["decision_sha256"]},
      {"tools",tools},{"phase","pinned_before_reservation"}});
}

J preflight_png_qualification(const Path &parent, const std::string &pin,
                              const Path &proposal, const std::string &proposal_pin) {
  return prepare(parent,pin,proposal,proposal_pin).report;
}

J plan_png_qualification(const J &report, const Path &parent, const Path &proposal,
                         const J &identity, Json::Int64 start) {
  const auto &pin = report["proposal_sha256"], &grant = report["launch_authority"];
  const auto receipt = png_worker_receipt_path(pin.asString());
  check(report["can_launch"] == true && compact_hash(grant) == identity["grant_sha256"].asString() &&
        digest(receipt) == identity["worker_receipt_sha256"].asString() &&
        digest("/proc/self/exe") == load(receipt)["worker_sha256"].asString(),"PNG scope crossed its reserved native worker");
  const auto jobs = object({{job,report["candidate"]}});
  const auto freeze = object({{"dispatch_grant_sha256",compact_hash(grant)},{"environment",environment_pins()},
      {"png_worker_receipt_sha256",identity["worker_receipt_sha256"]},{"packages",array()},
      {"materials",report["material_sha256"]},{"source",report["source"]},{"runtime",report["runtime"]},
      {"zlib",report["zlib"]},{"cases",report["cases"]},{"duplicate_review",report["duplicate_review"]}});
  return object({{"schema",family_batch_schema},{"dispatch_schema",png_dispatch_schema},{"proposal",proposal.string()},
      {"proposal_sha256",pin},{"parent",parent.string()},{"parent_sha256",report["parent_sha256"]},
      {"launch_identity",identity},{"freeze",freeze},{"freeze_sha256",sha(dump(freeze))},
      {"release_sha256",grant["decision_sha256"]},{"limits",report["limits"]},{"started_at",start},
      {"deadline",start + report["limits"]["wall_seconds"].asInt64()},{"development_controls",false},
      {"inventory",array()},{"candidates",jobs},
      {"nomination",object({{"comparison_package",parent.string()},{"comparison_manifest_sha256",report["parent_sha256"]},
          {"png_dimensions",object({{"approved_jobs",jobs.size()},{"duplicate_review",report["duplicate_review"]}})},
          {"family_batch",object({{"families",array()},{"jobs",jobs}})}})}});
}

void materialize_png_inputs(const J &batch, const Path &directory) {
  const auto target = directory / "png-material";
  const auto &pins = batch["freeze"]["materials"];
  if (!fs::exists(target)) {
    const auto inputs = prepare(batch["parent"].asString(),batch["parent_sha256"].asString(),
                                batch["proposal"].asString(),batch["proposal_sha256"].asString());
    QTemporaryDir draft(QString::fromStdString((directory / ".png-material-XXXXXX").string()));
    check(draft.isValid(),"Cannot reserve verified PNG inputs");
    const Path staged = draft.path().toStdString();
    for (const auto &[name,data] : inputs.materials)
      save(staged / name,data);
    check(tree_hashes(staged) == pins,"PNG inputs changed after worker freeze");
    run({"sync","-f",staged});
    fs::rename(staged,target);
    run({"sync","-f",directory});
  }
  check(!fs::is_symlink(target) && tree_hashes(target) == pins,"Changed frozen PNG inputs");
}

void verify_png_dispatch(const J &batch) {
  const Path parent = batch["parent"].asString(), proposal = batch["proposal"].asString();
  const auto report = preflight_png_qualification(parent,batch["parent_sha256"].asString(),
                                                   proposal,batch["proposal_sha256"].asString());
  check(dump(plan_png_qualification(report,parent,proposal,batch["launch_identity"],batch["started_at"].asInt64())) ==
        dump(batch),"Frozen PNG job or launch authority changed");
}

std::vector<Path> png_qualification_mounts(const J &batch, const Path &work) {
  const auto scope = work.parent_path();
  const auto pin = batch["proposal_sha256"].asString();
  return {scope / "png-material",scope / "request.json",png_worker_receipt_path(pin),
          runs / (".v5-family-" + pin + "-reservation.json")};
}

void qualify_png_dimensions(const J &batch, const std::string &name, const Path &work, const Path &out) {
  const auto scope = work.parent_path(), material = scope / "png-material";
  const auto &freeze = batch["freeze"], &identity = batch["launch_identity"];
  const auto receipt_path = png_worker_receipt_path(batch["proposal_sha256"].asString());
  const auto worker = load(receipt_path);
  check(name == job && digest(receipt_path) == identity["worker_receipt_sha256"].asString() &&
        worker["worker_sha256"] == digest("/proc/self/exe") && worker["tools"]["compiler_sha256"] == digest(compiler) &&
        tree_hashes(material) == freeze["materials"] &&
        load(scope / "request.json") == object({{"identity",identity},{"started_at",batch["started_at"]}}) &&
        load(runs / ("." + scope.filename().string() + "-reservation.json")) ==
            object({{"queue_root",scope.string()},{"identity",identity}}),
        "PNG worker crossed its material, compiler or spent reservation");
  for (const auto &path : native_images)
    check(freeze["zlib"]["dependencies"][path] == digest(path),"PNG native closure changed: " + path);
  save(out / "probe.cpp",bytes(material / "probe.cpp"));
  save(out / "adapter.hpp",bytes(material / "adapter.hpp"));
  const auto program = probe_program(out / "program");
  run({compiler,"-std=c++20","-O1","-I",material,"-I",material / "include",out / "probe.cpp",
       material / "runtime" / png_soname,"-Wl,--disable-new-dtags,-rpath,/opt/brick-png",
       "-Wl,--wrap=png_sig_cmp,--wrap=png_image_begin_read_from_memory,--wrap=png_image_free","-o",program},
      {.seconds=10,.max_output_bytes=65536});
  const auto linkage = run({"readelf","-dW",program},{.seconds=3,.max_output_bytes=65536});
  check(linkage.find("[libpng16.so.16]") != linkage.npos && linkage.find("[/opt/brick-png]") != linkage.npos,
        "PNG probe did not link its private runtime");
  const auto imports = run({"readelf","--dyn-syms","-W",program},{.seconds=3,.max_output_bytes=65536});
  std::istringstream import_lines(imports);
  for (std::string line; std::getline(import_lines,line); )
    if (const auto i = line.find(" png_"); i != line.npos) {
      const auto last = line.find_first_of("@ ",i + 1);
      const auto symbol = line.substr(i+1,last == line.npos ? last : last-i-1);
      check(std::count(symbols.begin(),symbols.end(),symbol) == 1,"PNG probe imports an unapproved routine: " + symbol);
    }
  auto sandboxed = sandbox(program,{});
  sandboxed.insert(sandboxed.end()-1,{"--ro-bind",(material / "runtime").string(),runtime_mount,
      "--ro-bind",(material / "cases").string(),"/png-cases","--"});
  auto resolve = sandboxed;
  resolve.pop_back();
  append(resolve,{loader,"--list","/probe"});
  const auto resolved = run(resolve,{.seconds=3,.max_output_bytes=65536});
  save(out / "resolved-runtime.txt",resolved);
  for (const auto *soname : {png_soname,zlib_soname})
    check(resolved.find(std::string(soname) + " => " + runtime_mount + "/" + soname + " ") != resolved.npos,
          "PNG loader used a different archive library: " + std::string(soname));
  for (const auto *soname : {"libm.so.6","libc.so.6"}) {
    const std::string key = std::string(soname) + " => ";
    check(resolved.find(key + "/usr/lib/" + soname + " ") != resolved.npos ||
          resolved.find(key + "/lib/" + soname + " ") != resolved.npos ||
          resolved.find(key + "/lib64/" + soname + " ") != resolved.npos,
          "PNG loader used a different system dependency");
  }
  for (const auto &c : freeze["cases"])
    sandboxed.push_back("/png-cases/" + Path(c["file"].asString()).filename().string());
  const auto result = execute(sandboxed,{.seconds=5,.probe_limits=true,.max_output_bytes=65536});
  save(out / "observed.txt",result.out);
  save(out / "probe.stderr",result.err);
  std::istringstream rows(result.out);
  auto observations = array();
  unsigned public_passes = 0, guard_passes = 0;
  bool cleanup = true, signature_only = false;
  for (const auto &c : freeze["cases"]) {
    std::string text,status,extra;
    unsigned signature=0,width=0,height=0,begun=0,freed=0,compared=0,owned=0,cleared=0;
    std::getline(rows,text);
    std::istringstream row(text);
    const auto valid = bool(row >> status >> signature >> width >> height >> begun >> freed >> compared >> owned >> cleared)
        && !(row >> extra);
    const bool refused = c["outcome"] == "out_of_scope", readable = c["outcome"] == "header_readable";
    const bool release = refused ? begun == 0 && freed == 0 && !owned && !cleared : begun == 1 && freed == 1 && cleared == 1;
    const auto dims = status == "header_readable" ? array({width,height}) : J();
    const bool expected = result.status == 0 && valid && release && (readable ? owned == 1 : owned <= 1) &&
        signature == c["recognizable_signature"].asBool() && compared == (!refused && c["bytes"].asUInt64() >= 8) &&
        status == c["outcome"].asString() && dump(dims) == dump(c["dimensions"]) && (readable || (width == 0 && height == 0));
    observations.append(object({{"name",c["name"]},{"input_sha256",c["input_sha256"]},{"passed",expected},
        {"status",status},{"signature_recognized",signature == 1},{"dimensions",dims},
        {"calls",object({{"begin",begun},{"free",freed},{"signature",compared}})},
        {"state_acquired",owned == 1},{"state_cleared",cleared == 1}}));
    if (c["frozen"].asBool())
      public_passes += expected;
    else
      guard_passes += expected;
    cleanup &= valid && release;
    signature_only |= expected && signature && status == "unreadable_header";
  }
  const bool pass = public_passes == 6 && guard_passes == 2 && cleanup && signature_only && rows.peek() == EOF;
  write(out / "observations.json",observations);
  const auto value = object({{"schema","unllm.png-header-standalone-result/1"},
      {"disposition",pass ? "standalone-verified" : "standalone-mismatch"},{"candidate",batch["candidates"][name]},
      {"oracle_sha256",freeze["materials"]["oracle.json"]},{"runtime_sha256",freeze["materials"]["runtime/libpng16.so.16"]},
      {"zlib_sha256",freeze["materials"]["runtime/libz.so.1"]},{"worker_sha256",worker["worker_sha256"]},
      {"adapter_sha256",freeze["materials"]["adapter.hpp"]},{"program_sha256",digest(program)},
      {"observation_sha256",digest(out / "observations.json")},{"probe_exit",result.status},
      {"reference_cases_passed",public_passes},{"guard_cases_passed",guard_passes},
      {"signature_without_dimensions",signature_only},{"cleanup_verified",cleanup},
      {"ordinary_qualified",false},{"staged",false},{"production_activation",false}});
  write(out / "standalone.json",value);
  write(out / "result.json",value);
}
} // namespace v5
