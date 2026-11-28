#include "numeric_demand.hpp"
#include "bundle.hpp"
#include "database.hpp"
#include "migration_reports.hpp"
#include "qualified_bindings.hpp"
#include "retained_import.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <sstream>

namespace v5 {
namespace {
constexpr auto reader_id = "read_json_integer_array";
constexpr auto count_id = "integer_sequence_count";
constexpr auto connector_id = "read_json_integer_array_input";
constexpr auto parent_pin = "1822836cbc91f88f4be6f49895747f59e5f65aab900d8fad09689b545b6038ff";
constexpr auto screen_pin = "49615732d242f70e523880eb27047a33ea944f42d11a4f1812f6ac516976bacc";
constexpr auto task_pin = "8e65b5f5b6e676d6821989f5e24d01ffb205b302941fc06450b7d8629fa90a2a";
constexpr auto gap_pin = "33cd3abbce99319f851f326f906ae08cd7c48ca3671cba47292e08ca6996e401";
constexpr auto handoff_pin = "7bac027510ea81e8f89d23a2b5c204bf14ddbf1d24528c2d57050f1478d0680a";
constexpr auto writer_pin = "42406e6b64ad66e2df85bbaf16034af0c8e34f8c3e767f0cd0eedfa0c6563f30";
constexpr auto compiler_pin = "7c1ff2182981fb185022a8cdd699abaab64b8ea0965e30855754dd95a6c09d15";
constexpr auto json_library = "usr/lib/libjsoncpp.so.27";
constexpr auto gcc_header = "usr/lib/gcc/x86_64-pc-linux-gnu/15.3.0/include/c++/bits/range_access.h";
constexpr auto gcc_header_pin = "d823b0c0f6614d541c77d906f151e194997d0e6c495262b189b8451006f8e4e5";
constexpr auto cxx_library = "/usr/lib/libstdc++.so.6.0.36";
constexpr auto cxx_library_pin = "8fa09826e4c4d357a956eb7268e5af77750280f777d57eeea6789e87ec4b8842";
constexpr auto package_schema = "unllm.numeric-demand-stage/1";
constexpr auto evidence_path = "evidence/numeric-demand";
constexpr auto direct_index = "evidence/numeric-demand-direct.json";
constexpr auto ordinary_index = "evidence/numeric-demand-ordinary.json";
const auto chain = array({connector_id, count_id, "write_numbers"});

J pinned(const Path &file, const std::string &pin) {
  const auto raw = bytes(file);
  check(sha(raw) == pin, "Changed numeric demand pin: " + file.string());
  return parse(raw);
}

J exact(const J &rows, const J &id) {
  J selected;
  for (const auto &row : rows)
    if (row["id"] == id) {
      check(selected.isNull(), "Ambiguous numeric demand binding: " + id.asString());
      selected = row;
    }
  check(selected.isObject(), "Missing numeric demand binding: " + id.asString());
  return selected;
}

J scoped_candidate(const J &screen, const char *source, const char *target, const char *call) {
  const auto entry = exact(screen["candidates"], source);
  check(entry["target"] == target && entry["callable"] == call &&
            entry["cache"].isObject(),
        "Numeric demand candidate differs from approved callable scope");
  return entry;
}

J signed_package(const Path &directory, const J &entry, const char *keyring) {
  fs::create_directories(directory);
  const auto &cache = entry["cache"];
  auto package = object({{"archive", cache["archive_path"]}, {"sha256", cache["archive_sha256"]},
      {"signature_sha256", cache["signature_sha256"]}, {"signer", cache["verified_signer"]},
      {"keyring", keyring}, {"files", cache["members"]}});
  save(directory / "PKGINFO", verified_runtime_package(directory, package));
  return package;
}

J verify_cxx_runtime(const Path &directory) {
  const auto runtime = object({
      {"archive", "/var/cache/pacman/pkg/libstdc++-16.2.1+r23+gd564253eb6c8-3-x86_64_v3.pkg.tar.zst"},
      {"sha256", "f0131cc45b9d5ea598b1e184d5d1d8d15fd07af8c9e9a5060bda2fe2e6d2eb98"},
      {"signature_sha256", "a8fe0421dd19d0dd152d727de4f455d9af5bfc2f365ca8017c7549bc75759f6e"},
      {"signer", "882DCFE48E2051D48E2562ABF3B607488DB35A47"},
      {"files", object({{"usr/lib/libstdc++.so.6.0.36", cxx_library_pin}})}});
  fs::create_directories(directory);
  save(directory / "PKGINFO", verified_runtime_package(directory, runtime));
  return runtime;
}

J build_context(const Path &program, const Path &dependencies, const J &json,
                bool cxx_header, const J &writer = {}) {
  J includes = object(), libraries = object();
  std::istringstream stream(bytes(dependencies));
  bool found_range = false;
  for (std::string token; stream >> token;) {
    if (token == Path("/") / gcc_header)
      found_range = true;
    if (!token.starts_with("/usr/include/json/"))
      continue;
    const auto member = token.substr(1);
    const auto pin = digest(token);
    check(pin == sha(archive_member(json, member)), "Resolved JsonCpp include differs: " + token);
    includes[token] = pin;
  }
  check(!includes.empty() && (!cxx_header || found_range), "Required compile-time dependency was not resolved");
  if (cxx_header) {
    const auto pin = digest(Path("/") / gcc_header);
    check(pin == gcc_header_pin, "Resolved std::size header differs from signed source");
    includes[std::string("/") + gcc_header] = pin;
  }
  for (const auto &[lib, pin] : std::vector<std::pair<Path, J>>{
           {Path("/") / json_library, json["files"][json_library]}, {cxx_library, cxx_library_pin},
           {"/usr/lib/libjson-c.so.5", writer}}) {
    if (pin.isNull())
      continue;
    const auto resolved = verify_linked_library(program, lib, pin);
    for (const auto &name : resolved.getMemberNames())
      libraries[name] = resolved[name];
  }
  return object({{"g++-15_sha256", compiler_pin}, {"program_sha256", digest(program)},
                 {"included_sources", includes}, {"linked_libraries", libraries}});
}

J emitted_context(const Path &directory, const Path &program, const J &json,
                  bool count, const J &writer) {
  std::set<std::string> modules;
  for (const auto &helper : load(directory / "components/helpers.json"))
    for (const auto &module : helper["packages"])
      modules.insert(module.asString());
  Strings dependencies = {"g++-15", "-std=c++17", "-fPIC", "-O1", "-M",
      "-I", directory / "bricks", directory / "main.cpp"};
  append(dependencies, flags({modules.begin(), modules.end()}));
  const auto evidence = directory / "dependencies.d";
  save(evidence, run(dependencies));
  return build_context(program, evidence, json, count, writer);
}

J requirement(const J &id) {
  return spec_for("application/json", "application/json",
      object({{"outcome", id}, {"parameters", object()}, {"uncovered", array()}}));
}

J removal(const Files &bundle, const Path &work, const J &row) {
  const auto cut = work / "bundle";
  write_tree(cut, remove_binding(bundle, row));
  const auto report = plan(cut, requirement(count_id), work);
  check(report["clarifications"].empty() && report["interpretation_errors"].empty() &&
            std::none_of(report["providers"].begin(), report["providers"].end(), [](const J &entry) {
              return entry["status"] == "complete";
            }), "Exact binding removal still delivered a count program: " + row["id"].asString());
  return object({{"removed_sha256", compact_hash(row)}, {"report_sha256", sha(dump(report))},
                 {"delivered", false}});
}

J annotation(bool reader, const J &description) {
  J claims = object();
  for (const auto *key : {"preconditions", "postconditions", "effects", "refinements",
                          "formal_predicates", "mathematical_properties", "invariants",
                          "state_protocol", "ownership", "concurrency", "thread_affinity",
                          "upstream_usage", "specification_question"})
    claims[key] = object({{"status", "unknown"}, {"detail", "Unmeasured in this trial."}, {"evidence", array()}});
  auto observed = [&](const char *name, const char *detail, const char *artifact) {
    claims[name] = object({{"status", "observed"}, {"detail", detail}, {"evidence", array({artifact})}});
  };
  observed("postconditions", reader ? "Observed ordered signed 64-bit elements from one strict JSON array."
                                    : "Observed a singleton count of input elements, including duplicates and empty input.",
           "standalone.json");
  if (reader)
    observed("effects", "Malformed or missing input failed before output, preserving tested existing destinations.",
             "integration.json");
  const auto family = reader ? "files_storage" : "algorithms";
  return object({{"description", description}, {"primary_family", family},
      {"interface", object({{"semantic_input", reader ? "JSON file containing one signed 64-bit integer array"
                                                      : "Ordered signed 64-bit integer readings"},
                            {"semantic_output", reader ? "Ordered owned signed 64-bit integers"
                                                       : "Singleton dimensionless sequence item count"},
                            {"parameters", object()}})},
      {"claims", claims},
      {"facets", object({{"technical_hierarchy", array({family, reader ? "JSON array intake" : "collection size"})},
          {"application", array({"integer records"})}, {"construction_role", array({reader ? "file reader" : "measure"})},
          {"abstraction", array({"typed operation"})}, {"implementation_form", array({"installed C++ API adapter"})},
          {"platform", array({"tested Linux x86_64 with GCC 15"})},
          {"dependencies", array({reader ? "JsonCpp 1.9.8 and C++17" : "GCC 15 libstdc++ headers and C++17"})},
          {"resources", array({reader ? "Whole input is materialized. Scaling unmeasured."
                                     : "Singleton result. Scaling unmeasured."})}})}});
}

J ports_for(const J &contract, const J &row, bool reader) {
  J entries = array();
  const auto fragment = "#" + row["id"].asString();
  for (const auto *direction : {"input", "output"}) {
    const bool output = std::string_view(direction) == "output";
    const bool measured = output && !reader;
    const auto cardinality = measured ? "singleton" : "sequence";
    auto port = object({{"provider", row["brick"]}, {"binding", row["id"]}, {"direction", direction},
      {"role", measured ? J("sequence_item_count") : J()}, {"role_status", measured ? "observed" : "unknown"},
      {"unit", measured ? J("unitless") : J()}, {"unit_status", measured ? "observed" : "not-applicable"},
      {"cardinality", reader && !output ? J() : J(cardinality)},
      {"cardinality_status", reader && !output ? "unknown" : "observed"},
      {"contract_hash", sha(dump(contract))}, {"detail", "Observed in the pinned signed integer domain."},
      {"evidence", array({direct_index + fragment, ordinary_index + fragment})}});
    entries.append(port);
  }
  return entries;
}

void verify_direct(const Path &evidence, const Path &bundle, const J &reader, const J &counter) {
  const auto reader_report = load(evidence / "reader/standalone.json");
  const auto reader_cases = load(evidence / "reader/spec.json");
  check(reader_report["binding"] == file_binding_identity(reader, bundle) &&
            reader_report["fresh_processes_per_case"] == 2 &&
            reader_report["cases"].isArray() && !reader_cases.empty() &&
            reader_report["cases"].size() == reader_cases.size(),
        "Missing numeric reader evidence before staging");
  for (unsigned i = 0; i < reader_cases.size(); ++i) {
    const auto &expected = reader_cases[i], &actual = reader_report["cases"][i];
    check(actual["case"] == expected["name"] &&
              (expected.isMember("error") ? actual["exit"] == 1 &&
                   actual["direct_exception"]["type"] == expected["error"] :
                   actual["exit"] == 0 && actual["value"] == expected["expected"]),
          "Reader value evidence changed before staging");
  }
  numeric_direct_join(bundle, evidence / "counter/source.json", evidence / "numeric-sequence-client.cpp",
                      evidence / "counter/spec.json", counter, load(evidence / "counter/standalone.json"));
}

void copy_trial_base(const Path &parent, const Path &dest) {
  // This private semantic trial inherits the compatibility contracts and all
  // raw rows. Retained import and opt-in projections remain on the parent.
  const auto files = load(parent / qualified_parent)["files"];
  for (const auto &name : files.getMemberNames()) {
    if (name.starts_with("bundle/") || name.starts_with("packs/") ||
        name.starts_with("facts/") || name.starts_with("deduced/") ||
        name == "contracts.sqlite")
      continue;
    save(dest / name, bytes(project_file(parent, name)));
  }
}

J adapter_source(const J &entry, const Path &scope) {
  return object({{"id", entry["proposed_registry_id"]}, {"revision", entry["upstream"]["commit"]},
      {"sha256", entry["cache"]["archive_sha256"]}, {"registry_sha256", digest(scope)},
      {"rights", object({{"upstream_files", entry["license"]},
                         {"redistribute", "Local scoped trial. Upstream notice retained."}})}});
}

void add_contracts(const Path &package, const Path &evidence, const J &rows, const J &entries) {
  auto contracts = load(package / "contracts.json"), ports = load(package / "semantic-ports.json");
  auto definitions = load(package / "bundle/providers/contracts.json");
  auto coverage = load(package / "coverage.json");
  J direct = object(), ordinary = object();
  for (const auto &[folder, id] : std::vector<std::pair<std::string, const char *>>{
          {"reader", reader_id}, {"counter", count_id}}) {
    const auto row = exact(rows, id);
    const auto dir = evidence / folder;
    write(dir / "annotation.json", annotation(folder == "reader", definitions["outcomes"][id]["meaning"]));
    auto contract = file_contract(dir, package, file_binding_identity(row, package / "bundle"),
                                  adapter_source(entries[folder], evidence / "scope.json"),
                                  evidence / "scope.json");
    // The semantic consumer resolves fragments in immediate evidence members.
    // Generate both projections from the same tested receipts.
    const auto fragment = "#" + row["id"].asString();
    direct[id] = load(dir / "standalone.json");
    ordinary[id] = load(dir / "integration.json");
    contract["qualification"]["independent"] = direct_index + fragment;
    contract["qualification"]["integration"] = ordinary_index + fragment;
    contracts.append(contract);
    for (const auto &port : ports_for(contract, row, folder == "reader"))
      ports.append(port);
    auto &family = coverage["families"][contract["primary_family"].asString()];
    family["staged_capabilities"].append(id);
    family["tested_typed_programs"] = family["staged_capabilities"].size();
  }
  write(package / "contracts.json", contracts);
  write(package / "semantic-ports.json", ports);
  write(package / "coverage.json", coverage);
  write(package / direct_index, direct);
  write(package / ordinary_index, ordinary);
}
} // namespace

Path qualify_numeric_demand(const Path &parent, const std::string &pin,
                            const Path &handoff, const Path &screen_file) {
  check(pin == parent_pin && digest(handoff / "SHA256SUMS") == handoff_pin &&
            digest("/usr/bin/g++-15") == compiler_pin, "Changed numeric demand approval or compiler");
  verify(parent, pin);
  run({"sha256sum", "--quiet", "--strict", "--check", "SHA256SUMS"}, {.cwd = handoff});
  const auto task = pinned(handoff / "task.json", task_pin);
  const auto gap = pinned(handoff / "gap.json", gap_pin);
  check(gap["catalog_sha256"] == pin && task["input"]["port"] == "integers" &&
            task["output"]["role"] == "sequence_item_count", "Numeric goal differs from approved scope");
  const auto screen = pinned(screen_file, screen_pin);
  const auto reader_entry = scoped_candidate(screen, "jsoncpp-integer-array-reader", reader_id, "Json::parseFromStream");
  const auto count_entry = scoped_candidate(screen, "libstdcxx-integer-sequence-count", count_id, "std::size");
  const auto fixtures = v5_root() / "fixtures";
  const auto saved_writer = pinned(runs / "v5-file-value-integer-replay-XXCF5xBk/receipt.json", writer_pin)["writer_scope"];
  const auto installed_parent_rows = load(parent / "bundle/providers/contracts.json")["providers"];
  const auto writer = exact(installed_parent_rows, "write_numbers");
  const auto writer_identity = file_binding_identity(writer, parent / "bundle");
  check(writer_identity["binding_sha256"] == saved_writer["binding"]["binding_sha256"] &&
            writer_identity["header_sha256"] == saved_writer["binding"]["header_sha256"] &&
            std::none_of(installed_parent_rows.begin(), installed_parent_rows.end(), [](const J &row) {
              return (row["from"] == "integers" || row["from"] == "in:application/json") && row["to"] == "integers";
            }), "Numeric demand baseline or qualified writer differs");

  using Clock = std::chrono::steady_clock;
  const auto start = Clock::now();
  const auto work = fresh_run("v5-numeric-demand"), scratch = work / ".test-programs";
  const auto evidence = work / "evidence";
  fs::create_directories(scratch);
  std::cerr << work.string() << '\n';
  J times = object();
  auto elapsed = [&](const char *phase, Clock::time_point since) {
    times[phase] = std::chrono::duration<double>(Clock::now() - since).count();
  };
  try {
    const auto json = signed_package(work / "source-reader", reader_entry, "cachyos");
    const auto runtime = verify_cxx_runtime(work / "source-runtime");
    const auto entries = object({{"reader", reader_entry}, {"counter", count_entry}});
    write(evidence / "scope.json", object({{"goal", task}, {"gap", gap}, {"screen_sha256", screen_pin},
        {"parent_sha256", pin}, {"approved_candidates", entries}, {"signed_cxx_runtime", runtime},
        {"public_scope", "Approved local matched GCC15 development trial"}}));
    save(evidence / "public-task.json", bytes(handoff / "task.json"));
    save(evidence / "parent.json", bytes(parent / "manifest.json"));
    save(evidence / "parent-raw.json", bytes(parent / "bundle/providers/contracts.json"));
    save(evidence / "source-screen.json", bytes(screen_file));
    save(evidence / "number-writer.json", dump(saved_writer));
    save(evidence / "notices/JsonCpp-LICENSE", archive_member(json, "usr/share/licenses/jsoncpp/LICENSE"));
    const auto count_case = evidence / "counter/spec.json", reader_case = evidence / "reader/spec.json";
    save(count_case, bytes(fixtures / "integer-demand-count-probes.json"));
    save(reader_case, bytes(fixtures / "integer-demand-reader-probes.json"));
    for (const auto *name : {"numeric-sequence-client.cpp", "file-value-client.cpp"})
      save(evidence / name, bytes(fixtures / name));

    J tasks = array(), meta = object();
    Files adapters;
    for (const auto &[id, desc, from, file, packages, slot] :
         std::vector<std::tuple<const char *, const char *, const char *, const char *, J, const char *>>{
           {reader_id, "Decode one strict JSON array of signed integer literals in encounter order.",
            "in:application/json", "integer-demand-reader.hpp", array({"jsoncpp"}), "reader"},
           {count_id, "Return the singleton sequence item count for an ordered signed integer sequence.",
            "integers", "integer-demand-count.hpp", array(), "counter"}}) {
      const auto adapter = bytes(fixtures / file);
      tasks.append(object({{"id", id}, {"meaning", desc}, {"from", from}, {"to", "integers"},
                           {"packages", packages}, {"call", std::string("brick_miner::") + id}}));
      adapters[id] = adapter;
      meta[id] = adapter_source(entries[slot], evidence / "scope.json");
      meta[id]["implementation_sha256"] = sha(adapter);
    }
    auto draft_files = register_tasks(read_tree(parent / "bundle"), tasks, adapters, meta, work);
    auto definitions = parse(draft_files.at("providers/contracts.json"));
    const auto reader = exact(definitions["providers"], reader_id), counter = exact(definitions["providers"], count_id);
    auto connector = reader;
    connector["id"] = connector_id;
    connector.removeMember("effect");
    definitions["providers"].append(connector);
    write(work / "format-index.json", definitions);
    run({main_repo / "build/native/brick-index-formats", work / "format-index.json"});
    draft_files["providers/contracts.json"] = dump(load(work / "format-index.json"));
    seal(draft_files);
    const auto draft = work / "draft";
    write_tree(draft, draft_files);

    const auto reader_start = Clock::now();
    const auto reader_driver = work / "reader-direct";
    save(reader_driver / "bricks" / reader["header"].asString(), adapters.at(reader_id));
    write(reader_driver / "components/helpers.json", array({object({{"packages", array({"jsoncpp"})}})}));
    const auto reader_bin = scratch / "reader", reader_deps = work / "reader.d";
    const auto reader_binding = file_binding_identity(reader, draft);
    const auto read = qualify_json_file_reader(reader_driver, reader_bin, evidence / "file-value-client.cpp",
                                               reader_binding, load(reader_case), reader_deps);
    write(evidence / "reader/standalone.json",
          object({{"binding", reader_binding}, {"cases", read}, {"fresh_processes_per_case", 2},
                  {"build", build_context(reader_bin, reader_deps, json, false)}}));
    elapsed("reader_direct_seconds", reader_start);
    write(work / "machine-time.json", times);
    run({"sync", "-f", evidence / "reader/standalone.json"});

    const auto count_start = Clock::now();
    const auto gcc = signed_package(work / "source-counter", count_entry, "archlinux");
    const auto range_access = archive_member(gcc, gcc_header);
    save(evidence / "notices/GCC-range-access.txt", range_access.substr(0, range_access.find("#ifndef")));
    save(evidence / "notices/GCC-runtime-exception.txt",
         archive_member(runtime, "usr/share/licenses/libstdc++/RUNTIME.LIBRARY.EXCEPTION"));
    const auto count_bin = scratch / "counter", count_deps = work / "counter.d";
    const auto client = evidence / "numeric-sequence-client.cpp";
    auto numeric = observe_numeric_sequence(draft, count_bin, client, count_case, counter, count_deps);
    const auto count_origin = evidence / "counter/source.json";
    write(count_origin, object({{"operations", object({{count_id, object({{"binding", counter}})}})},
                               {"source", count_entry}}));
    numeric["source_receipt_sha256"] = digest(count_origin);
    write(evidence / "counter/standalone.json",
          object({{"numeric_direct", numeric}, {"observations", numeric["observed"]},
                  {"client_sha256", digest(client)}, {"oracle_sha256", digest(count_case)},
                  {"build", build_context(count_bin, count_deps, json, true)}}));
    elapsed("counter_direct_seconds", count_start);
    verify_direct(evidence, draft, reader, counter);

    // Re-run the pre-stage gate on a disposable missing-evidence control.
    const auto incomplete = work / "incomplete";
    fs::copy(evidence, incomplete, fs::copy_options::recursive);
    auto withheld = load(incomplete / "counter/standalone.json");
    withheld.removeMember("numeric_direct");
    write(incomplete / "counter/standalone.json", withheld);
    std::string refusal;
    try {
      verify_direct(incomplete, draft, reader, counter);
    } catch (const std::runtime_error &error) {
      refusal = error.what();
    }
    check(refusal.starts_with("Missing or inconsistent numeric direct evidence"), "Incomplete evidence passed the stage gate");
    write(evidence / "missing-evidence.json", object({{"removed", "counter.numeric_direct"},
          {"failure", refusal}, {"stage_attempted", false}}));

    const auto trial_start = Clock::now();
    const auto ordinary = work / "ordinary", normal_bin = scratch / "ordinary";
    auto ordinary_cases = load(reader_case);
    for (auto &test : ordinary_cases)
      if (!test.isMember("error"))
        test["expected"] = test["count"];
    const auto provider = complete_file_plan(draft, ordinary, requirement(count_id), chain);
    const auto trial = run_planned_json_file_suite(ordinary, normal_bin, provider, chain, ordinary_cases);
    const auto emitted = emitted_context(ordinary, normal_bin, json, true, saved_writer["linked_json_c_sha256"]);
    const auto cuts = object({{"reader", removal(draft_files, work / "removed-reader", connector)},
                              {"counter", removal(draft_files, work / "removed-counter", counter)}});
    const auto reader_plan = complete_file_plan(draft, work / "reader-ordinary", requirement(reader_id),
                                                 array({reader_id, "write_numbers"}));
    const auto emitted_reader = run_planned_json_file_suite(work / "reader-ordinary", scratch / "reader-ordinary",
        reader_plan, array({reader_id, "write_numbers"}), load(reader_case));
    const auto reader_build = emitted_context(work / "reader-ordinary", scratch / "reader-ordinary",
        json, false, saved_writer["linked_json_c_sha256"]);
    write(evidence / "reader/integration.json", object({{"standalone_file_route", emitted_reader},
        {"build", reader_build}, {"count_consumer", trial}, {"exact_connector_removal", cuts["reader"]}}));
    write(evidence / "counter/integration.json", object({{"ordinary", trial}, {"build", emitted},
        {"removals", cuts}, {"writer", writer_identity}}));
    elapsed("ordinary_and_removals_seconds", trial_start);

    const auto package = work / ".package";
    copy_trial_base(parent, package);
    write_tree(package / "bundle", draft_files);
    fs::copy(evidence, package / evidence_path, fs::copy_options::recursive);
    const auto package_evidence = package / evidence_path;
    add_contracts(package, package_evidence, load(draft / "providers/contracts.json")["providers"], entries);
    rebuild_review_projections(package, scratch / "tantivy-query");
    const auto prior = load(parent / "manifest.json");
    write(package / "manifest.json", object({{"schema", "unllm.staged-acquisition/1"},
          {"contract_version", prior["contract_version"]}, {"vocabulary_version", prior["vocabulary_version"]},
          {"baseline_sha256", prior["baseline_sha256"]}, {"bundle_sha256", digest(draft / "SHA256SUMS")},
          {"status", "isolated numeric demand trial"}, {"interfaces", object({
              {"semantic_ports", prior["interfaces"]["semantic_ports"]}, {"library_class", prior["interfaces"]["library_class"]},
              {"numeric_demand", object({{"version", package_schema}, {"parent_sha256", pin}})}})},
          {"files", tree_hashes(package)}}));
    const auto manifest = digest(package / "manifest.json");
    const auto validated = verify_numeric_demand(package, manifest);
    elapsed("total_seconds", start);
    write(work / "receipt.json", object({{"stage", validated}, {"elapsed", times},
          {"provider_edits", array({reader_id, count_id})}, {"authored_binding_oracle_tables", 2},
          {"human_effort_seconds", J()}, {"production_activations", 0}}));
    run({"sync", "-f", work / "receipt.json"});
    fs::remove_all(scratch);
    check(digest(parent / "manifest.json") == pin, "Parent changed before sealing numeric demand trial");
    run({"sync", "-f", package / "manifest.json"});
    fs::rename(package, work / "package");
    run({"sync", "-f", work});
    return work / "package";
  } catch (const std::exception &error) {
    elapsed("total_seconds", start);
    write(work / "failed.json", object({{"diagnostic", error.what()}, {"elapsed", times},
        {"reader_evidence_retained", fs::is_regular_file(evidence / "reader/standalone.json")},
        {"scratch_sha256", tree_hashes(scratch)}, {"sealed_stage", false}}));
    run({"sync", "-f", work / "failed.json"});
    fs::remove_all(scratch);
    throw;
  }
}

J verify_numeric_demand(const Path &package, const std::string &pin) {
  const auto manifest = pinned(package / "manifest.json", pin);
  auto files = tree_hashes(package);
  files.removeMember("manifest.json");
  const auto &view = manifest["interfaces"]["numeric_demand"];
  check(view["version"] == package_schema && view["parent_sha256"] == parent_pin &&
            manifest["files"] == files && manifest["bundle_sha256"] == digest(package / "bundle/SHA256SUMS"),
        "Numeric demand manifest or bundle changed");
  const auto evidence = package / evidence_path, bundle = package / "bundle";
  check(digest(evidence / "parent.json") == parent_pin && digest(evidence / "public-task.json") == task_pin &&
            digest(evidence / "source-screen.json") == screen_pin, "Numeric demand provenance changed");
  const auto screen = load(evidence / "source-screen.json");
  const auto scope_file = evidence / "scope.json";
  const auto approved = load(scope_file)["approved_candidates"];
  check(approved["reader"] == scoped_candidate(screen, "jsoncpp-integer-array-reader", reader_id, "Json::parseFromStream") &&
            approved["counter"] == scoped_candidate(screen, "libstdcxx-integer-sequence-count", count_id, "std::size"),
        "Demand stage changed approved sources");
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  const auto baseline = load(evidence / "parent.json");
  const auto inherited = pinned(evidence / "parent-raw.json",
      baseline["files"]["bundle/providers/contracts.json"].asString())["providers"];
  check(rows.size() == inherited.size() + 3, "Unexpected numeric trial raw binding count");
  for (const auto &row : inherited)
    check(std::count(rows.begin(), rows.end(), row) == 1, "Inherited raw binding changed in numeric trial");
  const auto reader = exact(rows, reader_id), counter = exact(rows, count_id);
  auto connector = reader;
  connector["id"] = connector_id;
  connector.removeMember("effect");
  check(exact(rows, connector_id) == connector, "Numeric reader connector differs from its qualified callable");
  verify_direct(evidence, bundle, reader, counter);
  const auto trial = load(evidence / "counter/integration.json");
  check(trial["ordinary"]["chain"] == chain && !trial["ordinary"]["cases"].empty() &&
            trial["removals"]["reader"]["removed_sha256"] == compact_hash(connector) &&
            trial["removals"]["counter"]["removed_sha256"] == compact_hash(counter) &&
            trial["removals"]["reader"]["delivered"] == false && trial["removals"]["counter"]["delivered"] == false,
        "Incomplete numeric ordinary or exact-removal evidence");
  const auto contracts = load(package / "contracts.json");
  const auto direct = load(package / direct_index), ordinary = load(package / ordinary_index);
  const auto sem = load(package / "semantic-ports.json");
  Database db(package / "contracts.sqlite", true);
  auto identities = array();
  for (const auto &row : {reader, counter}) {
    const auto provider = row["brick"].asString();
    const auto contract = std::find_if(contracts.begin(), contracts.end(), [&](const J &entry) {
      return entry["provider_id"] == provider;
    });
    check(contract != contracts.end(), "Missing projected numeric demand contract");
    validate(*contract, load(package / "contract.schema.json"));
    const auto key = row["id"].asString();
    const bool reads = key == reader_id;
    const auto slot = reads ? "reader" : "counter";
    const auto scope = evidence / slot;
    check(direct[key] == load(scope / "standalone.json") && ordinary[key] == load(scope / "integration.json"),
          "Public numeric evidence differs from tested receipt");
    auto identity = file_binding_identity(row, bundle);
    const auto source = adapter_source(approved[slot], scope_file);
    const auto &recorded_source = (*contract)["source"], &iface = (*contract)["interface"];
    check((*contract)["capability_id"] == row["effect"] &&
              iface["callable"] == row["call"] && iface["structural_input"] == row["from"] &&
              iface["structural_output"] == row["to"] && iface["parameters"].empty() &&
              recorded_source["id"] == source["id"] && recorded_source["revision"] == source["revision"] &&
              recorded_source["archive_sha256"] == source["sha256"] &&
              recorded_source["source_registry_sha256"] == source["registry_sha256"] &&
              recorded_source["implementation_sha256"] == identity["header_sha256"] &&
              (*contract)["fingerprint"]["suite_sha256"] == digest(scope / "spec.json") &&
              (*contract)["fingerprint"]["observations_sha256"] == digest(scope / "standalone.json"),
          "Approved source or numeric ABI differs from its contract: " + key);
    for (const auto &port : ports_for(*contract, row, reads))
      check(std::count(sem.begin(), sem.end(), port) == 1, "Stale numeric demand semantic port");
    const auto hash = sha(dump(*contract));
    check(db.query("SELECT contract_hash FROM provider WHERE provider=? AND capability=? AND level='ordinary-emission-tested'",
                   {provider, row["effect"].asString()}) ==
              std::vector<Strings>{{hash}}, "Stale numeric demand projection");
    identity["contract_sha256"] = hash;
    identity["qualification"] = (*contract)["qualification"]["level"];
    identities.append(identity);
  }
  return object({{"manifest_sha256", pin}, {"parent_sha256", parent_pin},
                 {"ordinary_chain", chain}, {"qualified_bindings", identities},
                 {"isolated_distinct_capabilities", 2}});
}
} // namespace v5
