#include "bundle.hpp"
#include "digest_nomination.hpp"
#include "exploratory.hpp"
#include "gap_batch.hpp"
#include "migration_reports.hpp"
#include "queue.hpp"
#include "family_batch.hpp"
#include "utc_family.hpp"
#include <QByteArray>
#include <QTemporaryDir>
#include <algorithm>
#include <climits>
#include <regex>
#include <set>

namespace v5 {
namespace {
constexpr auto schema = "unllm.binding-backfill/1";
constexpr auto api_profile_id = "acquired-byte-sequences";
constexpr auto api_direct_schema = "unllm.sequence-direct/1";
constexpr auto directory_port = "in:inode/directory";

J annotation(const std::string &meaning, const J &candidate, const J &profile) {
  auto claim = [](const char *status, const char *detail, J evidence = array()) {
    return object({{"status", status}, {"detail", detail}, {"evidence", evidence}});
  };
  auto claims = object();
  for (const auto *name : {"mathematical_properties", "formal_predicates", "concurrency",
                           "thread_affinity"})
    claims[name] = claim("unknown", "Unmeasured in this batch.");
  claims["preconditions"] = claim("declared", "An ordered sequence of POSIX path strings.",
                                    array({"source.json"}));
  claims["postconditions"] = claim("observed", "Matched the reviewed family oracle on the frozen inputs.",
                                     array({"standalone.json", "integration.json"}));
  claims["refinements"] = claim("observed", "The suite checked empty components, dot names, spelling and repeated values.",
                                  array({"spec.json", "standalone.json"}));
  claims["effects"] = claim("declared", "The callable projects path strings. File effects belong to the surrounding reader and writer.",
                               array({"source.json"}));
  claims["invariants"] = claim("observed", "The fixtures preserved sequence order and cardinality.",
                                  array({"standalone.json"}));
  claims["state_protocol"] = claim("not-applicable", "Each projection is one call returning a value.",
                                      array({"source.json"}));
  claims["ownership"] = claim("declared", "The qualified signature borrows a const sequence and returns an owned value.",
                                 array({"client.cpp"}));
  claims["upstream_usage"] = claim("declared", "Verified the archived operation and example.",
                                      array({"source.json", "spec.json"}));
  claims["specification_question"] = claim("declared", "Which component of each path should the program return?",
                                             array({"spec.json"}));
  auto result = object({{"description", meaning}, {"primary_family", "files_storage"},
                 {"interface", object({{"semantic_input", "Ordered filesystem path strings"},
                                       {"semantic_output", meaning}, {"parameters", object()}})},
                 {"claims", claims}, {"facets", object({
                   {"technical_hierarchy", array({"files_storage", "lexical path operations"})},
                   {"application", array({"file inventory"})},
                   {"construction_role", array({"sequence transform"})},
                   {"abstraction", array({"lexical path projection"})},
                   {"implementation_form", array({"retained C++"})},
                   {"platform", array({"tested Linux x86_64"})},
                   {"dependencies", array({"C++17 standard library"})},
                   {"resources", array({"Resource scaling unmeasured"})}})}});
  const bool acquired = candidate["origin"] == "acquired";
  if (candidate["binding"]["from"] == directory_port) {
    auto &metadata = result["claims"];
    result["interface"]["semantic_input"] = "Path to a Linux directory";
    result["facets"]["construction_role"] = array({"file reader"});
    result["facets"]["abstraction"] = array({"directory entry listing"});
    metadata["preconditions"] = claim("declared", "Accepts a path to an existing directory.",
                                       array({"source.json"}));
    metadata["postconditions"] = claim("observed", meaning.c_str(),
                                        array({"standalone.json", "integration.json"}));
    metadata["refinements"] = claim("observed", "Tested nested entries, links, FIFO exclusion, ordering and root failures.",
                                    array({"spec.json", "standalone.json", "integration.json"}));
    metadata["effects"] = claim("declared", "Reads directory entry metadata. The surrounding writer owns destination effects.",
                                 array({"source.json"}));
    metadata["invariants"] = claim("observed", "Results were sorted relative paths on the frozen directory fixtures.",
                                    array({"standalone.json"}));
    metadata["state_protocol"] = claim("not-applicable", "One synchronous directory read.",
                                        array({"source.json"}));
    metadata["ownership"] = claim("declared", "Borrows the root path string and returns an owned sequence.",
                                   array({"client.cpp"}));
  }
  const auto &rule = profile[acquired ? "acquired_rules" : "retained_annotations"]
                            [candidate["binding"]["id"].asString()];
  if (acquired) {
    result["primary_family"] = rule["primary_family"];
  }
  if (rule.isMember("semantic_input"))
    result["interface"]["semantic_input"] = rule["semantic_input"];
  for (const auto &facet : rule["facets"].getMemberNames())
    result["facets"][facet] = rule["facets"][facet];
  for (const auto &name : rule["claims"].getMemberNames())
    result["claims"][name] = rule["claims"][name];
  return result;
}

J cases_for(const J &probes, const J &candidate, const J &gallery) {
  auto cases = array();
  const auto rule = candidate["rule"].asString();
  for (const auto &row : probes["cases"]) {
    const auto &expected = row[rule];
    check(expected.isArray() && expected.size() == row["records"].size(),
          "Incomplete family probe oracle");
    auto test = object({{"name", row["name"]}, {"records", row["records"]},
                        {"expected", expected}});
    if (row.get("direct_only", false).asBool())
      test["direct_only"] = true;
    cases.append(test);
  }
  check(!cases.empty(), "Empty family probe suite");
  if (gallery.isNull())
    return cases;
  const auto &example = gallery["cases"][rule];
  std::string input;
  for (const auto &record : cases[0u]["records"])
    input += record.asString() + "\n";
  check(cases[0u]["expected"] == example["expected"] &&
            QByteArray::fromStdString(input).toHex().toStdString() ==
                gallery["files_hex"][example["source"].asString()].asString(),
        "Family archive example differs from the frozen oracle");
  return cases;
}

J batch_cases(const J &profile, const J &candidate, const J &gallery = J{}) {
  const auto probes = load(project_file(v5_root(), profile["probes"].asString()));
  check(probes["schema"] == profile["probe_schema"], "Unknown sequence probe rules");
  return cases_for(probes, candidate, gallery);
}

J directory_cases(const J &profile, const J &candidate, const J &gallery) {
  const auto probes = load(project_file(v5_root(), profile["probes"].asString()));
  auto cases = load(project_file(v5_root(), profile["fixtures"].asString()))["cases"];
  const auto target = candidate["rule"].asString();
  check(probes["schema"] == profile["probe_schema"] &&
            !cases.empty() && probes["cases"].size() == cases.size(),
        "Missing reviewed directory probes");
  check(cases[0u]["name"] == "archived-example" && probes["archived_symlinks"].isObject(),
        "Missing archived directory fixture");
  cases[0u]["symlinks"] = probes["archived_symlinks"];
  for (auto &fixture : cases) {
    const auto &expected = probes["cases"][fixture["name"].asString()];
    fixture.removeMember("expected");
    if (fixture.isMember("error")) {
      check(fixture["error"] == expected["error"], "Directory error oracle differs");
    } else {
      check(expected[target].isArray(), "Missing directory result oracle");
      fixture["expected"] = expected[target];
    }
  }
  const auto &archived = gallery["cases"][target];
  check(archived["source"] == "directory" && archived["input_type"] == "inode/directory" &&
            archived["output_type"] == "application/json" && archived["params"].empty() &&
            archived["expected"] == cases[0u]["expected"],
        "Directory archive example differs from the frozen oracle");
  return cases;
}

void compile_batch_client(const Path &exe, const Path &client, const Path &header,
                          const J &row, bool involution = false,
                          Strings packages = {"jsoncpp"}) {
  Strings compile{"g++-15", "-std=c++17", "-fPIC", "-O1", "-I", header.parent_path(),
                  "-DBRICK_HEADER=\"" + header.filename().string() + "\"",
                  "-DBRICK_CALL=" + row["call"].asString(), client, "-o", exe};
  const auto providers = header.parent_path().parent_path() / "providers";
  if (fs::is_directory(providers))
    append(compile, {"-I", providers});
  if (involution)
    compile.push_back("-DBRICK_INVOLUTION");
  append(compile, flags(packages));
  run(compile);
}

J direct_directory(const Path &work, const Path &exe, const J &cases) {
  QTemporaryDir probes(QString::fromStdString((work / ".directory-probes-XXXXXX").string()));
  check(probes.isValid(), "Cannot create directory probes in worker scratch");
  const Path scratch = probes.path().toStdString();
  auto expected = array();
  for (const auto &test : cases)
    expected.append(object({{"case", test["name"]}, {"exit", test.isMember("error") ? 1 : 0},
                            {"observed", test[test.isMember("error") ? "error" : "expected"]}}));
  const auto call = [&](const Path &root) {
    auto observed = array();
    for (const auto &test : cases) {
      const auto dir = root / test["name"].asString();
      make_directory_case(dir, test);
      auto args = sandbox(exe, dir);
      args.push_back("input");
      const auto result = execute(args, {.seconds = 8, .probe_limits = true});
      check(result.status == 0 || result.status == 1,
            "Directory client failed outside the tested result protocol");
      observed.append(object({{"case", test["name"]}, {"exit", result.status},
                              {"observed", result.status ? J(result.out) : parse(result.out)}}));
    }
    return observed;
  };
  const auto observed = call(scratch / "direct");
  unsigned processes = 1;
  if (observed == expected) {
    check(call(scratch / "direct-repeat") == observed, "Directory observations did not reproduce");
    ++processes;
  }
  return object({{"observed", observed}, {"expected", expected},
                 {"fresh_processes", processes}});
}

J direct_sequence(const Path &exe, const Path &client, const Path &header,
                  const J &row, const J &cases, const J &rule,
                  Strings packages = {"jsoncpp"}) {
  compile_batch_client(exe, client, header, row, rule.get("involution", false).asBool(), packages);
  auto inputs = array(), expected = array();
  for (const auto &test : cases) {
    inputs.append(test["records"]);
    expected.append(test["expected"]);
  }
  const auto call = [&] {
    return parse(run(sandbox(exe), {.input = dump(inputs), .seconds = 10, .probe_limits = true}));
  };
  const auto observed = call();
  unsigned processes = 1;
  if (observed == expected) {
    check(call() == observed, "Direct sequence observations did not reproduce");
    ++processes;
  }
  return object({{"observed", observed}, {"expected", expected},
                 {"binary_sha256", digest(exe)}, {"fresh_processes", processes}});
}

} // namespace

void check_api_input(const J &src, const J &inputs, const J &extraction,
                     const J &rule, const J &implementation) {
  const auto id = src["id"].asString();
  check(src["approval"] == "local-pilot" && src["method"] == "signed-local-package" &&
            inputs["base_sha256"] == base_hash &&
            !inputs["package_signers"][id].asString().empty(),
        "Missing signed acquisition inventory evidence");
  const auto &input = inputs["sources"][id];
  for (const auto *key : {"approval", "method", "revision", "sha256"})
    check(input[key] == src[key], "Acquisition inventory differs from approved source");
  check(extraction["schema"] == "unllm.api-extraction/1" &&
            extraction["source"] == src["id"] && extraction["symbol"] == rule["symbol"] &&
            extraction["implementation_sha256"] == implementation,
        "Acquisition extraction receipt differs from the approved API binding");
  const auto symbols = strings(src["symbols"]);
  check(std::find(symbols.begin(), symbols.end(), rule["symbol"].asString()) != symbols.end(),
        "Acquisition symbol is outside source approval");
}

namespace {
J batch_ordinary(const Path &out, const Path &bundle, const J &row,
                 const J &cases, bool acquired) {
  const auto id = row["id"].asString();
  const bool directory = row["from"] == directory_port;
  const auto spec = spec_for(directory ? "inode/directory" : "text/plain", "application/json",
      object({{"outcome", id}, {"parameters", object()}, {"uncovered", array()}}));
  const auto chain = directory ? array({id, "write_texts"})
                               : array({"read_lines", id, "write_texts"});
  auto ordinary_cases = array();
  for (const auto &fixture : cases) {
    if (directory || fixture.get("direct_only", false).asBool())
      continue;
    std::string input;
    for (const auto &record : fixture["records"]) {
      if (acquired)
        check(record.asString().find_first_of("\r\n") == std::string::npos,
              "Acquired probe cannot round-trip through the line reader");
      input += record.asString() + "\n";
    }
    if (acquired)
      for (const auto &record : fixture["expected"]) {
        const auto value = record.asString();
        check(value.size() <= INT_MAX && std::all_of(value.begin(), value.end(),
                    [](unsigned char c) { return c < 0x80; }),
              "Acquired probe escaped the ASCII JSON writer test scope");
      }
    ordinary_cases.append(object({{"name", fixture["name"]}, {"input", input},
                                   {"expected", fixture["expected"]}}));
  }
  const auto run_arm = [&](const Path &catalog, const std::string &arm) {
    if (!directory)
      return emit_json_file_suite(out, catalog, arm, spec, chain, ordinary_cases);
    const auto dir = out / arm, exe = out / ".test-programs" / arm;
    const auto provider = complete_file_plan(catalog, dir, spec, chain);
    build_emission(provider, dir, exe, "g++-15");
    QTemporaryDir probes(QString::fromStdString((out / ".directory-probes-XXXXXX").string()));
    check(probes.isValid(), "Cannot create directory probes in worker scratch");
    return object({{"chain", chain}, {"program_sha256", digest(exe)},
                   {"emission_sha256", digest(dir / "component.hpp")},
                   {"cases", observe_directory_cases(exe, probes.path().toStdString(), cases)}});
  };
  J baseline;
  if (acquired) {
    const auto prior = plan(verified_base(), spec, out / "baseline");
    check(prior["providers"].isArray() && prior["providers"].empty(),
          "Acquisition baseline already binds the candidate goal");
    baseline = object({{"gaps", prior["gaps"]},
                       {"interpretation_errors", prior["interpretation_errors"]}});
    ordinary_cases.append(object({{"name", "missing-input"}, {"error", "read failure"}}));
  } else {
    baseline = run_arm(verified_base(), "baseline");
  }
  const auto staged = run_arm(bundle, "staged");
  if (!acquired)
    check(baseline == staged, "Ordinary path differs between catalog arms");
  const auto cut = out / "control-bundle";
  write_tree(cut, remove_binding(read_tree(bundle), row));
  const auto removed = plan(cut, spec, out / "removed");
  check(removed["providers"].isArray() && removed["providers"].empty() &&
            removed["interpretation_errors"].empty() && removed["clarifications"].empty() &&
            removed["gaps"]["r"].asString().find(id) != std::string::npos,
        "Exact batch removal did not block the candidate goal");
  return object({{"baseline", baseline}, {"staged", staged}, {"removed_gaps", removed["gaps"]}});
}

J acquired_source(const Path &stage, const Path &package, const J &candidate,
                  const J &profile, const J &src) {
  const auto &rule = profile["acquired_rules"][candidate["binding"]["id"].asString()];
  const auto &contract = candidate["acquired_contract"];
  const auto &header = contract["source"];
  const auto original_registry_pin = digest(package / "sources.json");
  const auto acquisition = load(package / "evidence/acquisition.json");
  const auto inputs = load(package / "evidence/inputs.json");
  const auto extraction = load(package / "evidence/api.json");
  const auto &source_id = src["id"].asString();
  auto matches_source = [&](const J &entry) { return entry["id"] == source_id; };
  const auto archived_sources = load(package / "sources.json")["sources"];
  check(std::count_if(archived_sources.begin(), archived_sources.end(), matches_source) == 1 &&
            *std::find_if(archived_sources.begin(), archived_sources.end(), matches_source) == src &&
            header["id"] == source_id && header["revision"] == src["revision"] &&
            header["archive_sha256"] == src["sha256"] &&
            header["source_registry_sha256"] == original_registry_pin &&
            acquisition["schema"] == "unllm.acquisition-evidence/1" &&
            acquisition["registry_sha256"] == original_registry_pin,
        "Acquired contract does not match the approved source and acquisition inputs");
  check_api_input(src, inputs, extraction, rule, candidate["record"]["header_sha256"]);
  const auto &checkpoints = acquisition["checkpoints"];
  check(std::count_if(checkpoints.begin(), checkpoints.end(), [&](const J &entry) {
          return entry["schema"] == "unllm.acquisition-checkpoint/1" &&
                 entry["source"] == source_id && entry["route"] == "api" &&
                 entry["phase"] == rule["phase"];
        }) == 1 && header["implementation_sha256"] == extraction["implementation_sha256"],
        "Acquisition extraction receipt differs from the approved API binding");
  const auto implementation = project_file(package / "bundle", header["header"].asString());
  fs::create_directories(stage / "original/headers");
  fs::copy_file(implementation, stage / "original/headers" / implementation.filename());
  check(rule["notices"].isArray() && !rule["notices"].empty(),
        "Acquisition has no approved notice list");
  fs::create_directory(stage / "notices");
  auto notices = object();
  for (const auto &name : strings(rule["notices"])) {
    check(Path(name).filename() == name, "Invalid acquired notice filename");
    const auto original = project_file(package / "notices", name);
    fs::copy_file(original, stage / "notices" / name);
    notices[name] = digest(original);
  }
  return object({{"original_contract_sha256", sha(dump(contract))},
                 {"acquisition_receipt_sha256", digest(package / "evidence/acquisition.json")},
                 {"inventory_sha256", digest(package / "evidence/inputs.json")},
                 {"extraction", extraction}, {"source", src}, {"notices", notices}});
}
} // namespace

void qualify_pilot_api(const Path &work, const Path &out) {
  const auto profile = load(v5_root() / "sources.json")["qualification_batches"][api_profile_id];
  const auto &rule = profile["acquired_rules"][api];
  const auto extracted = work / rule["phase"].asString();
  const auto header = extracted / (api + ".hpp");
  const auto client = project_file(v5_root(), profile["client"].asString());
  const auto inputs = work / "inventory/inputs.json", extraction = extracted / "api.json";
  const auto src = sources()[profile["source"].asString()];
  const auto impl = digest(header);
  check_api_input(src, load(inputs), load(extraction), rule, impl);
  const auto callable = "brick_miner::" + api;
  const auto row = object({{"call", callable}});
  const auto cases = batch_cases(profile, object({{"rule", api}}));
  const auto exe = probe_program(out / api / "direct");
  const auto tools = file_qualification_tools();
  auto direct = direct_sequence(exe, client, header, row, cases, rule);
  check(direct["observed"] == direct["expected"],
        "Acquired implementation disagrees with the reviewed probe oracle");

  const auto needle = rule["mutation"]["find"].asString();
  const auto original = bytes(header);
  const auto where = original.find(needle);
  check(!needle.empty() && where != std::string::npos &&
            original.find(needle, where + needle.size()) == std::string::npos,
        "Reviewed sequence mutation is not unique");
  const auto mutant = out / api / "control" / header.filename();
  save(mutant, original.substr(0, where) + rule["mutation"]["replace"].asString() +
                  original.substr(where + needle.size()));
  auto refused = direct_sequence(probe_program(out / api / "identity"), client, mutant,
                                 row, cases, rule);
  check(refused["observed"] != refused["expected"],
        "Seeded implementation mutation escaped the shared sequence oracle");
  refused["implementation_sha256"] = digest(mutant);
  direct["mutation"] = refused;
  direct["environment"] = path_client_environment(exe, tools);
  direct["schema"] = api_direct_schema;
  direct["profile"] = api_profile_id;
  direct["callable"] = callable;
  direct["implementation_sha256"] = impl;
  direct["probe_sha256"] = digest(v5_root() / profile["probes"].asString());
  direct["client_sha256"] = digest(client);
  direct["inventory_sha256"] = digest(inputs);
  direct["extraction_sha256"] = digest(extraction);
  check(tools == file_qualification_tools(), "Changed sequence qualification toolchain");
  write(out / "standalone.json", object({{api, direct}}));
}

J integrate_pilot_api(const Path &out, const Path &bundle, const J &row,
                      const J &direct) {
  const auto profile = load(v5_root() / "sources.json")["qualification_batches"][api_profile_id];
  const auto id = row["id"].asString();
  const auto binding = file_binding_identity(row, bundle);
  check(profile["acquired_rules"].isMember(id) && row["effect"] == id &&
            row["from"] == "strings" && row["to"] == "strings" && row["args"] == array() &&
            direct["schema"] == api_direct_schema && direct["profile"] == api_profile_id &&
            direct["observed"] == direct["expected"] && direct["fresh_processes"] == 2 &&
            direct["implementation_sha256"] == binding["header_sha256"] &&
            direct["callable"] == row["call"] &&
            direct["probe_sha256"] == digest(v5_root() / profile["probes"].asString()),
        "Draft binding differs from shared direct qualification");
  const auto cases = batch_cases(profile, object({{"rule", id}}));
  // The integration worker releases all programs from its top-level scratch.
  auto results = batch_ordinary(out, bundle, row, cases, true);
  fs::remove_all(out / "control-bundle");
  results["binding"] = binding["key"];
  results["binding_sha256"] = binding["binding_sha256"];
  results["standalone_sha256"] = sha(dump(direct));
  return results;
}

J apply_legacy_pilot_api_evidence(J contract, const Path &package, const J &row) {
  const auto evidence = package / "evidence";
  const auto registry = load(package / "sources.json");
  const auto profile = registry["qualification_batches"][api_profile_id];
  const auto id = row["id"].asString();
  const auto &rule = profile["acquired_rules"][id];
  const auto direct = load(evidence / "standalone.json")[id];
  const auto integration = load(evidence / "integration.json")[id];
  const auto &sequence = integration["sequence"];
  const auto binding = file_binding_identity(row, package / "bundle");
  const auto &header = contract["source"];
  const auto src = std::find_if(registry["sources"].begin(), registry["sources"].end(),
      [&](const J &s) { return s["id"] == profile["source"]; });
  check(src != registry["sources"].end() && header["id"] == (*src)["id"] &&
            header["revision"] == (*src)["revision"] && header["archive_sha256"] == (*src)["sha256"],
        "Shared qualification source contract differs from registry");
  check_api_input(*src, load(evidence / "inputs.json"), load(evidence / "api.json"), rule,
                  binding["header_sha256"]);
  const auto probes = load(evidence / "byte-sequence-probes.json");
  const auto cases = cases_for(probes, object({{"rule", id}}), J{});
  auto expected = array(), ordinary = array(), observed = array();
  for (const auto &test : cases) {
    expected.append(test["expected"]);
    if (test.get("direct_only", false).asBool())
      continue;
    for (const auto *dest : {"absent", "existing"})
      ordinary.append(array({test["name"], dest, 0, test["expected"]}));
  }
  for (const auto *dest : {"absent", "existing"})
    ordinary.append(array({"missing-input", dest, 1, J{}}));
  for (const auto &test : sequence["staged"]["cases"])
    observed.append(array({test["case"], test["destination_before"], test["exit"], test["value"]}));
  check(direct["schema"] == api_direct_schema && direct["profile"] == api_profile_id &&
            direct["callable"] == row["call"] &&
            direct["implementation_sha256"] == binding["header_sha256"] &&
            direct["inventory_sha256"] == digest(evidence / "inputs.json") &&
            direct["extraction_sha256"] == digest(evidence / "api.json") &&
            direct["client_sha256"] == digest(evidence / "path-part-client.cpp") &&
            probes["schema"] == profile["probe_schema"] &&
            direct["probe_sha256"] == digest(evidence / "byte-sequence-probes.json") &&
            direct["observed"] == expected && direct["expected"] == expected &&
            direct["fresh_processes"] == 2 && direct["mutation"]["expected"] == expected &&
            direct["mutation"]["observed"].isArray() &&
            direct["mutation"]["observed"] != expected &&
            sequence["binding"] == binding["key"] &&
            sequence["binding_sha256"] == binding["binding_sha256"] &&
            sequence["standalone_sha256"] == sha(dump(direct)) &&
            sequence["staged"]["chain"] == array({"read_lines", id, "write_texts"}) &&
            observed == ordinary &&
            sequence["removed_gaps"]["r"].asString().find(id) != std::string::npos &&
            integration["staged"]["result"] == "passed" &&
            integration["baseline"]["result"] == "no complete program" &&
            integration["removed"]["result"] == "no complete program",
        "Missing or inconsistent shared API qualification");

  const auto reviewed = annotation(contract["description"].asString(),
      object({{"origin", "acquired"}, {"binding", row}}), profile);
  contract["primary_family"] = reviewed["primary_family"];
  contract["interface"]["semantic_input"] = reviewed["interface"]["semantic_input"];
  for (const auto &facet : reviewed["facets"].getMemberNames())
    contract["facets"][facet] = reviewed["facets"][facet];
  auto claims = reviewed["claims"], signature = array();
  const std::map<std::string, std::string> references{
      {"source.json", "evidence/api.json"},
      {"client.cpp", "evidence/path-part-client.cpp"},
      {"spec.json", "evidence/byte-sequence-probes.json"},
      {"standalone.json", "evidence/standalone.json#" + id},
      {"integration.json", "evidence/integration.json#" + id}};
  for (const auto &name : claims.getMemberNames()) {
    auto &claim = claims[name];
    for (auto &ref : claim["evidence"])
      ref = references.at(ref.asString());
    if (claim["status"] == "observed")
      signature.append(name);
  }
  contract["claims"] = claims;
  contract["property_signature"] = signature;
  contract["fingerprint"] = object({{"suite_sha256", direct["probe_sha256"]},
      {"observations_sha256", sha(dump(direct["observed"]))},
      {"scope", "Frozen shared sequence probes on the recorded Linux toolchain"}});
  contract["qualification"]["scope"] =
      "Shared direct byte probes and ordinary plain and JSON file trials on the recorded Linux toolchain.";
  return contract;
}

namespace {
J plan_verified_backfill(const J &registry, const Path &package, const std::string &pin,
                         const std::string &profile_id, bool require_members) {
  const auto profile = registry["qualification_batches"][profile_id];
  const bool acquired = profile["origin"] == "acquired";
  const bool tar_alias = profile["probe_schema"] == tar_alias_probes;
  const bool decoded = profile["probe_schema"] == decoded_text_probes;
  const auto input = profile.get("input", "strings");
  check(profile.isObject() && (!acquired || profile["acquired_rules"].isObject()) &&
            profile["probe_schema"].isString() &&
            (input == "strings" ||
             (!acquired && input == directory_port && profile["probe_schema"] ==
                 "unllm.directory-reader-probes/1") ||
             (!acquired && decoded && input == "decoded_bytes") ||
             (!acquired && tar_alias && input == "in:application/x-tar" &&
                 profile["archive_rules"].isObject())) &&
            profile["rules"].isArray() && !profile["rules"].empty(),
        "Missing reviewed qualification batch");
  const auto src = sources()[profile["source"].asString()];
  const Path member = profile["member"].asString();
  const auto compile_packages = profile.get("compile_packages", array());
  check(src["approval"] == "local-pilot" && (acquired ||
            (src["members"].isMember(member.string()) && member.parent_path() == "headers" &&
             member.extension() == ".hpp" && (!tar_alias || member == "headers/archive_ops.hpp"))) &&
            (compile_packages == array() ||
             (member == "headers/text_ops.hpp" && compile_packages == array({"Qt6Core"}))),
        "Unapproved or incompatible batch source");
  J report, contracts;
  if (acquired) {
    contracts = load(package / "contracts.json");
  } else {
    const auto ref = profile["reconciliation"];
    const auto frozen = bytes(project_file(runs, ref["path"].asString()));
    check(sha(frozen) == ref["sha256"].asString(), "Backfill reconciliation changed");
    report = parse(frozen);
    check(report["catalog_sha256"] == pin && report["active_manifest_sha256"] == base_hash &&
              report["needs_evidence_with_saved_interpretation_use"].empty(),
          "Backfill parent differs from reviewed priority");
  }
  const auto bundle = package / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  auto inventory = array(), candidates = object();
  const auto rules = strings(profile["rules"]);
  const auto header = member.filename().string();
  const auto control = profile["control"];
  const auto active = report.get("active_bindings", array());
  for (const auto &row : rows) {
    J contract;
    if (acquired) {
      for (const auto &entry : contracts) {
        const auto &iface = entry["interface"];
        if (entry["source"]["id"] == src["id"] && entry["provider_id"] == row["brick"] &&
            entry["capability_id"] == row["effect"] && iface["structural_input"] == row["from"] &&
            iface["structural_output"] == row["to"] && iface["callable"] == row["call"]) {
          check(contract.isNull(), "Ambiguous acquired binding match");
          contract = entry;
        }
      }
    }
    if (acquired ? contract.isNull() : row["header"] != header)
      continue;
    const auto record = file_binding_identity(row, bundle);
    if (!acquired)
      check(record["header_sha256"] == src["members"][member.string()][1u], "Retained family header mismatch");
    const auto id = row["id"].asString();
    check(std::regex_match(id, std::regex("[a-z][a-z0-9_]*")), "Invalid batch binding ID");
    const auto state = std::find_if(active.begin(), active.end(), [&](const J &entry) {
      return entry["binding"]["key"] == record["key"] &&
             entry["binding"]["binding_sha256"] == record["binding_sha256"];
    });
    std::string disposition = "pending", reason;
    if (!acquired && state == active.end())
      reason = "Binding has no reviewed legacy lineage";
    else if (!acquired && (*state)["disposition"] != "pending-qualification") {
      disposition = "existing";
      reason = "Binding already has reviewed evidence";
    } else if (std::find(rules.begin(), rules.end(), id) == rules.end() ||
               (acquired && !profile["acquired_rules"].isMember(id)) ||
               (tar_alias && !profile["archive_rules"].isMember(id)))
      reason = tar_alias ? "No approved TAR alias probe with prior sibling evidence"
                         : "No approved probe rule for this binding";
    else if (row["from"] != input || row["to"] != "strings" ||
             (decoded ? (!row["args"].isNull() || !row["effect"].isNull())
                      : (row["args"] != array() || row["effect"] != id)) ||
             !(tar_alias ? (row["call"] == "bricks::archives::names<>" ||
                            row["call"] == "bricks::archives::names<AE_IFREG>")
                          : std::regex_match(row["call"].asString(),
                                    std::regex("(bricks|brick_miner)::[a-z][a-z_0-9]*"))))
      reason = "Binding differs from the approved batch call shape";
    else {
      auto job = object({{"binding", row}, {"record", record}, {"rule", id}, {"control", false}});
      job["origin"] = acquired ? "acquired" : "retained";
      if (acquired)
        job["acquired_contract"] = contract;
      if (tar_alias) {
        const auto &rule = profile["archive_rules"][id];
        const auto predecessor = std::find_if(active.begin(), active.end(), [&](const J &entry) {
          const auto &key = entry["binding"]["key"];
          return key["binding_id"] == rule["zip_sibling"] &&
                 key["component_id"] == row["brick"] && key["from"] == "in:application/zip" &&
                 entry["binding"]["call"] == row["call"] &&
                 entry["binding"]["header_sha256"] == record["header_sha256"];
        });
        check(predecessor != active.end() && (*predecessor)["disposition"] ==
                  "detached-current-parent" && (*predecessor)["evidence"]["catalog_sha256"] == pin,
              "Missing reviewed ZIP sibling evidence for " + id);
        job["predecessor"] = (*predecessor)["evidence"];
      }
      check(!candidates.isMember("qualify-" + id), "Duplicate batch job ID " + id);
      candidates["qualify-" + id] = job;
      if (control["binding"] == id) {
        check(control["rule"].isString() && control["rule"] != id, "Invalid seeded oracle control");
        job["control"] = true;
        job["rule"] = control["rule"];
        candidates["qualify-control"] = job;
      }
      disposition = "scheduled";
      reason = "Reviewed source, ABI and evidence rule";
    }
    inventory.append(object({{"binding", record["key"]}, {"disposition", disposition},
                              {"origin", acquired ? "acquired" : "retained"},
                              {"reason", reason}}));
  }
  check(!require_members || !inventory.empty(), "No catalog bindings match the reviewed batch source");
  return object({{"schema", schema}, {"parent", package.string()}, {"parent_sha256", pin},
                 {"profile", profile}, {"inventory", inventory}, {"candidates", candidates}});
}
} // namespace

J plan_backfill(const J &registry, const Path &package, const std::string &pin,
                const std::string &profile_id) {
  check_corpus(package);
  verify(package, pin);
  return plan_verified_backfill(registry, package, pin, profile_id, true);
}

J plan_unattended(const J &registry, const Path &package, const std::string &pin,
                  const Path &catalog, const std::string &catalog_pin,
                  const Path &gap_batch, const std::string &gap_pin, const Path &producer_root,
                  const std::string &discovery_module, const J &cohort) {
  check_corpus(package);
  check_corpus(catalog);
  verify(package, pin);
  if (catalog != package || catalog_pin != pin)
    verify(catalog, catalog_pin);
  J chosen = object({{"schema", schema}, {"parent", package.string()}, {"parent_sha256", pin},
                     {"profile", object()}, {"inventory", array()}, {"candidates", object()}});
  if (!gap_batch.empty() || !producer_root.empty()) {
    auto nomination = producer_root.empty() ? plan_gap_nominations(registry, gap_batch, gap_pin, discovery_module)
                                           : plan_producer_gap_nominations(registry, producer_root, discovery_module,
                                                                          catalog, catalog_pin);
    nomination["schema"] = "unllm.unattended-nomination/1";
    nomination["comparison_package"] = catalog.string();
    nomination["comparison_manifest_sha256"] = catalog_pin;
    nomination["selection_policy"] = "Static nomination of checked catalog-review exports against their original catalogs.";
    attach_gap_comparison_coverage(nomination);
    chosen["nomination"] = std::move(nomination);
    return chosen;
  }
  const auto bundle = catalog / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  std::map<std::string, J> catalog_rows;
  std::map<std::string, std::string> qualified;
  for (const auto &row : rows) {
    auto record = file_binding_identity(row, bundle);
    check(catalog_rows.emplace(record["logical_id"].asString(), record).second,
          "Duplicate comparison catalog binding identity");
  }
  for (const auto &contract : load(catalog / "contracts.json")) {
    if (contract["qualification"]["level"] != "ordinary-emission-tested")
      continue;
    const auto &iface = contract["interface"];
    const auto row = select_binding(rows, contract["capability_id"].asString(),
        contract["provider_id"].asString(), iface["structural_input"].asString(),
        iface["structural_output"].asString());
    check(iface["callable"] == row["call"], "Comparison catalog callable differs");
    const auto record = file_binding_identity(row, bundle);
    check(qualified.emplace(record["logical_id"].asString(), sha(dump(contract))).second,
          "Ambiguous comparison catalog contract");
  }
  const auto exact_file = catalog / "qualified-bindings.json";
  if (fs::is_regular_file(exact_file)) {
    const auto exact = load(exact_file);
    for (const auto &entry : exact["records"]) {
      const auto &binding = entry["binding"];
      const auto &id = binding["logical_id"].asString();
      check(binding["qualification"] == "ordinary-emission-tested" &&
                catalog_rows.contains(id) &&
                binding["binding_sha256"] == catalog_rows.at(id)["binding_sha256"] &&
                binding["header_sha256"] == catalog_rows.at(id)["header_sha256"] &&
                qualified.emplace(id, binding["contract_sha256"].asString()).second,
            "Comparison catalog exact binding differs");
    }
  }

  auto scans = object();
  std::set<std::string> discovered, nominated, duplicates, conflicts;
  std::string selected;
  unsigned selected_count = 0;
  const bool later_cohort = cohort["number"].asUInt() > 1;
  const auto &profiles = registry["qualification_batches"];
  for (const auto &id : profiles.getMemberNames()) {
    const auto &profile = profiles[id];
    auto scan = object({{"source", profile["source"]}, {"preselected_rules", profile["rules"]},
                        {"probe_schema", profile["probe_schema"]}, {"probes", profile["probes"]},
                        {"client", profile["client"]}, {"frozen_review", profile["reconciliation"]}});
    if (profile["origin"] != "acquired") {
      const auto &ref = profile["reconciliation"];
      const auto content = bytes(project_file(runs, ref["path"].asString()));
      check(sha(content) == ref["sha256"].asString(), "Backfill reconciliation changed");
      const auto review_pin = parse(content)["catalog_sha256"].asString();
      scan["reviewed_parent_sha256"] = review_pin;
      if (review_pin != pin) {
        scan["state"] = "different-reviewed-parent";
        scans[id] = scan;
        continue;
      }
    }
    auto plan = plan_verified_backfill(registry, package, pin, id, false);
    auto &jobs = plan["candidates"];
    auto removals = array();
    unsigned count = 0;
    bool control_needed = false;
    for (auto &row : plan["inventory"]) {
      const auto logical_id = compact_hash(row["binding"]);
      discovered.insert(logical_id);
      if (row["disposition"] != "scheduled")
        continue;
      nominated.insert(logical_id);
      const auto job = "qualify-" + row["binding"]["binding_id"].asString();
      const auto &record = jobs[job]["record"];
      const auto current = catalog_rows.find(logical_id);
      check(record["logical_id"] == logical_id, "Nomination differs from the scheduled binding");
      if (current != catalog_rows.end() && current->second != record) {
        conflicts.insert(logical_id);
        row["disposition"] = "catalog-identity-conflict";
        row["reason"] = "Current raw binding or implementation differs";
        removals.append(job);
      } else if (qualified.contains(logical_id)) {
        duplicates.insert(logical_id);
        row["disposition"] = "catalog-duplicate";
        row["reason"] = "Exact implementation already qualified in the comparison catalog";
        row["comparison_contract_sha256"] = qualified.at(logical_id);
        removals.append(job);
      } else if (later_cohort) {
        row["disposition"] = "outside-exploratory-continuation";
        row["reason"] = "Foundational work is scheduled only at the start of the same survey";
        removals.append(job);
      } else {
        ++count;
        control_needed |= jobs.isMember("qualify-control") &&
            jobs["qualify-control"]["record"]["logical_id"] == logical_id;
      }
    }
    for (const auto &job : removals)
      jobs.removeMember(job.asString());
    if (!control_needed)
      jobs.removeMember("qualify-control");
    scan["state"] = count ? "eligible" : "no-eligible-bindings-after-filtering";
    scan["eligible_bindings"] = count;
    scan["inventory"] = plan["inventory"];
    scans[id] = scan;
    if (count > selected_count) {
      selected_count = count;
      selected = id;
      chosen = plan;
    }
  }
  chosen["nomination"] = object({
      {"schema", "unllm.unattended-nomination/1"},
      {"comparison_package", catalog.string()}, {"comparison_manifest_sha256", catalog_pin},
      {"selection_policy", "One reviewed family per batch. Most eligible bindings, then ascending profile ID."},
      {"profiles", scans}, {"selected_profile", selected.empty() ? J() : J(selected)},
      {"counts", object({{"discovered_bindings", Json::UInt64(discovered.size())},
                         {"approved_nominations", Json::UInt64(nominated.size())},
                         {"catalog_duplicates", Json::UInt64(duplicates.size())},
                         {"catalog_identity_conflicts", Json::UInt64(conflicts.size())},
                         {"scheduled_bindings", selected_count},
                         {"deferred_bindings", Json::UInt64(nominated.size() - duplicates.size() -
                                                           conflicts.size() - selected_count)}})}});
  const auto pending = plan_discovery_families(registry, catalog_pin);
  if (!pending.empty())
    chosen["nomination"]["pending_families"] = pending;
  auto &nomination = chosen["nomination"];
  nomination["exploratory"] = exploratory_batch(registry,catalog,catalog_pin,{},cohort,chosen);
  if (registry.isMember("exploratory_family_preparation"))
    nomination["family_preparation"] = prepare_registered_utc_family(registry,nomination["exploratory"],catalog_pin);
  if (cohort.isObject() && registry.isMember("exploratory_digest_preparation"))
    nomination["digest_reference_preparation"] = prepare_exploratory_digest_references(registry,nomination["exploratory"]);
  if (cohort["number"].asUInt() == 1 && registry.isMember("exploratory_digest_preparation"))
    nomination["documented_digest_batch"] = prepare_documented_digest_batch(registry,nomination["exploratory"]);
  return chosen;
}

std::vector<Job> backfill_jobs(const J &batch, const J &registry) {
  if (batch["schema"] == family_batch_schema)
    return family_batch_jobs(batch);
  check(batch["schema"] == schema && batch["candidates"].isObject(), "Unknown backfill plan");
  std::vector<Job> jobs;
  for (const auto &name : batch["candidates"].getMemberNames()) {
    check(std::regex_match(name, std::regex("qualify-[a-z][a-z0-9_]*")), "Invalid backfill job name");
    const auto &candidate = batch["candidates"][name];
    jobs.push_back({name, batch["profile"]["source"].asString(),
                    candidate["origin"] == "acquired" ? "api" : "direct",
                    "foundational", candidate["control"].asBool() ? 1u : 0u, {}});
  }
  const auto replay = exploratory_replay(batch);
  if (!replay.isNull()) {
    const auto &approval = replay["approval"], &scope = approval["job"];
    unsigned selected = 0;
    for (auto job : pilot_jobs(registry)) {
      if (job.name != "inventory" &&
          (job.source != approval["source"].asString() || job.route != scope["route"].asString()))
        continue;
      job.stream = "exploratory";
      jobs.push_back(std::move(job));
      ++selected;
    }
    check(selected == 3, "Reviewed replay lacks the existing pilot inventory, extraction and test phases");
  }
  return jobs;
}

void qualify_batch_member(const J &batch, const std::string &name, const Path &out) {
  check(batch["schema"] == schema && batch["candidates"].isMember(name), "Unscheduled backfill worker");
  const Path package = batch["parent"].asString(), stage = out / ".stage";
  const auto pin = batch["parent_sha256"].asString();
  verify(package, pin);
  const auto &profile = batch["profile"], &candidate = batch["candidates"][name];
  if (profile["probe_schema"] == tar_alias_probes) {
    qualify_tar_alias(batch, candidate, out);
    return;
  }
  if (profile["probe_schema"] == decoded_text_probes) {
    qualify_decoded_text(batch, candidate, out);
    return;
  }
  const auto &row = candidate["binding"], &record = candidate["record"];
  const auto source_id = profile["source"].asString(), id = row["id"].asString();
  const bool acquired = candidate["origin"] == "acquired";
  const bool directory = row["from"] == directory_port;
  const auto registry = sources();
  const auto &src = registry[source_id];
  const auto bundle = package / "bundle";
  const auto defs = load(bundle / "providers/contracts.json");
  const auto meaning = defs["outcomes"][id]["meaning"].asString();
  check(std::count(defs["providers"].begin(), defs["providers"].end(), row) == 1 &&
            file_binding_identity(row, bundle) == record,
        "Changed scheduled binding");
  J source, gallery;
  if (acquired) {
    check(candidate["acquired_contract"]["description"] == meaning,
          "Acquisition description differs from planner effect");
    source = acquired_source(stage, package, candidate, profile, src);
  } else {
    const auto example_source = profile.get("example_source", source_id).asString();
    const auto &example = registry[example_source];
    const auto doc = archive_member(src, src["documentation"].asString());
    check(example["approval"] == "local-pilot" &&
              example["documentation_sha256"] == src["documentation_sha256"],
          "Archive example has a different operation declaration or approval");
    const auto examples = archive_member(example, example["examples"].asString());
    check(sha(doc) == src["documentation_sha256"].asString() &&
              sha(examples) == example["examples_sha256"].asString(),
          "Changed retained family upstream evidence");
    const auto declaration = id + "|" + row["from"].asString() + "|" +
                             row["to"].asString() + "|" + row["call"].asString() + "||" + meaning;
    check(doc.find("\n" + declaration + "\n") != std::string::npos,
          "Changed scheduled path declaration");
    source = retained_source(stage, source_id, "project-LICENSE");
    for (const auto &member : src["members"].getMemberNames())
      check(digest(project_file(bundle, member)) == src["members"][member][1u].asString(),
            "Staged provider dependency differs from approved archive: " + member);
    if (example_source != source_id) {
      source["usage"] = example["examples"];
      source["example_source"] = object({{"source_id", example_source},
          {"revision", example["revision"]}, {"archive_sha256", example["sha256"]},
          {"member", example["examples"]}, {"member_sha256", example["examples_sha256"]}});
    }
    source["declaration"] = declaration;
    gallery = parse(examples);
    if (directory)
      source["archived_example"] = gallery["cases"][id];
  }
  source["binding"] = row;
  source["probe_schema"] = profile["probe_schema"];
  write(stage / "source.json", source);
  save_file_registry(stage, src, v5_root() / "sources.json", "");
  fs::copy_file(project_file(v5_root(), profile["client"].asString()), stage / "client.cpp");
  const auto cases = directory ? directory_cases(profile, candidate, gallery)
                               : batch_cases(profile, candidate, gallery);
  write(stage / "spec.json", object({{"binding", record["key"]}, {"cases", cases},
                                      {"rule", candidate["rule"]}}));
  const auto tools = file_qualification_tools();
  const auto scratch = out / ".test-programs", exe = scratch / "direct";
  fs::create_directory(scratch);
  const auto client = stage / "client.cpp", header = stage / "original/headers" / record["header"].asString();
  J direct;
  if (directory) {
    compile_batch_client(exe, client, header, row);
    direct = direct_directory(out, exe, cases);
  } else {
    auto packages = strings(profile.get("compile_packages", array()));
    packages.push_back("jsoncpp");
    direct = direct_sequence(exe, client, header, row, cases, profile["acquired_rules"][id], packages);
  }
  const auto &expected = direct["expected"], &observed = direct["observed"];
  const bool matches = observed == expected;
  auto result = object({{"binding", record["key"]}, {"origin", candidate["origin"]},
                        {"control", candidate["control"]}});
  if (!matches || candidate["control"].asBool()) {
    check(!matches, "Seeded qualification control unexpectedly passed");
    result["disposition"] = "rejected";
    result["reason"] = "Direct executable disagrees with the reviewed probe oracle";
    result["binary_sha256"] = digest(exe);
    result["expected"] = expected;
    result["observed"] = observed;
    fs::remove_all(scratch);
    write(out / "result.json", result);
    return;
  }
  write(stage / "standalone.json",
        object({{"observed", observed}, {"fresh_processes", direct["fresh_processes"]}}));
  write(stage / "environment.json", path_client_environment(exe, tools));
  write(stage / "integration.json", batch_ordinary(out, bundle, row, cases, acquired));
  write(stage / "annotation.json", annotation(meaning, candidate, profile));
  check(tools == file_qualification_tools(), "Changed batch qualification toolchain");
  const auto contract = file_contract(stage, package, record, src, stage / "sources.json");
  const auto manifest = seal_file_qualification(out, package, pin, array({record}), 0, contract);
  result["disposition"] = "qualified";
  result["manifest_sha256"] = digest(manifest);
  result["manifest"] = "stage/manifest.json";
  write(out / "result.json", result);
}
} // namespace v5
