#include "regular_release.hpp"
#include "queue.hpp"
#include "sqlite_projection.hpp"
#include "typed_reader_import.hpp"
#include <algorithm>

namespace v5 {
namespace {
constexpr auto decision_schema = "unllm.evaluator-regular-release-candidate-decision/1";
constexpr auto route = "regular_release_candidates";
constexpr auto origin_path = "evidence/regular-release/origin.json";
constexpr auto grant_path = "evidence/regular-release/decision.json";
constexpr auto source_manifest_path = "evidence/regular-release/source-manifest.json";
constexpr auto conditional_view = "conditional-bindings.json";

J file_reference(const Path &path) {
  return object({{"path",path.string()},{"sha256",digest(path)}});
}

struct Release {
  J grant, source_manifest, producer, source_guard, guard_receipt, profile, consumer;
  Path source, profile_dir;
  std::string pin;
};

Release prepare(const Path &decision, const std::string &pin) {
  Release release;
  release.pin = pin;
  release.grant = reviewed_release_decision(decision,pin,route,decision_schema);
  const auto &grant = release.grant, &source = grant["source_catalog"];
  release.source = source["path"].asString();
  check_corpus(release.source);
  const auto manifest = file_reference(release.source / "manifest.json");
  check(manifest["sha256"] == source["sha256"] && grant["zstd_included"] == false &&
        grant["scope_extensions"] == array(),"Regular release crossed the approved catalog or scope");
  release.source_manifest = load(release.source / "manifest.json");
  release.producer = load(pinned_projection_input(grant["source_return"]));
  const auto evidence = load(pinned_projection_input(grant["producer_evidence"]));
  release.consumer = load(pinned_projection_input(grant["consumer_request"]));
  check(release.producer["catalog"] == source && release.producer["status"] == "verified" &&
        evidence["catalog"] == source && evidence["handoff"] == grant["source_return"] &&
        release.consumer["active"] == grant["regular_predecessor"] &&
        release.consumer["candidate"]["manifest_sha256"] == source["sha256"] &&
        release.consumer["candidate"]["file_build_profile_sha256"] == grant["source_profile"]["sha256"] &&
        release.source_manifest["bundle_sha256"] == grant["source_bundle_sha256"],
        "Regular release crossed the producer return, consumer request or bundle");
  const auto guard = release.producer["conditional_return"];
  release.source_guard = load(pinned_projection_input(guard));
  release.guard_receipt = load(pinned_projection_input(release.producer["conditional_receipt"]));
  check(release.source_guard["package"] == source["path"] && release.source_guard["manifest_sha256"] == source["sha256"] &&
        release.guard_receipt["manifest_sha256"] == source["sha256"] &&
        release.guard_receipt["lineage"] == release.source_manifest["interfaces"]["conditional_bindings"] &&
        release.source_guard["receipt_sha256"] == release.producer["conditional_receipt"]["sha256"] &&
        release.guard_receipt["production_activation"] == false,"Invalid original conditional return");
  const auto profile = pinned_projection_input(grant["source_profile"]);
  release.profile = load(profile);
  release.profile_dir = profile.parent_path();
  check(release.profile["schema"] == "unllm.file-build-profile/1" && release.profile["catalog_sha256"] == source["sha256"],
        "Regular release profile belongs to another generation");
  return release;
}

J origin(const Release &release) {
  const auto &grant = release.grant;
  return object({{"schema","unllm.regular-release-origin/1"},{"decision_sha256",release.pin},
      {"source",grant["source_catalog"]},{"source_return",grant["source_return"]},
      {"source_bundle_sha256",grant["source_bundle_sha256"]},{"producer_evidence",grant["producer_evidence"]},
      {"source_profile",grant["source_profile"]},{"regular_predecessor",grant["regular_predecessor"]},
      {"scope_extensions",array()},{"production_activation",false}});
}

J regular_manifest(const Release &release) {
  auto manifest = release.source_manifest;
  manifest["status"] = "local staged review";
  manifest["interfaces"]["regular_release_candidate"] = object({{"version","unllm.regular-release-origin/1"},
      {"origin",origin_path},{"decision",grant_path},{"decision_sha256",release.pin}});
  manifest["files"][origin_path] = sha(dump(origin(release)));
  manifest["files"][grant_path] = release.pin;
  manifest["files"][source_manifest_path] = release.grant["source_catalog"]["sha256"];
  return manifest;
}

const Path system_crypto = "/usr/lib/libcrypto.so.4";
J runtime_pins(const Release &release) {
  const auto &files = release.source_manifest["files"];
  const std::string prefix = "evidence/family-batch/digest-capsule";
  const auto &binding = release.producer["typed_reader"]["binding"];
  const auto sqlite = Path(release.producer["typed_reader"]["candidate_manifest"].asString()).parent_path().generic_string();
  const auto member = [&](const std::string &name, const J &pin) {
    check(files[name] == pin && pin.isString(),"Release runtime lacks an exact package pin: " + name);
    return object({{"member",name},{"sha256",pin}});
  };
  const auto crypto = member(prefix + "/runtime/libcrypto.so.4",digest(system_crypto));
  const auto spec = load(release.source / prefix / "proposal.json");
  for (const auto &name : spec["runtime_dependencies"].getMemberNames()) {
    const auto &dependency = spec["runtime_dependencies"][name];
    check(file_reference(dependency["path"].asString()) == dependency,"Changed installed digest dependency: " + name);
  }
  for (const auto *name : {"compiler","writer_runtime"})
    check(file_reference(release.profile[name]["path"].asString()) == release.profile[name],"Changed release profile runtime");
  return object({{"crypto",crypto},{"installed_crypto",file_reference(system_crypto)},{"crypto_dependencies",spec["runtime_dependencies"]},
      {"typed_sqlite_adapter",member(sqlite + "/" + binding["library"].asString(),binding["library_sha256"])},
      {"typed_sqlite_runtime",member(sqlite + "/runtime/lib/libsqlite3.so.0",binding["sqlite_runtime_sha256"])},
      {"profile_writer_runtime",release.profile["writer_runtime"]},{"compiler",release.profile["compiler"]}});
}

void profile_copy(const Release &release, const Path &profile_dir, const std::string &target_pin) {
  const auto copy = [&](const J &item, bool stage) {
    const auto from = project_file(release.profile_dir,item["path"].asString());
    const auto to = profile_dir / item["path"].asString();
    if (stage) {
      const auto manifest = load(from / "manifest.json");
      auto files = tree_hashes(from);
      files.removeMember("manifest.json");
      check(file_reference(from / "manifest.json")["sha256"] == item["sha256"] && files == manifest["files"],
            "Unverified regular-generation profile endpoint");
      fs::copy(from,to,fs::copy_options::recursive);
    } else {
      check(file_reference(from)["sha256"] == item["sha256"],"Unverified regular-generation profile witness");
      save(to,bytes(from));
    }
  };
  fs::create_directory(profile_dir);
  copy(release.profile["reader_stage"],true);
  copy(release.profile["writer_stage"],true);
  copy(release.profile["reader_claim"],false);
  const auto &replay = release.profile["writer_replay"];
  for (const auto &field : replay.getMemberNames())
    copy(replay[field],false);
  auto profile = release.profile;
  profile["catalog_sha256"] = target_pin;
  write(profile_dir / "profile.json",profile);
}

J snapshot(const Release &release, const Path &package) {
  const auto tool = release.consumer["tool"].asString();
  check(file_reference(tool)["sha256"] == release.consumer["tool_sha256"],"Main's pinned snapshot executable changed");
  return parse(run({tool,"capture-catalog",package},{.seconds=12,.max_output_bytes=65536}));
}

J verify_target(const Path &package, const J &manifest, const Release &release) {
  check(manifest == regular_manifest(release) &&
        load(package / origin_path) == origin(release) &&
        file_reference(package / grant_path)["sha256"] == release.pin &&
        file_reference(package / source_manifest_path)["sha256"] == release.grant["source_catalog"]["sha256"],
        "Regular candidate changed its source inventory, origin or reviewed authority");
  auto files = tree_hashes(package);
  files.removeMember("manifest.json");
  check(files == manifest["files"],"Regular candidate files crossed their source pins");
  const auto ids = verify(release.source,release.grant["source_catalog"]["sha256"].asString());
  const auto query = load(pinned_projection_input(release.producer["typed_query"]));
  check(lookup_reviewed_typed_reader(package,digest(package / "manifest.json"),query) == array({release.producer["typed_reader"]}),
        "Regular candidate lost the scoped SQLite reader");
  return ids;
}

void reject_crossed_bundle(const Release &release, const Path &candidate, const Path &control) {
  for (const auto *name : {"manifest.json","bundle/SHA256SUMS","bundle/providers/contracts.json"})
    save(control / name,bytes(candidate / name));
  auto contract = load(control / "bundle/providers/contracts.json");
  check(!contract["providers"].empty(),"Expected a raw binding for the candidate control");
  contract["providers"][0u]["call"] = "crossed_release_control";
  write(control / "bundle/providers/contracts.json",contract);
  const auto result = execute({release.consumer["tool"].asString(),"capture-catalog",control},
                              {.seconds=12,.max_output_bytes=65536});
  check(result.status != 0 && result.err.find("bundle differs from its manifest") != result.err.npos,
        "Main's snapshot admitted the crossed bundle");
  save(control / "diagnostic.txt",result.err);
}
} // namespace

J reviewed_release_decision(const Path &path, const std::string &pin, const char *route, const char *schema) {
  const auto registry = load(v5_root() / "reviewed-release-authorities.json");
  const auto &approved = registry[route];
  check(registry["schema"] == "unllm.reviewed-release-authorities/1" && approved.isArray() &&
        std::count(approved.begin(),approved.end(),J(pin)) == 1,"No exact reviewed release authority");
  const auto decision = load(pinned_projection_input(object({{"path",path.string()},{"sha256",pin}})));
  check(decision["schema"] == schema && decision["decision"] == "approved" &&
        decision["production_activation"] == false,"Decision does not authorize isolated reviewed publication");
  return decision;
}

J verify_regular_release_catalog(const Path &package, const J &manifest) {
  const auto release = prepare(package / grant_path,manifest["interfaces"]["regular_release_candidate"]["decision_sha256"].asString());
  return verify_target(package,manifest,release);
}

J publish_regular_release_candidate(const Path &decision, const std::string &pin) {
  const auto release = prepare(decision,pin);
  const auto runtime = runtime_pins(release);
  const Path work = fresh_run("v5-regular-release"), pending = work / ".reviewed",
             returned = work / "reviewed", draft = pending / "package", package = returned / "package";
  check_queue_space(work,load(v5_root() / "sources.json")["queue_policy"]["limits"]);
  fs::create_directory(pending);
  fs::copy(release.source,draft,fs::copy_options::recursive);
  write(draft / origin_path,origin(release));
  save(draft / grant_path,bytes(decision));
  save(draft / source_manifest_path,bytes(release.source / "manifest.json"));
  const auto manifest = regular_manifest(release);
  write(draft / "manifest.json",manifest);
  const auto manifest_pin = digest(draft / "manifest.json");
  const auto ids = verify_target(draft,manifest,release);
  profile_copy(release,pending / "file-build-profile",manifest_pin);

  const auto predecessor = release.grant["regular_predecessor"];
  const auto private_pointer = work / "active", switch_pointer = work / "active.pending";
  const auto select = [&](const Path &path) {
    fs::create_directory_symlink(path,switch_pointer);
    fs::rename(switch_pointer,private_pointer);
  };
  select(predecessor["package"].asString());
  check(snapshot(release,private_pointer) == predecessor,"Regular release predecessor crossed its pinned snapshot");
  select(draft);
  const auto accepted = snapshot(release,private_pointer);
  check(accepted["manifest_sha256"] == manifest_pin && accepted["bundle_sha256"] == release.grant["source_bundle_sha256"],
        "Main's regular snapshot differs from the staged inventory");
  select(predecessor["package"].asString());
  check(snapshot(release,private_pointer) == predecessor,"Private regular snapshot rollback failed");
  reject_crossed_bundle(release,draft,work / "crossed-bundle");

  auto guard = release.source_guard;
  auto guard_receipt = release.guard_receipt;
  guard_receipt["manifest_sha256"] = manifest_pin;
  guard_receipt["source_return"] = release.producer["conditional_return"];
  guard_receipt["decision_sha256"] = pin;
  guard_receipt.removeMember("transfer_request_sha256");
  guard["package"] = package.string();
  guard["manifest_sha256"] = manifest_pin;
  guard["receipt"] = (returned / "receipt.json").string();
  guard["receipt_sha256"] = sha(dump(guard_receipt));
  guard["conditional_bindings"] = (package / conditional_view).string();
  guard["decision_sha256"] = pin;
  guard.removeMember("transfer_request_sha256");
  write(pending / "receipt.json",guard_receipt);
  write(pending / "conditional-handoff.json",guard);
  const auto catalog = object({{"path",package.string()},{"sha256",manifest_pin}});
  const auto expected_snapshot = object({{"package",package.string()},{"manifest_sha256",manifest_pin},
      {"bundle",(package / "bundle").string()},{"bundle_sha256",manifest["bundle_sha256"]}});
  const auto handoff = object({{"schema","unllm.regular-release-candidate-return/1"},{"status","verified"},
      {"catalog",catalog},{"ordinary_snapshot",expected_snapshot},{"source",release.grant["source_catalog"]},
      {"source_to_target",origin(release)},{"authority",object({{"path",decision.string()},{"sha256",pin}})},
      {"all_source_members_preserved",true},{"source_member_count",release.source_manifest["files"].size()},
      {"verified_capabilities",ids},{"runtime",runtime},{"rollback",predecessor},
      {"conditional_return",object({{"path",(returned / "conditional-handoff.json").string()},{"sha256",sha(dump(guard))}})},
      {"conditional_receipt",object({{"path",(returned / "receipt.json").string()},{"sha256",sha(dump(guard_receipt))}})},
      {"typed_query",release.producer["typed_query"]},
      {"file_build_profile",object({{"path",(returned / "file-build-profile/profile.json").string()},
          {"sha256",digest(pending / "file-build-profile/profile.json")}})},
      {"snapshot_tool",object({{"path",release.consumer["tool"]},{"sha256",release.consumer["tool_sha256"]}})},
      {"snapshot_arguments",array({"capture-catalog",package.string()})},
      {"crossed_bundle_refusal",file_reference(work / "crossed-bundle/diagnostic.txt")},{"production_activation",false}});
  write(pending / "handoff.json",handoff);
  run({"sync","-f",pending});
  fs::rename(pending,returned);
  run({"sync","-f",work});
  check(snapshot(release,package) == expected_snapshot,"Published regular snapshot differs from the checked candidate");
  return handoff;
}
} // namespace v5
