#include "frame_qualification.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QTemporaryDir>

namespace v5 {
namespace {
constexpr auto adapter_member = "fixtures/frame-metadata-adapter.hpp";
constexpr auto soname = "libzstd.so.1";
constexpr auto private_runtime = "/opt/brick-frame";

std::string trim_line(std::string value) {
  value.erase(value.find_last_not_of("\r\n") + 1);
  return value;
}

J material_pins(const J &report) {
  const auto &evidence = report["evidence"];
  const auto &declaration = report["candidates"][0u];
  return object({{"zstd.h",declaration["member_sha256"]},{"runtime/libzstd.so.1",evidence["runtime"]["sha256"]},
      {"oracle.json",report["inputs"]["oracle"]["sha256"]},{"LICENSE",report["inputs"]["license"]["sha256"]},
      {"adapter.hpp",digest(v5_root() / adapter_member)}});
}

std::string byte_array(const std::string &hex) {
  std::string result;
  for (std::size_t i = 0; i < hex.size(); i += 2) {
    if (i)
      result += ", ";
    result += "0x" + hex.substr(i,2);
  }
  return result;
}

std::string frame_driver(const J &cases, const std::string &probe) {
  std::string code = R"cpp(#include "adapter.hpp"
#include <array>
#include <cinttypes>
#include <cstdio>
using namespace brick_miner;

static bool report(std::span<const unsigned char> bytes) {
  unsigned calls = 0;
  const auto value = inspect_first_standard_frame(bytes, [&](auto input) {
    ++calls;
    return PROBE{}(input);
  });
  if (!value || calls != 1)
    return false;
  const auto tag = value->status == FrameExtentStatus::known ? "known" :
                   value->status == FrameExtentStatus::unknown ? "unknown" : "invalid";
  std::printf("%s %" PRIu64 " %u\n", tag, value->bytes, calls);
  return true;
}

int main() {
)cpp";
  code = replace(code,"PROBE",probe);
  for (const auto &item : cases) {
    const auto hex = item["frame_hex"].asString();
    code += "  if (!report(std::array<unsigned char, " + std::to_string(hex.size()/2) +
        ">{" + byte_array(hex) + "})) return 2;\n";
  }
  code += R"cpp(
  const auto counted_control = [](auto input) {
    return FrameExtent{FrameExtentStatus::known, input.size()};
  };
  const std::array<unsigned char, frame_probe_max_bytes> boundary{0x28,0xb5,0x2f,0xfd};
  const auto admitted = inspect_first_standard_frame(boundary, counted_control);
  if (!admitted || admitted->bytes != boundary.size()) return 3;
  unsigned blocked_calls = 0;
  const auto blocked = [&](auto input) {
    ++blocked_calls;
    return counted_control(input);
  };
  const std::array<unsigned char, frame_probe_max_bytes + 1> oversize{0x28,0xb5,0x2f,0xfd};
  if (inspect_first_standard_frame(oversize, blocked)) return 4;
  for (unsigned char magic = 0x50; magic <= 0x5f; ++magic) {
    const std::array<unsigned char,8> skip{magic,0x2a,0x4d,0x18,0,0,0,0};
    if (inspect_first_standard_frame(skip, blocked)) return 5;
  }
  if (blocked_calls != 0) return 6;
  std::puts("guard 4096-admitted 4097-refused 16-skippable-refused 0-calls");
}
)cpp";
  return code;
}
} // namespace

Path frame_worker_receipt_path(const std::string &proposal_pin) {
  return runs / (".v5-family-" + proposal_pin + "-frame-worker.json");
}

J frame_worker_receipt(const Path &proposal, const J &report) {
  const auto &proposal_pin = report["proposal_sha256"];
  const auto receipt = frame_worker_receipt_path(proposal_pin.asString());
  const auto worker = digest("/proc/self/exe");
  if (fs::exists(receipt)) {
    check(!fs::is_symlink(receipt),"Unsafe frame worker receipt");
    const auto saved = load(receipt);
    check(saved["worker_sha256"] == worker && saved["proposal_sha256"] == proposal_pin &&
          saved["decision_sha256"] == report["launch_authority"]["decision_sha256"] &&
          saved["adapter_sha256"] == digest(v5_root() / adapter_member),
          "Frame proposal was already pinned to another worker or approval");
    return saved;
  }
  run({"git","-C",root,"diff","--quiet","HEAD","--","Makefile","src","v5"},
      {.seconds=5,.max_output_bytes=65536});
  const auto revision = trim_line(run({"git","-C",root,"rev-parse","HEAD"},{.seconds=5,.max_output_bytes=128}));
  return object({{"schema","unllm.frame-worker-pin/1"},{"worker_revision",revision},{"worker_sha256",worker},
      {"proposal",proposal.string()},{"proposal_sha256",proposal_pin},{"decision_sha256",report["launch_authority"]["decision_sha256"]},
      {"adapter_sha256",digest(v5_root() / adapter_member)},{"compiler_sha256",digest("/usr/bin/g++-15")},
      {"phase","pinned_before_reservation"}});
}

