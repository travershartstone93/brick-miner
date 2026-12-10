#include "program_campaign.hpp"
#include "../relational/cohort_history.hpp"
#include <QLockFile>
#include <QSaveFile>
#include <chrono>
#include <iostream>
#include <regex>

namespace miner {
namespace {
J pin(const Path &p) {
  return object({{"path", p.string()}, {"sha256", sha(bytes(p))}});
}
Path checked(const J &record, std::uintmax_t max = 96 * 1024 * 1024) {
  Path path = record["path"].asString();
  check(path.is_absolute() && fs::is_regular_file(path) &&
            fs::file_size(path) <= max && pin(path) == record,
        "Missing or crossed campaign artifact: " + path.string());
  return path;
}
Path companion(const J &ref, const std::string &name) {
  const auto file = fs::canonical("/proc/self/exe").parent_path() / name;
  check(fs::is_regular_file(file) && !fs::is_symlink(file) &&
            pin(file)["sha256"] == ref["sha256"],
        "Missing or altered installed companion: " + name);
  return file;
}
void require_discovery_scope(const J &source) {
  const auto registry = root / "v5" / "family-launch-authorities.json";
  check(fs::is_regular_file(registry) && !fs::is_symlink(registry),
        "Missing trusted source registry");
  const auto approvals = load(registry)["approvals"];
  const auto policy = source["policy"]["sha256"].asString();
  const auto resolver = source["tool"]["sha256"].asString();
  const auto pair = sha("source-discovery/1 " + policy + " " + resolver);
  const auto entry =
      approvals.isMember(pair) ? approvals[pair] : approvals[policy];
  check(entry["kind"] == "program-source-discovery" &&
            entry["resolver_sha256"] == source["tool"]["sha256"],
        "Source discovery policy and installed resolver have no matching "
        "authorization");
}
void publish(const Path &path, const std::string &data, bool immutable = true) {
  check(!fs::is_symlink(path), "Refusing a symlinked campaign receipt");
  if (immutable && fs::exists(path)) {
    check(fs::is_regular_file(path) && bytes(path) == data,
          "Existing campaign output changed: " + path.string());
    return;
  }
  QSaveFile file(QString::fromStdString(path.string()));
  file.setDirectWriteFallback(false);
  check(file.open(QIODevice::WriteOnly) &&
            file.write(data.data(), data.size()) ==
                static_cast<qint64>(data.size()) &&
            file.commit(),
        "Cannot commit campaign evidence: " + path.string());
}
J materialize(J entry, const J &spec, const Path &dir) {
  const auto reference = checked(entry["reference"]);
  const auto params = checked(entry["native_build"]);
  J build = load(params);
  check(build["schema"] == "unllm.standard-native-build/1" &&
            build["reference"] == entry["reference"],
        "Crossed source-derived standard reference");
  for (const auto field : {"file_transport", "selector", "file_main"}) {
    check(!build.isMember(field) || build[field] == spec["assets"][field],
          "Source attempted to replace transport");
    const std::map<std::string, std::string> files{
        {"file_transport", "native_file.cpp"},
        {"selector", "native_selector.cpp"},
        {"file_main", "file_main.cpp"}};
    const auto asset = root / "v5" / "standard" / files.at(field);
    check(pin(asset)["sha256"] == spec["assets"][field]["sha256"],
          "Transport differs from installed native source");
    (void)checked(spec["assets"][field]);
    build[field] = spec["assets"][field];
  }
  const auto build_file = dir / "native-build.json";
  publish(build_file, dump(build));
  entry["native_build"] = pin(build_file);
  const auto builder = companion(spec["tool"], "v5-standard-native-parts");
  const Path output = dir / "parts", manifest = output / "parts.json",
             seal = dir / "parts-seal.json";
  if (!fs::exists(seal)) {
    if (fs::exists(output)) {
      check(fs::is_directory(output) && !fs::is_symlink(output),
            "Invalid partial native build");
      const auto stamp =
          std::chrono::system_clock::now().time_since_epoch().count();
      fs::rename(output, dir / ("interrupted-parts-" + std::to_string(stamp)));
    }
    RunOptions opts;
    opts.wall_ms = 1800000;
    opts.seconds = 1800;
    opts.max_output_bytes = 1048576;
    auto child = execute({builder, build_file,
                          entry["native_build"]["sha256"].asString(), output},
                         opts);
    publish(dir / "last-native-build.stderr", child.err, false);
    check(child.status == 0 && !child.timed_out,
          "Source-native materialization failed; see " +
              (dir / "last-native-build.stderr").string());
  }
  const auto record = pin(manifest);
  if (fs::exists(seal))
    check(load(seal) == record, "Native materialization receipt changed");
  const auto parts = load(manifest);
  check(parts["schema"] == "unllm.standard-native-parts/1" &&
            parts["plan_sha256"] == entry["native_build"]["sha256"] &&
            parts["reference"] == entry["reference"] &&
            parts["candidate_executions"] == 0,
        "Native source or ABI crossed the campaign");
  std::set<std::string> libraries;
  for (const auto &row : parts["declarations"])
    if (row["disposition"] == "linked_native_component") {
      (void)checked(row["program"]);
      (void)checked(row["service"]);
      // Every published library path is checked, including forward-linked
      // files.
      const auto path = row["library"]["path"].asString();
      if (libraries.insert(path).second)
        (void)checked(row["library"]);
    }
  publish(seal, dump(record));
  entry["parts"] = record;
  return entry;
}
J discovery_identity(const J &report) {
  J items = array();
  for (const auto &project : report["projects"]) {
    const auto &src = project["source"];
    J rec = object({{"row", project["row"]}, {"status", project["status"]}});
    if (src.isObject())
      for (const auto field : {"archive", "binary", "signature", "recipe",
                               "release", "signer", "archive_root"})
        rec[field] = src[field];
    items.append(rec);
  }
  return object({{"policy", report["plan"]},
                 {"selected", items},
                 {"fragment", report["mine_corpus_sources"]}});
}
J run_phase(const Path &dir, const std::string &slot, const Path &tool,
            const J &input, const std::string &result_name,
            const Strings &before_input = {}, const Strings &after_output = {}) {
  const auto out = dir / slot, manifest = out / result_name,
             seal = dir / (slot + "-seal.json");
  const auto artifact = checked(input, 128 * 1024 * 1024);
  auto provenance = object({{"tool", pin(tool)}, {"input", input}});
  if (!before_input.empty() || !after_output.empty()) {
    provenance["command_prefix"] = string_array(before_input);
    provenance["command_suffix"] = string_array(after_output);
  }
  if (fs::exists(seal)) {
    auto old = load(seal);
    check(old["origin"] == provenance && old["output"] == pin(manifest),
          "Crossed or changed campaign phase " + slot);
    return old["output"];
  }
  if (fs::exists(out)) {
    check(fs::is_directory(out) && !fs::is_symlink(out),
          "Invalid interrupted preparation");
    auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
    fs::rename(out,
               dir / ("interrupted-" + slot + "-" + std::to_string(stamp)));
  }
  RunOptions opts;
  opts.wall_ms = 3600000;
  opts.seconds = 3600;
  opts.own_process_group = true;
  opts.max_output_bytes = 4 * 1024 * 1024;
  Strings command{tool};
  append(command, before_input);
  append(command, {artifact, input["sha256"].asString(), out});
  append(command, after_output);
  auto child = execute(command, opts);
  publish(dir / (slot + "-latest.stderr"), child.err, false);
  check(child.status == 0 && !child.timed_out && !child.output_exhausted,
        "Source preparation failed at " + slot + "; inspect its saved stderr");
  auto output = pin(manifest);
  publish(seal, dump(object({{"origin", provenance}, {"output", output}})));
  return output;
}
J relational_sources(const J &recipe, const Path &dir,
                     const Path &frozen_registry, const J &baseline) {
  const auto registry = pin(frozen_registry);
  const auto census = run_phase(
      dir, "relational-census",
      companion(recipe["census_tool"], "v5-relational-program-census"),
      registry, "census.json");
  const auto sites = load(checked(census));
  check(sites["schema"] == "unllm.native-relational-program-census/1" &&
            sites["discovery"] == registry,
        "Crossed relational discovery");
  auto material_plan = recipe["build_policy"];
  check(material_plan.isObject() && !material_plan.isMember("census") &&
            !material_plan.isMember("projects"),
        "Materialization policy cannot supply a roster");
  material_plan["census"] = census;
  auto references = object();
  for (const auto &project : sites["projects"]) {
    auto package = project["package"].asString();
    check(std::regex_match(package, std::regex("[a-z][a-z0-9+.-]{0,79}")),
          "Invalid source package name");
    auto ref = recipe["reference_policy"];
    check(ref.isObject() && !ref.isMember("package") &&
              !ref.isMember("registry") && !ref.isMember("census") &&
              !ref.isMember("declarations"),
          "Reference policy cannot supply a roster");
    ref["registry"] = registry;
    ref["census"] = census;
    ref["package"] = package;
    auto reffile = dir / ("relational-" + package + "-reference-policy.json");
    publish(reffile, dump(ref));
    references[package] = run_phase(
        dir, "relational-" + package + "-reference",
        companion(recipe["reference_tool"], "v5-relational-source-evidence"),
        pin(reffile), "source.json");
  }
  if (material_plan.isMember("cohort_history")) {
    material_plan["selection_references"] = array();
    for (const auto &ref : references)
      material_plan["selection_references"].append(ref);
  }
  auto buildfile = dir / "relational-build-policy.json";
  publish(buildfile, dump(material_plan));
  auto parts =
      run_phase(dir, "relational-parts",
                companion(recipe["builder"], "v5-build-relational-parts"),
                pin(buildfile), "parts.json");
  auto built = load(checked(parts));
  check(built["schema"] == "unllm.native-sql-materialization/1" &&
            built["census"] == census && built["qualification_credit"] == 0,
        "Crossed relational parts");
  J entries = array();
  for (const auto &project : sites["projects"]) {
    const auto package = project["package"].asString();
    const auto &evidence = references[package];
    auto entry = object({{"kind", "native_relational_census"},
                         {"package", package},
                         {"manifest", census},
                         {"materialization", parts},
                         {"source_reference", evidence}});
    if (recipe.isMember("original_tool")) {
      auto excluded = recipe["reference_policy"]["reserved_members"];
      if (excluded.isNull()) {
        const auto empty = dir / "empty-regression-reserve.json";
        publish(empty, dump(object({{"schema", "unllm.held-regression-member-commitments/1"},
                                    {"identity", "sha256(archive-relative UTF-8 path)"},
                                    {"excluded", array()}})));
        excluded = pin(empty);
      }
      const Path package_root = baseline["path"].asString();
      auto manifest = pin(package_root / "manifest.json");
      check(manifest["sha256"] == baseline["sha256"], "Crossed comparison catalog");
      const auto &projects = built["projects"];
      check(projects.size() == 1 && projects[0]["package"] == package,
            "Unexpected source for original SQL reference");
      auto policy = object({{"schema", "unllm.duckdb-original-reference-plan/1"},
                            {"materialization", parts}, {"source_reference", evidence},
                            {"active_catalog", manifest}, {"exclusions", excluded},
                            {"worker", projects[0]["original_reference_worker"]},
                            {"sampling_seed", material_plan["ranking_seed"]},
                            {"max_profiles_per_part", 3}, {"max_grid_rows", 27},
                            {"max_worker_processes", 132}});
      const auto file = dir / ("relational-" + package + "-original-policy.json");
      publish(file, dump(policy));
      entry["original_reference"] = run_phase(
          dir, "relational-" + package + "-original",
          companion(recipe["original_tool"], "v5-relational-original"), pin(file), "reference.json");
    }
    entries.append(entry);
  }
  return entries;
}
J postgres_sources(const J &recipe, const Path &dir, const Path &frozen_registry,
                   const J &baseline, const J &selected) {
  auto registry = pin(frozen_registry);
  auto census =
      run_phase(dir, "postgres-census",
                companion(recipe["census_tool"], "v5-pg-program-census"),
                registry, "census.json");
  auto report = load(checked(census));
  check(report["schema"] == "unllm.pg-source-materialization/1" &&
            report["registry_sha256"] == registry["sha256"],
        "PostgreSQL discovery crossed the source registry");
  J entries = array();
  for (const auto &evidence : report["projects"]) {
    auto pass =
        object({{"path", evidence["path"]}, {"sha256", evidence["sha256"]}});
    auto source = load(checked(pass));
    auto package = source["package"].asString();
    check(std::regex_match(package, std::regex("[a-z][a-z0-9+.-]{0,79}")),
          "Invalid native package");
    auto build = recipe["build_policy"];
    check(build.isObject() && !build.isMember("census") &&
              !build.isMember("declarations"),
          "Native build policy cannot supply a roster");
    build["census"] = pass;
    const auto prefix = "postgres-" + package;
    auto build_plan = dir / (prefix + "-native-policy.json");
    publish(build_plan, dump(build));
    auto material =
        run_phase(dir, prefix + "-parts",
                  companion(recipe["builder"], "v5-build-pg-native-parts"),
                  pin(build_plan), "parts.json");
    auto native = load(checked(material));
    check(native["census"] == pass && native["source"] == source["source"],
          "Crossed native program release");
    auto witness = object({{"schema", "unllm.pg-source-witness-plan/1"},
                           {"phase", "public"},
                           {"materialization", material}});
    auto witness_plan = dir / (prefix + "-witness-policy.json");
    publish(witness_plan, dump(witness));
    auto cases =
        run_phase(dir, prefix + "-source-cases",
                  companion(recipe["witness_tool"], "v5-pg-source-witnesses"),
                  pin(witness_plan), "witnesses.json");
    auto entry = object({{"kind", "native_postgres_parts"},
                         {"package", package},
                         {"registry", registry},
                         {"manifest", pass},
                         {"materialization", material},
                         {"source_witnesses", cases}});
    if (recipe.isMember("original_tool")) {
      auto literals = load(checked(cases));
      auto direct_rows = array();
      for (const auto &row : literals["witnesses"])
        if (!row.isMember("derivation")) direct_rows.append(row);
      literals["witnesses"] = direct_rows;
      const auto direct = dir / (prefix + "-published-examples.json");
      publish(direct, dump(literals));
      auto original = object({{"schema", "unllm.original-pg-policy/1"},
                              {"registry", registry}, {"inventory", pass},
                              {"materialization", material}, {"pg_literal_witnesses", pin(direct)},
                              {"baseline", baseline}, {"datum_header", pin(root / "v5/relational/pg_values.hpp")}});
      const auto &prior = recipe["history"];
      for (const auto &name : prior.getMemberNames()) {
        check(name == "prior_reference" || name == "prior_gmp_overlap" || name == "prior_development",
              "Unknown original PostgreSQL history source");
        (void)checked(prior[name]);
        original[name] = prior[name];
      }
      for (const auto &peer : selected) {
        if (peer["kind"] != "native_relational_census" || peer["package"] != "duckdb") continue;
        const auto handoff = dir / "relational-duckdb-published-handoff.json";
        publish(handoff, dump(object({{"schema", "unllm.relational-source-reference-handoff/1"},
             {"stage", "source_preflight_passed_native_execution_pending"}, {"manifest", peer["source_reference"]}})));
        original["duckdb_handoff"] = pin(handoff);
      }
      const auto file = dir / (prefix + "-original-policy.json");
      publish(file, dump(original));
      const auto seed = std::to_string(std::stoull(sha(build["ranking_seed"].asString()).substr(0, 12), nullptr, 16));
      auto ledger = run_phase(dir, prefix + "-original", companion(recipe["original_tool"], "v5-relational-reference"),
                              pin(file), "ledger.json", {"original-pg"}, {seed});
      entry["original_reference"] = object({{"ledger", ledger}, {"reference", pin(dir / (prefix + "-original") / "reference.json")},
                                            {"policy", pin(file)}});
    }
    entries.append(entry);
  }
  return entries;
}
J expand_request(const J &request) {
  check(request["production_activation"] == false &&
            request["profiles"].isObject() && !request["profiles"].empty() &&
            !request.isMember("sources") && !request.isMember("candidates"),
        "Unsupported source mining request");
  const auto bin = fs::canonical("/proc/self/exe").parent_path();
  const auto installed = [&](const char *n) { return pin(bin / n); };
  const auto policy = checked(request["source_policy"]);
  const auto qualification = load(checked(request["qualification_policy"]));
  check(qualification["schema"] == "unllm.corpus-mining-plan/1" &&
            !qualification.isMember("sources") &&
            qualification["acceptance"]["production_activation"] == false,
        "Qualification policy must leave discovery to the miner");
  auto spec = object(
      {{"schema", "unllm.source-campaign/1"},
       {"production_activation", false},
       {"qualification", qualification},
       {"discovery",
        object({{"policy", pin(policy)},
                {"tool", installed("v5-program-source-followthrough")}})}});
  if (request.isMember("cache_root"))
    spec["discovery"]["cache_root"] = request["cache_root"];
  unsigned bound = request["max_parts_per_source"].asUInt();
  const auto seed = request["sampling_seed"].asString();
  check(bound > 0 && bound <= 1100 && !seed.empty() && seed.size() <= 128,
        "Invalid source preparation budget");
  const auto compiler = pin(fs::canonical("/usr/bin/g++-15")),
             copy = pin(fs::canonical("/usr/bin/objcopy"));
  const auto rel = root / "v5/relational";
  const auto driver = pin(root / "v5/standard/file_main.cpp")["sha256"];
  for (const auto &family : request["profiles"].getMemberNames()) {
    const auto &config = request["profiles"][family];
    if (family == "registered_sql_factories") {
      check(config.isObject() && config.isMember("partition"),
            "Registered SQL reference partition required");
      (void)checked(config["partition"]);
      auto reference = object(
          {{"schema", "unllm.relational-source-plan/1"},
           {"partition", config["partition"]},
           {"phase", "full"},
           {"suites",
            array({"test/sql/function/", "extension/core_functions/"})}});
      if (config.isMember("reserved_members")) {
        (void)checked(config["reserved_members"]);
        reference["reserved_members"] = config["reserved_members"];
      }
      auto build =
          object({{"schema", "unllm.materialize-native-relational/1"},
                  {"ranking_seed", seed},
                  {"budget", std::min(bound, 700u)},
                  {"compiler", compiler},
                  {"objcopy", copy},
                  {"nm", pin(fs::canonical("/usr/bin/nm"))},
                  {"service_source", pin(rel / "file_service.cpp")["sha256"]},
                  {"factory_source", pin(rel / "factory.cpp")["sha256"]},
                  {"driver_source", driver}});
      for (const auto &name : {"worker.cpp", "types.cpp", "types.hpp"})
        build["original_reference_sources"][name] = pin(rel / "original" / name)["sha256"];
      auto history = array();
      for (const auto &reserved : qualification["reserved_evidence"])
        if (load(checked(reserved, 16 * 1024 * 1024))["schema"] == cohort::schema)
          history.append(reserved);
      if (!history.empty()) {
        build["cohort_history"] = history;
        build["qualification_baseline"] = qualification["qualification_baseline"];
        build["comparison_catalogs"] = qualification["comparison_catalogs"];
      }
      spec["native_relational"] = object(
          {{"census_tool", installed("v5-relational-program-census")},
           {"builder", installed("v5-build-relational-parts")},
           {"reference_tool", installed("v5-relational-source-evidence")},
           {"original_tool", installed("v5-relational-original")},
           {"build_policy", build},
           {"reference_policy", reference}});
    } else if (family == "signed_sql_bitcode") {
      check(config.isObject(), "Invalid native bitcode profile");
      for (const auto &name : config.getMemberNames())
        check(name == "original_engine" || name == "history",
              "Native bitcode roster comes from the signed source catalog");
      J assets = object();
      for (const auto &source :
           {"pg_abi.hpp", "pg_values.hpp", "pg_extended.hpp", "pg_memory.cpp",
            "pg_file.cpp"})
        assets[source] = pin(rel / source)["sha256"];
      auto tools = object({{"compiler", compiler},
                           {"objcopy", copy},
                           {"llc", pin(fs::canonical("/usr/bin/llc"))},
                           {"opt", pin(fs::canonical("/usr/bin/opt"))}});
      auto build = object({{"schema", "unllm.materialize-native-postgresql/1"},
                           {"ranking_seed", seed},
                           {"budget", bound},
                           {"sources", assets},
                           {"tools", tools},
                           {"driver_source", driver}});
      spec["native_postgresql"] =
          object({{"census_tool", installed("v5-pg-program-census")},
                  {"builder", installed("v5-build-pg-native-parts")},
                  {"witness_tool", installed("v5-pg-source-witnesses")},
                  {"build_policy", build}});
      if (config.get("original_engine", false).asBool()) {
        spec["native_postgresql"]["original_tool"] = installed("v5-relational-reference");
        spec["native_postgresql"]["history"] = config.get("history", object());
      } else check(!config.isMember("history"), "Reference history requires the original engine");
    } else
      throw std::runtime_error("Uninstalled source profile: " + family);
  }
  return spec;
}
} // namespace
J prepare_relational_from_discovery(const J &request, const J &discovery,
                                    const Path &output) {
  const auto raw = load(checked(request, 4 * 1024 * 1024));
  const auto &profiles = raw["profiles"];
  check(raw["schema"] == "unllm.program-mining-request/1" &&
            profiles.isObject() && profiles.size() == 1 &&
            profiles.isMember("registered_sql_factories") &&
            profiles["registered_sql_factories"].isMember("reserved_members"),
        "Offline relational preparation needs a single reserved-member-aware source profile");
  const auto spec = expand_request(raw);
  const auto registry = checked(discovery, 32 * 1024 * 1024);
  const auto report = load(registry);
  check(report["schema"] == "unllm.program-source-followthrough/1" &&
            report["plan"] == spec["discovery"]["policy"] &&
            report["target_executions"] == 0 && report["qualified"] == 0 &&
            report["projects"].isArray(),
        "Sealed selection crosses the discovery policy or source-only scope");
  auto plan = spec["qualification"];
  check_corpus(output);
  fs::create_directories(output);
  QLockFile lock(QString::fromStdString((output / ".source.lock").string()));
  lock.setStaleLockTime(0);
  check(lock.tryLock(3000), "Another process owns the relational preparation");
  publish(output / "resolved-campaign.json", dump(spec));
  publish(output / "source-inputs.json",
          dump(object({{"request", request}, {"discovery", discovery}})));
  plan["sources"] = relational_sources(spec["native_relational"], output,
                                        registry, plan["qualification_baseline"]);
  check(!plan["sources"].empty(), "Sealed selection yields no registered SQL source");
  const auto derived = output / "qualification-plan.json";
  publish(derived, dump(plan));
  const auto receipt = object({{"schema", "unllm.relational-offline-preparation/1"},
                               {"request", request}, {"discovery", discovery},
                               {"plan", pin(derived)}, {"candidate_attempts", 0},
                               {"production_activation", false}});
  publish(output / "preparation.json", dump(receipt));
  return receipt;
}

std::pair<Path, std::string> prepare_source_campaign(const Path &file,
                                                     const std::string &digest,
                                                     bool offline) {
  check(fs::is_regular_file(file) && fs::file_size(file) <= 4 * 1024 * 1024 &&
            sha(bytes(file)) == digest,
        "Campaign plan pin mismatch");
  const auto raw = load(file);
  const auto spec = raw["schema"] == "unllm.program-mining-request/1"
                        ? expand_request(raw)
                        : raw;
  check(spec["schema"] == "unllm.source-campaign/1" &&
            spec["production_activation"] == false,
        "Unsupported campaign");
  auto plan = spec["qualification"];
  check(plan["schema"] == "unllm.corpus-mining-plan/1" &&
            !plan.isMember("sources") &&
            plan["acceptance"]["production_activation"] == false,
        "Campaign must discover its source roster");
  require_discovery_scope(spec["discovery"]);
  const auto resolver = companion(spec["discovery"]["tool"],
                                  "v5-program-source-followthrough"),
             policy = checked(spec["discovery"]["policy"]);
  const auto directory = runs / ("v5-source-campaign-" + digest);
  check_corpus(directory);
  fs::create_directories(directory);
  QLockFile lock(QString::fromStdString((directory / ".source.lock").string()));
  lock.setStaleLockTime(0);
  check(lock.tryLock(3000), "Another process owns the source campaign");
  publish(directory / "resolved-campaign.json", dump(spec));
  const auto cache = spec["discovery"].isMember("cache_root")
                         ? Path(spec["discovery"]["cache_root"].asString())
                         : directory / "release-cache";
  check(cache.is_absolute() && !fs::is_symlink(cache) &&
            fs::weakly_canonical(cache) == cache,
        "Source object cache needs a canonical directory");
  check_corpus(cache);
  Strings argv{resolver, policy,
               spec["discovery"]["policy"]["sha256"].asString(), cache};
  if (offline)
    argv.push_back("--offline");
  RunOptions opts;
  opts.wall_ms = 3600000;
  opts.seconds = 3600;
  opts.max_output_bytes = 32 * 1024 * 1024;
  auto child = execute(argv, opts);
  publish(directory / "last-discovery.stderr", child.err, false);
  check((child.status == 0 || child.status == 2) && !child.timed_out &&
            !child.output_exhausted && !child.out.empty(),
        "Release discovery failed; see " +
            (directory / "last-discovery.stderr").string());
  const auto report = parse(child.out);
  check(report["target_executions"] == 0 && report["qualified"] == 0 &&
            report["projects"].isArray(),
        "Unexpected source discovery receipt");
  const auto fragment = checked(report["mine_corpus_sources"]);
  auto sources = load(fragment);
  check(sources.isArray() && sources.size() <= 64, "Invalid source fragment");
  const auto source_receipt = directory / "discovery-first.json";
  if (!fs::exists(source_receipt))
    publish(source_receipt, child.out);
  check(discovery_identity(load(source_receipt)) == discovery_identity(report),
        "Source discovery changed since first preparation");
  publish(directory / "discovery-latest.json", child.out, false);
  J selected = array(), dispositions = array();
  for (auto entry : sources) {
    const std::string kind = entry["kind"].asString();
    std::string action = "source_profile_forwarded";
    if (kind == "standard_program_reference" &&
        spec.isMember("standard_native")) {
      const auto native_dir =
          directory / ("native-" + entry["reference"]["sha256"].asString());
      check(std::regex_match(entry["reference"]["sha256"].asString(),
                             std::regex("[0-9a-f]{64}")),
            "Invalid derived reference identity");
      fs::create_directories(native_dir);
      entry = materialize(entry, spec["standard_native"], native_dir);
      action = "source_native_parts_built";
    }
    if (kind == "gnumeric_boxed_source" && !entry.isMember("runtime") &&
        spec.isMember("runtime_capsules")) {
      const auto opportunity = load(checked(entry["opportunity"]));
      const auto source_hash = opportunity["source"]["sha256"].asString();
      const auto reference = load(checked(entry["reference_handoff"]));
      check(source_hash.size() == 64 &&
                reference["source_archive_sha256"] == source_hash,
            "Boxed source/reference mismatch");
      for (const auto &capsule : spec["runtime_capsules"])
        if (capsule["source_sha256"] == source_hash) {
          check(!entry.isMember("runtime"), "Ambiguous runtime capsule");
          (void)checked(capsule["runtime"]);
          entry["runtime"] = capsule["runtime"];
          entry["dependency_archives"] = capsule["dependency_archives"];
          action = "signed_runtime_reused_by_exact_source";
        }
    }
    dispositions.append(object(
        {{"kind", kind}, {"package", entry["package"]}, {"action", action}}));
    selected.append(entry);
  }
  if (spec.isMember("native_relational")) {
    for (const auto &entry : relational_sources(spec["native_relational"],
                                                directory, source_receipt, plan["qualification_baseline"])) {
      selected.append(entry);
      dispositions.append(
          object({{"kind", entry["kind"]},
                  {"package", entry["package"]},
                  {"action",
                   "native_relational_source_evidence_and_parts_generated"}}));
    }
  }
  if (spec.isMember("native_postgresql")) {
    for (const auto &entry : postgres_sources(spec["native_postgresql"],
                                              directory, source_receipt, plan["qualification_baseline"], selected)) {
      selected.append(entry);
      dispositions.append(object(
          {{"kind", entry["kind"]},
           {"package", entry["package"]},
           {"action", "signed_bitcode_parts_and_source_witnesses_generated"}}));
    }
  }
  plan["sources"] = selected;
  const auto derived = directory / "qualification-plan.json";
  publish(derived, dump(plan));
  publish(directory / "preparation.json",
          dump(object({{"schema", "unllm.source-campaign-preparation/1"},
                       {"campaign_sha256", digest},
                       {"registry_policy", spec["discovery"]["policy"]},
                       {"source_fragment", pin(fragment)},
                       {"derived_plan", pin(derived)},
                       {"dispositions", dispositions},
                       {"candidate_attempts", 0},
                       {"production_activation", false}})));
  std::cerr << "Source campaign prepared " << derived << " "
            << sha(bytes(derived)) << "\n";
  return {derived, sha(bytes(derived))};
}
} // namespace miner