J plan_frame_execution(const J &report, const Path &parent, const Path &proposal,
                       const J &identity, Json::Int64 start) {
  const auto &pin = report["proposal_sha256"], &grant = report["launch_authority"];
  const auto receipt_path = frame_worker_receipt_path(pin.asString());
  check(report["can_launch"] == true && compact_hash(grant) == identity["grant_sha256"].asString() &&
        digest(receipt_path) == identity["worker_receipt_sha256"].asString() &&
        digest("/proc/self/exe") == load(receipt_path)["worker_sha256"].asString(),
        "Frame reservation crossed the approved worker");
  const auto &evidence = report["evidence"];
  auto jobs = object();
  for (auto row : report["candidates"]) {
    const auto id = "family-frame-" + row["oracle_field"].asString();
    row["family"] = "zstd-frame-metadata";
    jobs[id] = row;
  }
  const auto materials = material_pins(report);
  const auto freeze = object({{"dispatch_grant_sha256",compact_hash(grant)},{"environment",environment_pins()},
      {"parent_sha256",report["parent_sha256"]},{"proposal_sha256",pin},{"packages",array()},
      {"frame_worker_receipt_sha256",identity["worker_receipt_sha256"]},{"materials",materials},
      {"source",evidence["source"]},{"scope",report["scope"]},{"dependency_pins",evidence["dependency_pins"]}});
  return object({{"schema",family_batch_schema},{"dispatch_schema",frame_dispatch_schema},{"proposal",proposal.string()},
      {"proposal_sha256",pin},{"parent",parent.string()},{"parent_sha256",report["parent_sha256"]},
      {"launch_identity",identity},{"freeze",freeze},{"freeze_sha256",sha(dump(freeze))},
      {"release_sha256",grant["decision_sha256"]},{"limits",report["limits"]},
      {"started_at",start},{"deadline",start + report["limits"]["wall_seconds"].asInt64()},
      {"development_controls",false},{"inventory",array()},{"candidates",jobs},
      {"nomination",object({{"comparison_package",parent.string()},{"comparison_manifest_sha256",report["parent_sha256"]},
          {"frame_metadata",object({{"execution_scope",report["scope"]},{"approved_jobs",jobs.size()},
              {"reviewed_preflight",report["reviewed_preflight"]}})},
          {"family_batch",object({{"families",array()},{"jobs",jobs}})}})}});
}

void materialize_frame_inputs(const J &batch, const Path &directory) {
  const auto target = directory / "frame-material";
  const auto &freeze = batch["freeze"];
  if (fs::exists(target)) {
    check(!fs::is_symlink(target) && tree_hashes(target) == freeze["materials"],"Changed frame worker material");
    return;
  }
  const auto request = load(batch["proposal"].asString());
  const auto runtime = load(pinned_projection_input(request["inputs"]["runtime"]));
  const auto member = batch["candidates"]["family-frame-declared_size"]["member"].asString();
  const auto headers = packaged_evidence_members(freeze["source"]["package"]["path"].asString(),{member});
  QTemporaryDir scratch(QString::fromStdString((directory / ".frame-material-XXXXXX").string()));
  check(scratch.isValid(),"Cannot allocate verified frame inputs");
  const Path draft = scratch.path().toStdString();
  save(draft / "zstd.h",headers.at(member));
  save(draft / "runtime" / soname,bytes(pinned_projection_input(
      object({{"path",runtime["path"]},{"sha256",runtime["sha256"]}}),2 * 1024 * 1024)));
  save(draft / "oracle.json",bytes(pinned_projection_input(request["inputs"]["oracle"])));
  save(draft / "LICENSE",bytes(pinned_projection_input(request["inputs"]["license"])));
  save(draft / "adapter.hpp",bytes(v5_root() / adapter_member));
  check(tree_hashes(draft) == freeze["materials"],"Prepared frame material differs from the signed scope");
  run({"sync","-f",draft});
  fs::rename(draft,target);
  run({"sync","-f",directory});
}

void verify_frame_dispatch(const J &batch) {
  const Path proposal = batch["proposal"].asString(), parent = batch["parent"].asString();
  const auto report = preflight_frame_execution(parent,batch["parent_sha256"].asString(),proposal,
                                                 batch["proposal_sha256"].asString());
  check(dump(plan_frame_execution(report,parent,proposal,batch["launch_identity"],batch["started_at"].asInt64())) ==
        dump(batch),"Frozen frame job or launch authority changed");
}

std::vector<Path> frame_qualification_mounts(const J &batch, const Path &work) {
  const auto scope = work.parent_path();
  const auto pin = batch["proposal_sha256"].asString();
  return {scope / "frame-material", scope / "request.json", frame_worker_receipt_path(pin),
          runs / (".v5-family-" + pin + "-reservation.json")};
}

void qualify_frame_metadata(const J &batch, const std::string &name, const Path &work, const Path &out) {
  const auto scope = work.parent_path(), material = scope / "frame-material";
  const auto &freeze = batch["freeze"], &identity = batch["launch_identity"];
  const auto receipt = frame_worker_receipt_path(batch["proposal_sha256"].asString());
  const auto worker = load(receipt);
  check(digest(receipt) == identity["worker_receipt_sha256"].asString() &&
        worker["worker_sha256"] == digest("/proc/self/exe") &&
        worker["compiler_sha256"] == digest("/usr/bin/g++-15") &&
        load(scope / "request.json") == object({{"identity",identity},{"started_at",batch["started_at"]}}) &&
        load(runs / ("." + scope.filename().string() + "-reservation.json")) ==
            object({{"queue_root",scope.string()},{"identity",identity}}) &&
        tree_hashes(material) == freeze["materials"],"Frame worker crossed the pinned terminal scope or input material");
  const auto &deps = freeze["dependency_pins"];
  check(digest("/usr/lib/libc.so.6") == deps["libc.so.6"].asString() &&
        digest("/usr/lib/ld-linux-x86-64.so.2") == deps["loader"].asString(),
        "Frame worker runtime closure changed");
  const auto &candidate = batch["candidates"][name];
  const auto field = candidate["oracle_field"].asString(), symbol = candidate["symbol"].asString();
  const bool declared = field == "declared_size";
  check(declared ? symbol == "ZSTD_getFrameContentSize" :
        field == "compressed_extent" && symbol == "ZSTD_findFrameCompressedSize","Crossed frame adapter and oracle field");
  const auto cases = load(material / "oracle.json")["cases"];
  save(out / "probe.cpp",frame_driver(cases,declared ? "DeclaredFrameSize" : "CompressedFrameExtent"));
  const auto program = probe_program(out / "program");
  run({"/usr/bin/g++-15","-std=c++20","-O1","-I",material,out / "probe.cpp",
       material / "runtime" / soname,"-Wl,--as-needed,-rpath,/opt/brick-frame","-o",program},
      {.seconds=8,.max_output_bytes=65536});
  const auto dynamic = run({"readelf","-dW",program},{.seconds=4,.max_output_bytes=65536});
  check(dynamic.find("[libzstd.so.1]") != dynamic.npos &&
        dynamic.find("[/opt/brick-frame]") != dynamic.npos,"Frame probe linked an unexpected native library");
  const auto symbols = run({"readelf","--dyn-syms","-W",program},{.seconds=4,.max_output_bytes=65536});
  check(symbols.find(" " + symbol + "\n") != symbols.npos &&
        symbols.find(declared ? " ZSTD_findFrameCompressedSize\n" : " ZSTD_getFrameContentSize\n") == symbols.npos &&
        (symbols.find(" ZSTD_isError\n") != symbols.npos) == !declared,
        "Frame probe references functions outside its approved operation");
  auto sandboxed = sandbox(program,{});
  sandboxed.insert(sandboxed.end()-1,{"--ro-bind",(material / "runtime").string(),private_runtime,"--"});
  auto resolve = sandboxed;
  resolve.pop_back();
  append(resolve,{"/usr/lib/ld-linux-x86-64.so.2","--list","/probe"});
  const auto resolved = run(resolve,{.seconds=4,.max_output_bytes=65536});
  check(resolved.find("libzstd.so.1 => /opt/brick-frame/libzstd.so.1") != resolved.npos &&
        (resolved.find("libc.so.6 => /usr/lib/libc.so.6") != resolved.npos ||
         resolved.find("libc.so.6 => /lib/libc.so.6") != resolved.npos ||
         resolved.find("libc.so.6 => /lib64/libc.so.6") != resolved.npos),
        "Frame probe loader crossed the signed runtime closure");
  const auto observed = execute(sandboxed,{.seconds=4,.probe_limits=true,.max_output_bytes=65536});
  save(out / "observed.txt",observed.out);
  save(out / "probe.stderr",observed.err);
  save(out / "resolved-runtime.txt",resolved);
  auto expected = std::string{};
  for (const auto &row : cases) {
    const auto &value = row[field];
    expected += value["status"].asString() + " " + std::to_string(value["bytes"].asUInt64()) + " 1\n";
  }
  const std::string guards = "guard 4096-admitted 4097-refused 16-skippable-refused 0-calls\n";
  save(out / "expected.txt",expected + guards);
  const bool passed = observed.status == 0 && observed.out == expected + guards;
  const auto result = object({{"schema","unllm.frame-metadata-standalone-result/1"},
      {"disposition",passed ? "standalone-verified" : "standalone-mismatch"},
      {"symbol",symbol},{"oracle_field",field},{"oracle_sha256",freeze["materials"]["oracle.json"]},
      {"runtime_sha256",freeze["materials"]["runtime/libzstd.so.1"]},{"worker_sha256",worker["worker_sha256"]},
      {"adapter_sha256",freeze["materials"]["adapter.hpp"]},{"program_sha256",digest(program)},
      {"declared_cases",cases.size()},{"reference_cases_passed",passed ? cases.size() : 0u},
      {"probe_exit",observed.status},{"guard_controls_passed",observed.out.ends_with(guards)},
      {"ordinary_qualified",false},{"staged",false},{"production_activation",false}});
  write(out / "standalone.json",result);
  write(out / "result.json",result);
}
} // namespace v5
