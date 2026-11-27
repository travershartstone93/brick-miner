#include "bundle.hpp"
#include "migration_reports.hpp"
#include "pilot.hpp"
#include <QScopeGuard>
#include <QStandardPaths>
#include <algorithm>
#include <set>
#include <sstream>

namespace v5 {
namespace {
const Path runtime = "runtime/duckdb/lib";
const Path group_history = "qualifications/row-operations";

struct RowScope {
  std::string operation, source_id, fixture, output, unit;
  J arguments;
  std::string qualification, fingerprint;
  std::string observation_key{}, call_count_key{}, domain_kind{};
  std::string source_family = "relational";
  bool report() const { return operation == "report_fields"; }
  bool groups() const { return operation == "group_rows"; }
  bool selects() const { return operation == "select_group_row"; }
  bool aggregates() const { return operation == "aggregate_groups"; }
  bool text_length() const { return operation == "field_text_length"; }
  bool group_transform() const { return selects() || aggregates(); }
  bool row_kernels() const { return groups() || group_transform(); }
  bool scoped_transform() const { return !domain_kind.empty(); }
  bool filter() const { return !report() && !scoped_transform(); }
  Path origin() const {
    if (row_kernels())
      return group_history;
    return Path("qualifications/shared") / source_family;
  }
  std::string kernel() const {
    if (row_kernels())
      return "libbrick_row_kernels.so";
    return "lib" + pkg_config() + ".so";
  }
  std::string pkg_config() const {
    if (row_kernels())
      return "brick-row-kernels";
    return "brick_shared_" + source_family;
  }
};

J row_kernel_materials(const Path &stage, const Path &bundle, const Path &base,
                       const J &src, const J &debug, const J &row,
                       const RowScope &scope, J receipt) {
  const auto original = bundle / group_history / "native";
  const auto prior = load(original / "provenance.json");
  const auto &partition = prior["physical_partition"];
  auto library = bundle / runtime / scope.kernel();
  const auto symbols = run({"nm", "-D", "--defined-only", library});
  auto check_execution = [&](const std::string &unit, const J &symbol) {
    const auto &observed = prior["native_checks"]["executed_source_functions"][unit];
    check(symbols.find(" " + symbol.asString() + "\n") != std::string::npos &&
              std::find(observed.begin(), observed.end(), symbol) != observed.end(),
          "missing linked or historical execution evidence for " + unit);
  };
  const auto register_file = original / "register.cpp";
  check(prior["source"]["source_id"] == src["upstream_source_id"] &&
            prior["source"]["signer"] == src["signer"] &&
            prior["outputs"][scope.kernel()] == receipt["kernel_sha256"] &&
            prior["outputs"]["register.cpp"].asString() ==
                digest(register_file) &&
            partition["method"] == "FindOrCreateGroupsInternal" &&
            symbols.find(" brick_register_row_kernels\n") != std::string::npos,
        "group kernel provenance or linked symbols differ");
  const auto partition_unit = partition["source"].asString();
  check_execution(partition_unit, partition["symbol"]);
  const auto &factories = prior["factories"];
  std::set<std::string> units{partition_unit};
  auto verify_factory = [&](const char *name, const char *cls,
                            const char *method, const char *symbol) {
    const auto &factory = factories[name];
    check(factory["cls"] == cls && factory["method"] == method,
          "retained row factory changed: " + std::string(name));
    const auto unit = factory["source"].asString();
    check_execution(unit, symbol);
    units.insert(unit);
    return factory;
  };
  if (scope.selects()) {
    receipt["selection_factories"] = object(
        {{"brick_first", verify_factory("brick_first", "FirstFun", "GetFunctions",
                                        "_ZN6duckdb8FirstFun12GetFunctionsEv")},
         {"brick_last", verify_factory("brick_last", "LastFun", "GetFunctions",
                                       "_ZN6duckdb7LastFun12GetFunctionsEv")}});
  } else if (scope.aggregates()) {
    receipt["aggregate_factories"] = object(
        {{"brick_count", verify_factory("brick_count", "CountFun", "GetFunctions",
                                        "_ZN6duckdb8CountFun12GetFunctionsEv")},
         {"brick_sum", verify_factory("brick_sum", "SumFun", "GetFunctions",
                                      "_ZN6duckdb6SumFun12GetFunctionsEv")}});
  } else {
    receipt["list_factory"] = verify_factory("brick_list", "ListFun", "GetFunction",
                                              "_ZN6duckdb7ListFun11GetFunctionEv");
  }

  const auto members = src["source_units"].getMemberNames();
  check(members == Strings(units.begin(), units.end()),
        "reviewed grouped source closure differs");
  auto extracted = stage.parent_path() / ".signed-group-units";
  fs::create_directory(extracted);
  Strings command{"bsdtar", "-xf", debug["archive"].asString(), "-C",
                  extracted};
  const Path prefix = "usr/src/debug/duckdb/duckdb";
  for (const auto &member : members)
    command.push_back((prefix / member).string());
  run(command);
  for (const auto &member : members) {
    const auto pin = digest(extracted / prefix / member);
    check(pin == src["source_units"][member].asString() &&
              pin == prior["upstream_files"][member].asString() &&
              pin == digest(original / "original" / member),
          "signed DuckDB row kernel member changed: " + member);
    fs::copy_file(extracted / prefix / member,
                  stage / "original" / Path(member).filename());
  }
  fs::remove_all(extracted);

  Strings headers{row["header"].asString()};
  if (scope.group_transform())
    headers.push_back("miner_group_rows.hpp");
  for (const auto &header : headers) {
    const auto adapter = bytes(bundle / "headers" / header);
    check(adapter == bytes(base / "headers" / header) &&
              adapter == run({"git", "-C", root, "show",
                              src["adapter_revision"].asString() +
                                  ":row-ops/mined/include/" + header}),
          "retained row adapter differs from original: " + header);
    save(stage / "original" / header, adapter);
    if (scope.group_transform())
      receipt["adapter_headers"][header] = sha(adapter);
  }
  retain_provider_abi(stage, bundle, src);
  const auto sdk = archive_member(src, "usr/include/duckdb.h");
  check(sha(sdk) == prior["outputs"]["duckdb.h"].asString() &&
            sdk == bytes(bundle / "runtime/duckdb/include/duckdb.h"),
        "retained DuckDB C SDK header differs from signed binary package");
  save(stage / "original/duckdb.h", sdk);
  fs::copy_file(register_file, stage / "original/register.cpp");
  fs::copy_file(original / "provenance.json", stage / "legacy-source.json");
  fs::copy_file(bundle / group_history / "contracts.json",
                stage / "legacy-contracts.json");
  receipt["source_units"] = src["source_units"];
  receipt["partition"] = partition;
  receipt["sdk_header_sha256"] = sha(sdk);
  receipt["registration_sha256"] = digest(register_file);
  receipt["historical_instrumentation_sha256"] =
      digest(original / "provenance.json");
  return receipt;
}

J verify_materials(const Path &stage, const Path &bundle, const Path &base,
                   const J &src, const J &row, const RowScope &scope) {
  const Path archive = src["archive"].asString();
  const auto recipe = archive.parent_path() / "PKGBUILD";
  const auto ring = arch_keyring(stage);
  const auto build = signed_build_info(src, recipe, ring);
  auto debug = src;
  debug["archive"] =
      (archive.parent_path() / src["debug_archive"].asString()).string();
  debug["sha256"] = src["debug_sha256"];
  debug["signature_sha256"] = src["debug_signature_sha256"];
  const auto debug_build = signed_build_info(debug, recipe, ring);
  const auto info = package_info(src, "duckdb");
  check(info.find("\nlicense = MIT\n") != std::string::npos,
        "signed package license changed");
  save(stage / "arch-pkginfo.txt", info);
  save(stage / "arch-pkgbuild.txt", bytes(recipe));
  save(stage / "notices/duckdb-LICENSE",
       archive_member(src, "usr/share/licenses/duckdb/LICENSE"));
  const auto packed = stage.parent_path() / "retained-duckdb.so";
  run({"bsdtar", "-xOf", archive, "usr/lib/libduckdb.so"}, {.output = packed});
  check(digest(packed) == digest(bundle / runtime / "libduckdb.so"),
        "retained DuckDB shared object differs from signed package");
  fs::remove(packed);
  const auto kernel = scope.kernel();
  const auto kernel_pin = digest(bundle / runtime / kernel);
  const auto links = runtime_files(
      bundle, base,
      {kernel, "libduckdb.so", "pkgconfig/" + scope.pkg_config() + ".pc"});
  auto result = object({{"binding", row},
                        {"source_id", scope.source_id},
                        {"kernel_sha256", kernel_pin},
                        {"arch_keyring_sha256", digest(ring)},
                        {"arch_signer", src["signer"]},
                        {"arch_buildinfo_sha256", sha(build)},
                        {"arch_debug_buildinfo_sha256", sha(debug_build)},
                        {"runtime_files", links}});
  fs::create_directories(stage / "original");
  if (scope.row_kernels()) {
    result = row_kernel_materials(stage, bundle, base, src, debug, row, scope, result);
    write(stage / "source.json", result);
    return result;
  }

  const auto origin = scope.origin();
  const auto provenance = load(bundle / origin / "source.json");
  const auto symbol = src["symbols"][0].asString();
  const auto unit = provenance["source_units"][symbol].asString();
  const auto definition = provenance["definitions"][symbol];
  Strings symbols{"nm", "--defined-only"};
  if (!scope.report())
    symbols.push_back("-D");
  symbols.push_back((bundle / runtime / kernel).string());
  check(provenance["source_id"] == src["upstream_source_id"] &&
            unit == scope.unit &&
            provenance["kernel_sha256"].asString() == kernel_pin &&
            definition["name"].isString() &&
            run(symbols).find(" " + definition["name"].asString() + "\n") !=
                std::string::npos,
        "retained DuckDB symbol, source unit or kernel differs");
  const auto source = stage / "original" / Path(unit).filename();
  run({"bsdtar", "-xOf", debug["archive"].asString(),
       "usr/src/debug/duckdb/duckdb/" + unit},
      {.output = source});
  const auto source_pin = digest(source);
  check(source_pin == src["source_unit_sha256"].asString() &&
            (!scope.scoped_transform() ||
             source_pin == provenance["headers"][unit].asString()),
        "signed relational source member differs");
  retain_adapter(stage, bundle, origin, src, row, provenance,
                 "shared/" + scope.source_family + "/adapter.cpp");
  const auto table = bytes(bundle / origin / "table.hpp");
  check(table ==
            run({"git", "-C", root, "show",
                 src["adapter_revision"].asString() + ":shared/table.hpp"}),
        "retained table implementation differs from original");
  save(stage / "original/table.hpp", table);
  result["upstream_symbol"] = definition;
  result["source_unit"] = unit;
  result["source_unit_sha256"] = source_pin;
  write(stage / "source.json", result);
  return result;
}

bool json_destination(const RowScope &scope, const J &trial) {
  return scope.operation == "reachable_nodes" &&
         trial["output_format"] == "application/json";
}

bool article_titles(const RowScope &scope, const J &trial) {
  return scope.text_length() && trial["article_titles"] == true;
}

J goal(const RowScope &scope, const J &trial, bool tsv = false) {
  auto steps = array();
  const bool titles = article_titles(scope, trial);
  if (titles)
    steps.append(object(
        {{"outcome", "xml_records"},
         {"parameters", object({{"records", "/feed/article"},
                                {"fields", "@editor,@section,@state,title"}})}}));
  if (scope.group_transform())
    steps.append(object({{"outcome", "group_rows"}, {"parameters", trial["group"]}}));
  steps.append(object({{"outcome", scope.operation}, {"parameters", trial["parameters"]}}));
  if (titles) {
    check(trial["parameters"] == object({{"column", 3}}) && trial["fields"] == "1,3",
          "XML title fixture must use the retained H048 projection");
    steps.append(object({{"outcome", "group_rows"},
                         {"parameters", object({{"keys", "1"}, {"group_order", "asc"}})}}));
    steps.append(object({{"outcome", "select_group_row"},
                         {"parameters", object({{"which", "first"},
                                                {"order_by", "4:num:desc"},
                                                {"result_order", "group"}})}}));
  }
  if (scope.filter()) {
    steps.append(object({{"outcome", "ordered_column"},
                         {"parameters", object({{"column", 0}})}}));
  } else if (scope.scoped_transform() && scope.output == "rows") {
    if (scope.groups() && trial["count"].asBool())
      steps.append(
          object({{"outcome", "aggregate_groups"},
                  {"parameters", object({{"measure", "count"},
                                         {"value_column", 0},
                                         {"result_order", "group"}})}}));
    steps.append(
        object({{"outcome", "report_fields"},
                {"parameters", object({{"fields", trial["fields"]}})}}));
  }
  const char *format = tsv ? "text/tab-separated-values" : "text/plain";
  if (json_destination(scope, trial))
    format = "application/json";
  return spec_for(titles ? "application/xml" : "text/tab-separated-values", format,
                  object({{"operations", steps}, {"uncovered", array()}}));
}

J ordinary(const Path &work, const Path &bundle, const Path &base, const J &row,
           const J &spec, const RowScope &scope, const Path &tsv) {
  const auto chain =
      scope.report() ? array({"tab_records", "report_fields", "write_lines"})
                     : array({"tab_records", "op_0_filter_records",
                              "op_1_column", "write_lines"});
  auto report = object({{"trials", array()}});
  if (!scope.scoped_transform())
    report["chain"] = chain;
  std::map<std::string, Path> arms{{"baseline", base}, {"staged", bundle}};
  if (!tsv.empty()) {
    arms.emplace("tsv", tsv);
    if (scope.report())
      report["tsv_chain"] = array({"tab_records", "report_fields", "write_tsv_lines"});
  }
  for (const auto &trial : spec["ordinary"]) {
    const auto name = trial["name"].asString();
    const auto spec = goal(scope, trial);
    auto result = object({{"name", name}, {"goal", spec}});
    auto expected = chain;
    if (article_titles(scope, trial)) {
      expected = array({"op_0_xml_records", "op_1_field_text_length", "op_2_group_rows",
                        "op_3_select_group_row", "op_4_report_fields", "write_lines"});
      result["chain"] = expected;
    } else if (scope.groups()) {
      expected =
          trial["count"].asBool()
              ? array({"tab_records", "op_0_group_rows",
                       "op_1_aggregate_groups", "op_2_report_fields",
                       "write_lines"})
              : array({"tab_records", "op_0_group_rows", "flatten_row_groups",
                       "op_1_report_fields", "write_lines"});
      result["chain"] = expected;
    } else if (scope.group_transform()) {
      expected = array({"tab_records", "op_0_group_rows", "op_1_" + scope.operation,
                        "op_2_report_fields", "write_lines"});
      result["chain"] = expected;
    } else if (scope.operation == "reachable_nodes") {
      expected = array({"tab_records", scope.operation,
                        json_destination(scope, trial) ? "write_texts" : "write_lines"});
      result["chain"] = expected;
    } else if (scope.scoped_transform()) {
      expected = array({"tab_records", "op_0_" + scope.operation,
                        "op_1_report_fields", "write_lines"});
      result["chain"] = expected;
    }
    for (const auto &[arm, catalog] : arms) {
      auto dir = work / arm / name;
      auto exe = work / ".test-programs" / (arm + "-" + name);
      const auto explicit_tsv = arm == "tsv";
      const auto selected_goal = explicit_tsv ? goal(scope, trial, true) : spec;
      auto selected_chain = expected;
      if (explicit_tsv) {
        result["tsv_goal"] = selected_goal;
        selected_chain[selected_chain.size() - 1] = "write_tsv_lines";
        if (scope.text_length())
          result["tsv_chain"] = selected_chain;
      }
      const auto compiled = complete_file_plan(
          catalog, dir, selected_goal, selected_chain);
      build_emission(compiled, dir, exe, "g++-15");
      auto observations = array();
      for (const auto &fixture : trial["cases"]) {
        const auto case_name = fixture["name"].asString();
        for (const bool existing : {false, true}) {
          auto input =
              dir / "cases" / case_name / (existing ? "present" : "absent");
          save(input / "input", fixture["input"].asString());
          auto dest = input / "output";
          const std::string sentinel = "unchanged output\n";
          if (existing)
            save(dest, sentinel);
          auto cmd = duckdb_sandbox(exe, input, catalog);
          append(cmd, {"/probe", "input", "output"});
          auto proc = execute(cmd, {.seconds = 10, .probe_limits = true});
          const bool failure = fixture.get("error", false).asBool();
          check(proc.status == (failure ? 1 : 0) &&
                    fs::exists(dest) == (!failure || existing),
                "unexpected emitted relational exit or output presence " +
                    case_name);
          J output;
          if (fs::exists(dest)) {
            check(bytes(dest) ==
                      (failure ? sentinel : fixture["output"].asString()),
                  "emitted relational program changed output bytes " +
                      case_name);
            output = bytes(dest);
          }
          observations.append(object({{"case", case_name},
                                      {"destination_existed", existing},
                                      {"exit", proc.status},
                                      {"output", output}}));
        }
      }
      result[arm] = object({{"source_sha256", digest(dir / "component.hpp")},
                            {"program_sha256", digest(exe)},
                            {"observations", observations}});
    }
    check(result["baseline"] == result["staged"],
          "retained program differs between baseline and staged programs");
    if (!tsv.empty())
      check(result["staged"]["observations"] == result["tsv"]["observations"],
            "explicit TSV differs from the retained plain writer");
    report["trials"].append(result);
  }
  auto removed = [&](const Path &catalog, bool explicit_tsv) {
    auto cut = work / "control-bundle";
    if (explicit_tsv)
      cut /= "tsv";
    write_tree(cut, remove_binding(read_tree(catalog), row));
    auto gaps = array();
    for (const auto &trial : spec["ordinary"]) {
      const auto result =
          plan(cut, goal(scope, trial, explicit_tsv),
               work / (explicit_tsv ? "removed-tsv" : "removed") /
                   trial["name"].asString());
      check(result["providers"].isArray() && result["providers"].empty() &&
                result["interpretation_errors"].empty() &&
                result["gaps"]["r"].asString().find(scope.operation) !=
                    std::string::npos,
            "exact relational row removal left a provider chain");
      gaps.append(result["gaps"]);
    }
    auto receipt =
        object({{"bundle_sha256", digest(cut / "SHA256SUMS")}, {"gaps", gaps}});
    if (scope.row_kernels()) {
      const auto providers =
          load(cut / "providers/contracts.json")["providers"];
      const auto keep = scope.group_transform() ? "group_rows" : "flatten_row_groups";
      auto sibling = std::find_if(providers.begin(), providers.end(), [&](const auto &p) {
        return p["id"] == keep && p["brick"] == "miner_group_rows";
      });
      check(sibling != providers.end(),
            "exact removal lost the retained group binding");
      receipt[scope.group_transform() ? "retained_grouping" : "retained_sibling"] = *sibling;
    }
    return receipt;
  };
  report["removed"] = removed(bundle, false);
  if (!tsv.empty())
    report["removed_tsv"] = removed(tsv, true);
  return report;
}

J observe(const Path &work, const Path &stage, const Path &bundle,
          const J &source, const J &spec, const RowScope &scope) {
  const auto compiler_options = flags({"jsoncpp", scope.pkg_config()});
  auto exe = work / ".test-programs/client";
  Strings command{"g++-15",           "-std=c++17",         "-O1", "-I",
                  stage / "original", stage / "client.cpp", "-o",  exe};
  append(command, compiler_options);
  run(command);
  auto env = path_client_environment(exe, file_qualification_tools());
  for (const auto *tool : {"gpgv", "bsdtar", "nm", "ldd"})
    env["tool_sha256"][tool] =
        digest(QStandardPaths::findExecutable(tool).toStdString());
  std::istringstream linked(
      run({"ldd", exe},
          {.environment = {{"LD_LIBRARY_PATH", (bundle / runtime).string()}}}));
  auto libraries = object();
  const auto kernel = scope.kernel();
  for (std::string line; std::getline(linked, line);) {
    std::istringstream fields(line);
    std::string name, arrow, path;
    if (fields >> name >> arrow >> path && arrow == "=>" &&
        (name == kernel || name == "libduckdb.so")) {
      check(fs::canonical(path) == fs::canonical(bundle / runtime / name),
            "standalone client resolved the wrong retained runtime");
      libraries[name] = digest(path);
    }
  }
  check(libraries.size() == 2, "standalone client lacks retained runtime");
  for (const auto &file : source["runtime_files"])
    if (libraries.isMember(file["path"].asString()))
      check(libraries[file["path"].asString()] == file["sha256"],
            "standalone library digest mismatch");
  env["retained_libraries"] = libraries;
  env["compiler_flags"] = string_array(compiler_options);
  write(stage / "environment.json", env);

  auto cmd = duckdb_sandbox(exe, {}, bundle);
  append(cmd, {"--ro-bind", stage / "spec.json", "/spec", "/probe", "/spec"});
  const auto first = parse(run(cmd, {.seconds = 30, .probe_limits = true}));
  check(first["errors"].size() == spec["errors"].size() &&
            parse(run(cmd, {.seconds = 30, .probe_limits = true})) == first,
        "standalone relational suite failed to reproduce");
  if (!scope.filter()) {
    check(first[scope.observation_key].size() ==
              spec["direct"].size(),
          "incomplete direct relational observations");
    return object(
        {{"fresh_processes", 2},
         {scope.call_count_key, 2},
         {"observations", first}});
  }
  check(first["comparisons"].size() == 24,
        "incomplete direct filter observations");
  return object({{"fresh_processes", 2},
                 {"visits_per_comparison", 2},
                 {"observations", first}});
}
J detached_manifest(const Path &stage, const std::string &pin,
                    const std::string &parent, const std::string &schema) {
  const auto raw = bytes(stage / "manifest.json");
  const auto manifest = parse(raw);
  check(sha(raw) == pin && manifest["schema"] == schema.c_str() &&
            manifest["catalog_sha256"].asString() == parent &&
            manifest["active_manifest_sha256"] == base_hash.c_str() &&
            manifest["files"].isObject() && !manifest["files"].empty(),
        "detached evidence manifest or catalog changed");
  for (const auto &member : manifest["files"].getMemberNames())
    check(digest(project_file(stage, member)) ==
              manifest["files"][member].asString(),
          "detached evidence file changed: " + member);
  return manifest;
}

void check_test_receipt(const Path &stage, const J &files) {
  check(files.isMember("tested-programs.json"),
        "missing sealed predecessor member: tested-programs.json");
  const auto tested = load(stage / "tested-programs.json");
  for (const auto *name : {"standalone", "integration", "environment", "spec"}) {
    const auto file = std::string(name) + ".json";
    check(files.isMember(file) && tested[std::string(name) + "_sha256"] == files[file],
          "detached test receipt differs from sealed " + file);
  }
  check(tested["verdict"] == "passed", "detached evidence has no passing receipt");
}

J ranked_parent_binding(const J &raw, const Path &bundle, const J &ranked) {
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  check(std::count(rows.begin(), rows.end(), raw) == 1,
        "detached binding has no unique parent row");
  const auto expected = file_binding_identity(raw, bundle);
  const auto &key = expected["key"];
  check(key["binding_id"] == ranked["binding_id"] &&
            key["component_id"] == ranked["component_id"] &&
            key["from"] == ranked["from"] && key["to"] == ranked["to"] &&
            expected["binding_sha256"] == ranked["binding_sha256"] &&
            expected["header_sha256"] == ranked["header_sha256"],
        "detached binding differs from the next ranked binding");
  return expected;
}

void check_zip_name_scope(const Path &stage, const J &files, const J &contract,
                          const J &source, const J &rows) {
  for (const auto *file : {"archive-spelling.json", "spelling-observations.json"})
    check(files.isMember(file), "missing sealed ZIP pathname evidence: " + std::string(file));
  const auto job = retained_binding_job(v5_root() / "sources.json", "archive_files_zip");
  check(job["tests_sha256"].isString() &&
            files["archive-spelling.json"] == job["tests_sha256"],
        "ZIP pathname evidence uses a different spelling fixture");
  const auto approved = sources()["retained-zip-member-names"];
  const auto env = load(stage / "environment.json");
  check(approved["approval"] == "local-pilot" &&
            contract["source"]["id"] == approved["id"] &&
            contract["source"]["revision"] == approved["revision"] &&
            contract["source"]["archive_sha256"] == approved["sha256"] &&
            contract["source"]["source_registry_sha256"] == files["sources.json"] &&
            env["libarchive_version"] == "3.8.11\n" &&
            env["linked_libarchive_sha256"] ==
                approved["runtime"]["files"]["usr/lib/libarchive.so.13.8.11"],
        "ZIP pathname evidence differs from the approved source or runtime");
  const auto fixture = load(stage / "archive-spelling.json");
  const auto observations = load(stage / "spelling-observations.json");
  const auto direct = load(stage / "standalone.json")["cases"];
  const auto ordinary = load(stage / "integration.json");
  const auto &integrated = ordinary["staged"]["cases"];
  const auto &claim = contract["claims"]["refinements"];
  check(contract["interface"]["semantic_output"] == fixture["semantic_output"] &&
            claim["status"] == "observed" && claim["detail"] == fixture["refinements"] &&
            std::count(claim["evidence"].begin(), claim["evidence"].end(),
                       J("spelling-observations.json")) == 1,
        "ZIP contract differs from the observed pathname scope");

  const auto &tar = source["tar_sibling"];
  auto alias = source["zip_binding"];
  alias["id"] = "archive_files";
  alias["from"] = "in:application/x-tar";
  check(alias == tar && std::count(rows.begin(), rows.end(), tar) == 1 &&
            ordinary["chain"] == array({"archive_files_zip", "write_texts"}) &&
            ordinary["baseline"] == ordinary["staged"] &&
            ordinary["removed"]["partial"].empty() &&
            ordinary["removed"]["gaps"]["r"].asString().find("archive_files") != std::string::npos &&
            ordinary["tar_sibling"]["chain"] == array({"archive_files", "write_texts"}) &&
            ordinary["tar_sibling"]["observed"]["exit"] == 0,
        "ZIP and TAR qualification or exact-removal evidence differs");
  for (const auto &item : fixture["cases"]) {
    const auto name = item["name"].asString();
    const auto &observed = observations[name];
    check(observed["input_sha256"] == item["input_sha256"] &&
              observed["local_name_hex"] == item["stored_name_hex"] &&
              observed["central_name_hex"] == item["stored_name_hex"] &&
              observed["unzip_listing"] == join(strings(item["members"]), "\n") + "\n" &&
              observed["bsdtar_listing"] == join(strings(item["expected"]), "\n") + "\n",
          "ZIP pathname evidence differs from the pinned witness: " + name);
    const auto matches = [&](const J &trial, const J &destination) {
      return trial["case"] == name && trial["input_sha256"] == item["input_sha256"] &&
             trial["exit"] == 0 && trial["names"] == item["expected"] &&
             trial["destination_before"] == destination;
    };
    check(std::count_if(direct.begin(), direct.end(),
                        [&](const J &trial) { return matches(trial, J()); }) == 1 &&
              std::count_if(integrated.begin(), integrated.end(),
                            [&](const J &trial) { return matches(trial, "absent"); }) == 1 &&
              std::count_if(integrated.begin(), integrated.end(),
                            [&](const J &trial) { return matches(trial, "existing"); }) == 1,
          "ZIP pathname witness lacks passing executions: " + name);
  }
}

J binding_predecessor(const Path &stage, const Path &package, const J &manifest,
                      const J &ranked);

J exact_read_alias(const Path &package, const std::string &pin, const J &alias,
                   const J &raw) {
  check(alias["schema"] == "unllm.binding-read-alias/1", "Unknown read alias evidence schema");
  const auto &scope = alias["canonical_scope"];
  const auto path = project_file(runs, scope["manifest"].asString());
  check(path.filename() == "manifest.json", "Expected canonical binding manifest");
  const auto stage = path.parent_path();
  const auto manifest = detached_manifest(stage, scope["sha256"].asString(), pin,
                                           "unllm.binding-qualification-stage/1");
  const auto source = load(project_file(stage, "source.json"));
  const auto &canonical = source["binding"];
  check(!source.isMember("alias") && canonical["id"].isString() &&
            canonical["effect"] == canonical["id"] && canonical["args"] == array() &&
            canonical["from"].asString().starts_with("in:"),
        "Read alias must reference a canonical, parameter-free file reader");
  auto shape = canonical;
  shape["id"] = "read_" + canonical["id"].asString();
  shape.removeMember("effect");
  check(raw == shape, "Read alias changes the canonical callable, ports or other binding data");
  const auto identity = file_binding_identity(canonical, package / "bundle");
  auto exact = identity["key"];
  exact["binding_sha256"] = identity["binding_sha256"];
  exact["header_sha256"] = identity["header_sha256"];
  const auto proof = binding_predecessor(stage, package, manifest, exact);
  const auto &files = manifest["files"];
  return object({{"binding", proof["key"]}, {"logical_id", proof["logical_id"]},
                 {"capability_id", canonical["effect"]}, {"manifest_sha256", scope["sha256"]},
                 {"contract_sha256", proof["contract_sha256"]}, {"spec_sha256", files["spec.json"]},
                 {"standalone_sha256", files["standalone.json"]},
                 {"environment_sha256", files["environment.json"]},
                 {"sources_sha256", files["sources.json"]}});
}

J binding_predecessor(const Path &stage, const Path &package, const J &manifest,
                      const J &ranked) {
  const auto &files = manifest["files"];
  for (const auto *name : {"payload.json", "contract.json", "source.json",
                          "bindings.sqlite"})
    check(files.isMember(name), "missing sealed predecessor member: " + std::string(name));
  check_test_receipt(stage, files);
  const auto payload = load(stage / "payload.json");
  const auto contract = load(stage / "contract.json");
  const auto source = load(stage / "source.json");
  const bool zip = ranked["binding_id"] == "archive_files_zip";
  const auto &raw = source[zip ? "zip_binding" : "binding"];
  const auto bundle = package / "bundle";
  auto expected = ranked_parent_binding(raw, bundle, ranked);
  const auto &key = expected["key"];
  expected["contract_sha256"] = files["contract.json"];
  expected["qualification"] = "ordinary-emission-tested";
  const auto &bindings = payload["bindings"];
  check(payload["schema"] == "unllm.staged-binding-qualifications/1" &&
            payload["catalog_sha256"] == manifest["catalog_sha256"] &&
            payload["contract_file"] == "contract.json" &&
            payload["qualified_logical_id"] == expected["logical_id"] &&
            manifest["binding_id"] == expected["logical_id"] &&
            std::count(bindings.begin(), bindings.end(), expected) == 1,
        "detached binding differs from the next ranked binding");
  auto capability = raw["effect"].isNull() ? key["binding_id"] : raw["effect"];
  J canonical;
  if (source.isMember("alias")) {
    canonical = exact_read_alias(package, manifest["catalog_sha256"].asString(),
                                 source["alias"], raw);
    check(files["contract.json"] == canonical["contract_sha256"] &&
              files["spec.json"] == canonical["spec_sha256"] &&
              files["standalone.json"] == canonical["standalone_sha256"] &&
              files["environment.json"] == canonical["environment_sha256"] &&
              files["sources.json"] == canonical["sources_sha256"] &&
              files.isMember("alias-sources.json"),
          "Read alias differs from the canonical contract or direct evidence");
    capability = canonical["capability_id"];
  }
  check(contract["provider_id"] == key["component_id"] &&
            contract["capability_id"] == capability &&
            contract["interface"]["callable"] == expected["call"] &&
            contract["interface"]["structural_input"] == key["from"] &&
            contract["interface"]["structural_output"] == key["to"] &&
            contract["source"]["implementation_sha256"] == expected["header_sha256"] &&
            contract["qualification"]["level"] == expected["qualification"],
        "detached qualification does not describe the exact ranked binding");
  verify_binding_records(stage, bindings);
  if (zip)
    check_zip_name_scope(stage, files, contract, source,
                         load(bundle / "providers/contracts.json")["providers"]);
  if (!canonical.isNull())
    expected["alias_of"] = object({{"binding", canonical["binding"]},
                                   {"logical_id", canonical["logical_id"]},
                                   {"capability_id", canonical["capability_id"]},
                                   {"manifest_sha256", canonical["manifest_sha256"]}});
  return expected;
}

J file_predecessor(const Path &stage, const Path &package, const J &manifest,
                   const J &ranked, const J &scope) {
  const auto &files = manifest["files"];
  for (const auto *name : {"domain.json", "contract.json", "source.json"})
    check(files.isMember(name), "missing sealed predecessor member: " + std::string(name));
  check_test_receipt(stage, files);
  const auto source = load(stage / "source.json");
  const auto raw = source["binding"];
  const auto bundle = package / "bundle";
  const auto binding = ranked_parent_binding(raw, bundle, ranked);
  const auto &key = binding["key"];
  const auto contract = load(stage / "contract.json");
  const auto spec = load(stage / "spec.json");
  const auto domain = load(stage / "domain.json");
  unsigned kernels = 0;
  bool sqlite_runtime = false;
  bool uri_runtime = false;
  bool inputs_kernel = false;
  for (const auto &file : source["runtime_files"]) {
    check(digest(project_file(bundle / runtime, file["path"].asString())) ==
              file["sha256"].asString(),
          "scoped reader runtime differs from the parent");
    if (file["sha256"] == source["kernel_sha256"])
      ++kernels;
    sqlite_runtime |= file["path"] == "libsqlite3.so.0";
    uri_runtime |= file["path"] == "liburiparser.so.1";
    inputs_kernel |= file["path"] == "libbrick_shared_inputs.so" &&
                     file["sha256"] == source["kernel_sha256"];
  }
  check(kernels == 1, "scoped reader lacks a unique pinned parent kernel");
  check(spec["binding"] == key,
        "scoped file fixture differs from approved selector");
  const bool tuple = scope.isMember("parameters");
  if (tuple) {
    const auto &parameters = scope["parameters"];
    const auto operation_id = key["binding_id"].asString();
    const bool sqlite = operation_id == "sqlite_records" &&
                        source["source_id"] == "retained-sqlite-records" &&
                        sqlite_runtime;
    const bool xml = operation_id == "xml_records" &&
                     source["source_id"] == "retained-xml-records" &&
                     source["xpath_symbol"]["name"].isString();
    check((sqlite || xml) && inputs_kernel &&
              scope.size() == 1 && spec["parameters"] == parameters &&
              domain["quantifier"] == "arguments" &&
              domain["all_of"] == file_argument_scope(raw["args"], parameters) &&
              !domain.isMember("any_of") && !domain.isMember("argument_index") &&
              !domain.isMember("argument_type"),
          operation_id + " scope differs from the exact reviewed selector tuple");
    const auto integration = load(stage / "integration.json");
    const auto standalone = load(stage / "standalone.json");
    const auto &goal = integration["spec"];
    const auto &operation = goal["roles"][0]["requirement"]["operations"][0];
    const auto &cases = spec["cases"];
    check(cases.isArray() && !cases.empty() && standalone["cases"].size() == cases.size() &&
              goal["input_type"].asString() == (sqlite ? "application/vnd.sqlite3" : "application/xml") &&
              operation["outcome"] == key["binding_id"] &&
              operation["parameters"] == parameters &&
              integration["baseline"] == integration["staged"] &&
              integration["staged"]["execution"].size() == 2 * cases.size() &&
              integration["removed"]["gaps"]["r"].asString().find(operation_id) !=
                  std::string::npos,
          operation_id + " scope lacks direct and ordinary evidence for the selector tuple");
  } else {
    check(scope["parameter"].isString() &&
              scope["argument_index"] == 1 && scope["argument_type"] == "const std::string&" &&
              raw["args"] == array({scope["parameter"]}) &&
              domain["quantifier"] == "argument" &&
              domain["argument_index"] == scope["argument_index"] &&
              domain["argument_type"] == scope["argument_type"],
          "scoped file fixture differs from approved selector");
  }
  const auto parameter = scope.get("parameter", "").asString();
  auto exact_text = [](const J &value) {
    return object({{"id", "exact_text"}, {"value", value}});
  };
  if (scope.isMember("values")) {
    const auto id = key["binding_id"].asString();
    const bool csv = id == "read_csv_records" && parameter == "header";
    const bool uri = id == "uri_records" && parameter == "fields" &&
                     source["source_id"] == "retained-uri-records" &&
                     source["uri_entrypoint"]["soname"] == "liburiparser.so.1" &&
                     uri_runtime && inputs_kernel;
    const auto &modes = scope["values"];
    check((csv || uri) && !scope.isMember("value") && modes.isArray() && !modes.empty() &&
              (!csv || modes == array({"absent", "present"})) &&
              spec["parameters"][parameter] == modes && !domain.isMember("all_of"),
          csv ? "scoped CSV reader differs from the two reviewed header modes"
              : "scoped URI reader differs from the reviewed ordered projections");
    auto expected = array();
    std::set<std::string> names;
    for (const auto &mode : modes) {
      check(mode.isString() && names.insert(mode.asString()).second,
            "scoped file reader has a duplicate or non-text selector");
      expected.append(exact_text(mode));
    }
    check(domain["any_of"] == expected &&
              !domain.isMember("all_of"),
          csv ? "scoped CSV reader differs from the two reviewed header modes"
              : "scoped URI reader differs from the reviewed ordered projections");
    if (uri) {
      const auto env = load(stage / "environment.json");
      const auto glib_sha = source["host_runtime"]["libglib-2.0.so.0"];
      check(glib_sha.isString() && glib_sha.asString() == digest("/usr/lib/libglib-2.0.so.0") &&
                env["resolved_client_libraries"]["libglib-2.0.so.0"]["sha256"] == glib_sha,
            "scoped URI reader GLib runtime differs from tested runtime");
    }
    const auto integration = load(stage / "integration.json");
    const auto standalone = load(stage / "standalone.json");
    for (const auto &mode : modes) {
      const auto name = mode.asString();
      const auto &trial = integration[name];
      const auto &operation = trial["spec"]["roles"][0]["requirement"]["operations"][0];
      const auto &direct = uri ? spec["cases"] : spec["cases"][name];
      check(direct.isArray() && !direct.empty() &&
                standalone["cases"][name].size() == direct.size() &&
                trial["spec"]["input_type"].asString() == (uri ? "text/uri-list" : "text/csv") &&
                operation["outcome"] == key["binding_id"] &&
                operation["parameters"] == object({{parameter, mode}}) &&
                trial["baseline"] == trial["staged"] &&
                trial["staged"]["execution"].size() == 2 * direct.size() &&
                trial["removed"]["gaps"]["r"].asString().find(id) !=
                    std::string::npos,
            (csv ? "scoped CSV" : "scoped URI") +
                std::string(" reader lacks paired direct and ordinary evidence for ") + name);
    }
  } else if (!tuple) {
    check(scope["value"].isString() && spec["parameters"][parameter] == scope["value"] &&
              domain["all_of"] == array({exact_text(scope["value"])}) &&
              !domain.isMember("any_of"),
          "scoped file fixture differs from approved exact selector");
  }
  check(domain["schema"] == "unllm.scoped-file-evidence-domain/1" &&
            domain["binding_key"] == key && domain["call"] == binding["call"] &&
            domain["logical_id"] == binding["logical_id"] &&
            manifest["binding_id"] == binding["logical_id"] &&
            domain["raw_binding_sha256"] == binding["binding_sha256"] &&
            domain["header_sha256"] == binding["header_sha256"] &&
            domain["contract_sha256"] == files["contract.json"] &&
            domain["environment_sha256"] == files["environment.json"] &&
            domain["implementation_sha256"] == source["kernel_sha256"],
        "sealed file scope differs from the exact reviewed binding or selector");
  check(contract["provider_id"] == key["component_id"] &&
            contract["capability_id"] == raw["effect"] &&
            contract["interface"]["callable"] == binding["call"] &&
            contract["interface"]["structural_input"] == key["from"] &&
            contract["interface"]["structural_output"] == key["to"] &&
            contract["source"]["id"] == source["source_id"] &&
            contract["source"]["implementation_sha256"] == domain["implementation_sha256"] &&
            contract["qualification"]["level"] == "ordinary-emission-tested",
        "scoped file contract differs from the reviewed reader");
  return object({{"binding_id", key["binding_id"]},
                 {"logical_id", binding["logical_id"]},
                 {"domain_sha256", files["domain.json"]},
                 {"contract_sha256", files["contract.json"]},
                 {"selector", scope},
                 {"disposition", "scoped evidence reconciled"}});
}

J json_writer_predecessor(const Path &stage, const Path &package,
                          const J &manifest, const J &ranked,
                          const J &scope) {
  const auto &files = manifest["files"];
  for (const auto *name : {"source.json", "domain.json", "contract.json"})
    check(files.isMember(name),
          "missing sealed predecessor member: " + std::string(name));
  const auto source = load(project_file(stage, "source.json"));
  const auto domain = load(project_file(stage, "domain.json"));
  const auto contract = load(project_file(stage, "contract.json"));
  const auto env = load(project_file(stage, "environment.json"));
  const auto fixture = load(project_file(stage, "spec.json"));
  check_test_receipt(stage, files);
  const auto raw = source["binding"];
  const auto binding = ranked_parent_binding(raw, package / "bundle", ranked);
  const auto &key = binding["key"];
  const auto header = "original/headers/" + raw["header"].asString();
  const auto provenance = sources()["retained-json-text-writer"];
  check(key["binding_id"] == "write_texts" && key["from"] == "strings" &&
            key["to"] == "out:application/json" && raw["destination_first"] == true &&
            raw["effect"].isNull() && raw["args"].isNull() &&
            fixture["binding"] == key && files[header] == binding["header_sha256"] &&
            source["source_id"] == provenance["id"] &&
            source["runtime"] == provenance["runtime"] &&
            env["linked_json_c_sha256"] ==
                provenance["runtime"]["files"]["usr/lib/libjson-c.so.5.5.0"],
        "scoped JSON writer implementation or tested runtime differs");
  const auto predicates = array(
      {object({{"id", "valid_utf8"}, {"value", true}}),
       object({{"id", "max_bytes_inclusive"}, {"value", env["int_max"]}})});
  check(env["int_max"].isInt() && env["int_max"].asInt() > 0 &&
            scope == object({{"quantifier", "each_record"}, {"argument_index", 1},
                             {"argument_type", "const std::vector<std::string>&"},
                             {"all_of", predicates}}) &&
            domain["schema"] == "unllm.scoped-file-evidence-domain/1" &&
            domain["binding_key"] == key && domain["logical_id"] == manifest["binding_id"] &&
            domain["logical_id"] == binding["logical_id"] &&
            domain["raw_binding_sha256"] == binding["binding_sha256"] &&
            domain["implementation_sha256"] == binding["header_sha256"] &&
            domain["call"] == binding["call"] &&
            domain["contract_sha256"] == files["contract.json"] &&
            domain["environment_sha256"] == files["environment.json"] &&
            domain["argument_index"] == scope["argument_index"] &&
            domain["argument_type"] == scope["argument_type"] &&
            domain["quantifier"] == scope["quantifier"] &&
            domain["all_of"] == predicates,
        "sealed JSON writer domain differs from the reviewed per-record scope");
  check(contract["provider_id"] == key["component_id"] &&
            contract["capability_id"] == key["binding_id"] &&
            contract["interface"]["callable"] == binding["call"] &&
            contract["interface"]["structural_input"] == key["from"] &&
            contract["interface"]["structural_output"] == key["to"] &&
            contract["source"]["id"] == provenance["id"] &&
            contract["source"]["implementation_sha256"] == binding["header_sha256"] &&
            contract["qualification"]["level"] == "ordinary-emission-tested",
        "scoped file contract differs from the reviewed JSON writer");
  return object({{"binding_id", key["binding_id"]},
                 {"logical_id", binding["logical_id"]},
                 {"domain_sha256", files["domain.json"]},
                 {"contract_sha256", files["contract.json"]},
                 {"record_scope", scope},
                 {"disposition", "scoped evidence reconciled"}});
}
} // namespace

J review_read_alias(const Path &package, const std::string &pin, const J &alias,
                    const J &raw) {
  return exact_read_alias(package, pin, alias, raw);
}

J review_binding_stage(const Path &package, const std::string &pin,
                       const J &scope, const J &binding) {
  const auto path = project_file(runs, scope["manifest"].asString());
  check(path.filename() == "manifest.json", "Expected a detached stage manifest");
  const auto stage = path.parent_path();
  const auto sealed = detached_manifest(stage, scope["sha256"].asString(), pin,
                                         "unllm.binding-qualification-stage/1");
  return binding_predecessor(stage, package, sealed, binding);
}

J review_scoped_json_writer(const Path &package, const std::string &pin,
                            const J &scope) {
  const auto bundle = package / "bundle";
  const auto rows = load(bundle / "providers/contracts.json")["providers"];
  const auto writer = object({{"id", "write_texts"}, {"brick", "j85"}, {"header", "json_sequence.hpp"},
                              {"call", "unllm::write_json_sequence"}, {"destination_first", true},
                              {"from", "strings"}, {"to", "out:application/json"}});
  check(std::count(rows.begin(), rows.end(), writer) == 1, "Unexpected string writer binding");
  const auto identity = file_binding_identity(writer, bundle);
  auto exact = identity["key"];
  exact["binding_sha256"] = identity["binding_sha256"];
  exact["header_sha256"] = identity["header_sha256"];
  const auto path = project_file(runs, scope["manifest"].asString());
  check(path.filename() == "manifest.json", "Expected a scoped JSON writer manifest");
  const auto stage = path.parent_path();
  const auto manifest = detached_manifest(stage, scope["sha256"].asString(), pin,
                                           "unllm.scoped-file-evidence/1");
  auto proof = json_writer_predecessor(stage, package, manifest, exact, scope["record_scope"]);
  const auto runtime = sources()["retained-json-text-writer"]["runtime"]["files"];
  for (const auto &member : runtime.getMemberNames())
    check(digest(Path("/") / member) == runtime[member].asString(),
          "Changed installed string writer dependency: " + member);
  return proof;
}

J select_ranked_scope(const Path &package, const std::string &parent,
                      const J &priority, const J &job) {
  auto next = priority["bindings"].begin();
  const auto end = priority["bindings"].end();
  const auto pending = [](const auto &row) {
    return row["disposition"] == "structural inventory pending qualification";
  };
  auto reviewed = array();
  for (const auto &previous : job["previous_scopes"]) {
    next = std::find_if(next, end, pending);
    check(next != end, "previous evidence exceeds ranked pending bindings");
    const auto stage =
        project_file(runs, previous["manifest"].asString()).parent_path();
    const auto pin = previous["sha256"].asString();
    const auto schema = previous.get("schema", "unllm.scoped-row-evidence/1").asString();
    check(schema == "unllm.scoped-row-evidence/1" ||
              schema == "unllm.scoped-file-evidence/1" ||
              schema == "unllm.binding-qualification-stage/1",
          "unsupported ranked predecessor schema");
    const auto sealed = detached_manifest(stage, pin, parent, schema);
    if (schema == "unllm.binding-qualification-stage/1") {
      const auto record = binding_predecessor(stage, package, sealed, *next);
      reviewed.append(object({{"binding_id", (*next)["binding_id"]},
                              {"manifest_sha256", pin},
                              {"logical_id", record["logical_id"]},
                              {"contract_sha256", record["contract_sha256"]},
                              {"disposition", "scoped evidence reconciled"}}));
      ++next;
      continue;
    }
    if (schema == "unllm.scoped-file-evidence/1") {
      auto record = previous.isMember("record_scope")
                        ? json_writer_predecessor(stage, package, sealed, *next,
                                                  previous["record_scope"])
                        : file_predecessor(stage, package, sealed, *next,
                                           previous["selector"]);
      record["manifest_sha256"] = pin;
      reviewed.append(record);
      ++next;
      continue;
    }
    const auto domain = load(stage / "domain.json");
    const auto contract = load(stage / "contract.json");
    check(
        domain["binding_key"]["binding_id"] == (*next)["binding_id"] &&
            domain["binding_key"]["component_id"] == (*next)["component_id"] &&
            domain["raw_binding_sha256"] == (*next)["binding_sha256"] &&
            domain["header_sha256"] == (*next)["header_sha256"] &&
            domain["logical_id"] == sealed["binding_id"] &&
            domain["contract_sha256"] == sealed["files"]["contract.json"] &&
            domain["priority_sha256"] == sealed["files"]["priority.json"] &&
            contract["qualification"]["level"] == "ordinary-emission-tested" &&
            load(stage / "priority.json") == priority &&
            load(stage / "tested-programs.json")["verdict"] == "passed",
        "reviewed predecessor differs from the next ranked binding");
    reviewed.append(
        object({{"binding_id", (*next)["binding_id"]},
                {"manifest_sha256", pin},
                {"domain_sha256", sealed["files"]["domain.json"]}}));
    ++next;
  }
  next = std::find_if(next, end, pending);
  return object({{"selected", next == end ? J{} : *next},
                 {"reviewed_predecessors", reviewed}});
}

J rank_job_usage(const J &job) {
  check(job.isObject() && job["coverage_audit"].isString() &&
            (!job.isMember("previous_scopes") || job["previous_scopes"].isArray()),
        "Expected a registered ranked binding");
  return rank_supplied_usage(
      project_file(runs, job["coverage_audit"].asString()),
      job["coverage_sha256"].asString(),
      project_file(runs, job["migration_snapshot"].asString() + "/ledger.sqlite")
          .parent_path(),
      job["ledger_sha256"].asString());
}

namespace {
Path qualify_rows(const Path &package, const std::string &pin,
                  const Path &registry, const std::string &registry_pin,
                  const RowScope &scope, const Path &destination = {}) {
  verify(package, pin);
  const auto src = sources()[scope.source_id];
  const auto job =
      retained_binding_job(v5_root() / "sources.json", scope.operation);
  check(src["approval"] == "local-pilot" &&
            src["method"] == "signed-local-package" &&
            job["source"] == scope.source_id.c_str() &&
            job["route"] == (scope.scoped_transform() ? "direct" : "api") &&
            job["stream"] == "foundational" &&
            job["tests"].asString() == "v5/fixtures/" + scope.fixture + ".json",
        "unapproved retained relational job");
  auto priority = rank_job_usage(job);
  auto work = destination;
  if (work.empty()) {
    work = fresh_run("v5-" + scope.fixture);
  } else {
    check_corpus(work);
    check(fs::create_directory(work), "Use a fresh detached-row work directory");
  }
  const auto stage = work / ".stage";
  const auto bundle = package / "bundle", base = verified_base();
  fs::create_directory(work / ".test-programs");
  save_file_registry(stage, src, registry, registry_pin);
  check(retained_binding_job(stage / "sources.json", scope.operation) == job,
        "changed retained relational job");
  const auto defs = load(bundle / "providers/contracts.json");
  const auto row =
      select_binding(defs["providers"], scope.operation,
                     "miner_" + scope.operation,
                     scope.group_transform() ? "row_groups" : "rows", scope.output);
  const auto record = file_binding_identity(row, bundle);
  const auto selection = select_ranked_scope(package, pin, priority, job);
  const auto &selected = selection["selected"];
  const auto legacy = load(bundle / scope.origin() / "contracts.json")[scope.operation];
  check(selected["binding_id"] == scope.operation.c_str() &&
            selected["binding_sha256"] == record["binding_sha256"] &&
            selected["header_sha256"] == record["header_sha256"] &&
            row["call"] == job["callable"] && row["args"] == scope.arguments &&
            defs["outcomes"][scope.operation]["parameters"] == legacy["args"],
        "qualification differs from ranked ledger or relational ABI");
  write(stage / "priority.json", priority);
  Path tsv;
  if (scope.report() || scope.text_length()) {
    const auto tsv_stage =
        project_file(runs, job["tsv_manifest"].asString()).parent_path();
    const auto tsv_manifest =
        detached_manifest(tsv_stage, job["tsv_manifest_sha256"].asString(), pin,
                          "unllm.scoped-file-evidence/1");
    tsv = tsv_stage / "bundle";
    const auto writer = load(tsv_stage / "source.json")["binding"];
    check(writer["id"] == "write_tsv_lines" && writer["effect"].isNull() &&
              writer["from"] == "strings" &&
              writer["to"] == "out:text/tab-separated-values" &&
              remove_binding(read_tree(tsv), writer).at("SHA256SUMS") ==
                  bytes(bundle / "SHA256SUMS"),
          "explicit TSV arm differs outside the retained writer registration");
    auto qualified_selection = selection;
    qualified_selection["tsv_context"] =
        object({{"manifest_sha256", job["tsv_manifest_sha256"]},
                {"bundle_sha256", tsv_manifest["files"]["bundle/SHA256SUMS"]},
                {"writer", writer}});
    write(stage / "selection.json", qualified_selection);
  } else if (scope.scoped_transform()) {
    write(stage / "selection.json", selection);
  }
  const auto source = verify_materials(stage, bundle, base, src, row, scope);
  const auto tools = file_qualification_tools();
  for (const auto &[from, to] : std::map<std::string, std::string>{
           {scope.fixture + ".json", "spec.json"},
           {scope.fixture + "-client.cpp", "client.cpp"},
           {scope.fixture + "-annotation.json", "annotation.json"}})
    fs::copy_file(v5_root() / "fixtures" / from, stage / to);
  const auto spec = load(stage / "spec.json");
  check(spec["binding"] == record["key"], "fixture names a different binding");
  const auto previous = qgetenv("PKG_CONFIG_PATH");
  const auto restore = qScopeGuard([&] {
    if (previous.isNull())
      qunsetenv("PKG_CONFIG_PATH");
    else
      qputenv("PKG_CONFIG_PATH", previous);
  });
  check(qputenv("PKG_CONFIG_PATH", (bundle / runtime / "pkgconfig").c_str()),
        "cannot pin retained relational runtime for compilation");
  write(stage / "standalone.json",
        observe(work, stage, bundle, source, spec, scope));
  write(stage / "integration.json",
        ordinary(work, bundle, base, row, spec, scope, tsv));
  check(file_qualification_tools() == tools, "qualification tools changed");
  auto contract =
      file_contract(stage, package, record, src, stage / "sources.json");
  contract["source"]["implementation_sha256"] = source["kernel_sha256"];
  contract["qualification"]["scope"] = scope.qualification;
  contract["fingerprint"]["scope"] = scope.fingerprint;
  validate(contract, load(package / "contract.schema.json"));
  write(stage / "contract.json", contract);
  auto domain = object(
      {{"schema", "unllm.scoped-row-evidence-domain/1"},
       {"binding_key", record["key"]},
       {"raw_binding_sha256", record["binding_sha256"]},
       {"logical_id", record["logical_id"]},
       {"header_sha256", record["header_sha256"]},
       {"implementation_sha256", source["kernel_sha256"]},
       {"contract_sha256", digest(stage / "contract.json")},
       {"environment_sha256", digest(stage / "environment.json")},
       {"priority_sha256", digest(stage / "priority.json")},
       {"ordinary_cases", spec["ordinary"]},
       {"scope", "Detached observations for the named fixtures and "
                 "recorded implementation. No unrestricted row admission."}});
  if (!scope.filter()) {
    domain["selector_fixture_sha256"] = digest(stage / "spec.json");
    domain["selection_sha256"] = digest(stage / "selection.json");
    if (scope.scoped_transform()) {
      domain[scope.domain_kind] = object(
          {{"arguments", scope.arguments}, {"direct_cases", spec["direct"]}});
    } else {
      domain["selector"] = object({{"argument_index", 1},
                                   {"argument_type", "const std::string&"},
                                   {"direct_cases", spec["direct"]}});
    }
  } else {
    domain["comparison_fixture_sha256"] = digest(stage / "spec.json");
    domain["modes"] = spec["modes"];
    domain["comparisons"] = spec["comparisons"];
  }
  write(stage / "domain.json", domain);
  return finish_file_stage(work, package, pin, record["logical_id"].asString(),
                           "unllm.scoped-row-evidence/1");
}
} // namespace

J review_ranked_stages(const Path &package, const std::string &pin,
                       const std::string &target, const Strings &manifests) {
  check(!manifests.empty() && manifests.size() % 2 == 0,
        "Expected detached manifest and digest pairs");
  verify(package, pin);
  auto job = retained_binding_job(v5_root() / "sources.json", target);
  const auto priority = rank_job_usage(job);
  check(select_ranked_scope(package, pin, priority, job)["selected"]["binding_id"] == target,
        "Registered job is not the next ranked binding");
  for (size_t i = 0; i < manifests.size(); i += 2) {
    const auto path = fs::canonical(manifests[i]);
    check_corpus(path);
    check(path.filename() == "manifest.json", "Expected a detached stage manifest");
    const auto raw = bytes(path);
    check(sha(raw) == manifests[i + 1], "Detached stage manifest digest mismatch");
    job["previous_scopes"].append(
        object({{"manifest", fs::relative(path, runs).generic_string()},
                {"sha256", manifests[i + 1]}, {"schema", parse(raw)["schema"]}}));
  }
  auto review = select_ranked_scope(package, pin, priority, job);
  review["catalog_sha256"] = pin;
  review["priority_sha256"] = sha(dump(priority));
  return review;
}

Path qualify_filter_records(const Path &package, const std::string &pin,
                            const Path &registry,
                            const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"filter_records", "retained-relational-filter", "filter-records", "rows",
       "src/execution/operator/filter/physical_filter.cpp",
       array({"column", "type", "comparison", "value"}),
       "Detached finite comparison fixtures and two ordinary TSV constructions "
       "with the recorded DuckDB runtime and provider ABI.",
       "Four typed operand modes crossed with six comparisons on ordered "
       "fixture rows."});
}

Path qualify_report_fields(const Path &package, const std::string &pin,
                           const Path &registry,
                           const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"report_fields", "retained-relational-report", "report-fields",
       "strings", "src/function/scalar/string/concat_ws.cpp", array({"fields"}),
       "Detached field-selector fixtures and ordinary line and TSV emission "
       "with the recorded DuckDB runtime and provider ABI.",
       "Exact field and position rendering on the frozen ordered fixture "
       "rows.", "reports", "calls_per_report"});
}

Path qualify_group_rows(const Path &package, const std::string &pin,
                        const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"group_rows", "retained-group-rows", "group-rows", "row_groups", "",
       array({"keys", "group_order"}),
       "Detached finite grouping fixtures and two ordinary constructions using "
       "the recorded DuckDB row kernels and provider ABI.",
       "Exact selected key tuples, group order and positioned member rows on "
       "the frozen grouping fixtures.",
       "groupings", "calls_per_grouping", "grouping"});
}

Path qualify_select_group_row(const Path &package, const std::string &pin,
                             const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"select_group_row", "retained-select-group-row", "select-group-row", "rows", "",
       array({"which", "order_by", "result_order"}),
       "Detached positional and ordered selection fixtures through the pinned DuckDB row kernels.",
       "Entire selected rows and signed positions across checked encounter, numeric and byte orderings.",
       "selections", "calls_per_selection", "row_selection"});
}

Path qualify_aggregate_groups(const Path &package, const std::string &pin,
                              const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"aggregate_groups", "retained-aggregate-groups", "aggregate-groups", "rows", "",
       array({"measure", "value_column", "result_order"}),
       "Detached count, distinct byte count and checked signed sum fixtures on the pinned DuckDB row kernels.",
       "Exact group keys, decimal results, output positions, value order and failure outcomes.",
       "aggregates", "calls_per_aggregate", "group_aggregation"});
}

Path qualify_annotate_group_measure(const Path &package, const std::string &pin,
                                   const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"annotate_group_measure", "retained-annotate-group-measure",
       "annotate-group-measure", "rows", "src/function/window/window_aggregate_function.cpp",
       array({"keys", "column", "measure", "value"}),
       "Detached count-equal, min, max and lower-median fixtures on the pinned DuckDB window adapter.",
       "Exact original fields and positions, encounter order, appended partition measures and failure outcomes.",
       "annotations", "calls_per_annotation", "group_measure_annotation", "analytics"});
}

Path qualify_derive_integer(const Path &package, const std::string &pin,
                            const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"derive_integer", "retained-derive-integer", "derive-integer", "rows",
       "src/execution/operator/projection/physical_projection.cpp",
       array({"column", "operation", "operand"}),
       "Detached signed add, subtract, divide and absolute-value fixtures on the pinned DuckDB projection adapter.",
       "Exact original fields and positions, signed decimal results, and failure outcomes.",
       "derivations", "calls_per_derivation", "checked_integer_derivation"});
}

Path qualify_order_records(const Path &package, const std::string &pin,
                            const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"order_records", "retained-order-records", "order-records", "rows",
       "src/execution/operator/order/physical_order.cpp", array({"order_by"}),
       "Detached stable row ordering fixtures on the pinned DuckDB order adapter.",
       "Exact complete rows and original positions across encounter, signed numeric, text and mixed sort orders.",
       "orderings", "calls_per_ordering", "stable_row_ordering"});
}

Path qualify_rank_records(const Path &package, const std::string &pin,
                          const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"rank_records", "retained-rank-records", "rank-records", "rows",
       "src/function/window/window_rownumber_function.cpp",
       array({"keys", "order_by"}),
       "Detached one-based partition row numbering on the pinned DuckDB window adapter.",
       "Exact positions, original fields, encounter order and stable row numbers within the tested partitions.",
       "rankings", "calls_per_ranking", "partition_row_numbering", "history"});
}

Path qualify_previous_field(const Path &package, const std::string &pin,
                            const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"previous_field", "retained-previous-field", "previous-field", "rows",
       "src/function/window/window_value_function.cpp", array({"keys", "column"}),
       "Detached previous-field and presence-flag fixtures on the pinned DuckDB window adapter.",
       "Exact positions, original fields, encounter order and prior values within the tested partitions.",
       "histories", "calls_per_history", "previous_partition_field", "history"});
}

Path qualify_running_total(const Path &package, const std::string &pin,
                            const Path &registry, const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"running_total", "retained-running-total", "running-total", "rows",
       "src/function/window/window_aggregate_function.cpp", array({"keys", "column"}),
       "Detached signed running-sum and overflow fixtures on the pinned DuckDB window adapter.",
       "Exact positions, original fields, signed decimal sums and failure outcomes.",
       "totals", "calls_per_total", "partition_running_total", "history"});
}

Path qualify_filter_membership(const Path &package, const std::string &pin,
                               const Path &registry,
                               const std::string &registry_pin) {
  return qualify_rows(
      package, pin, registry, registry_pin,
      {"filter_membership", "retained-filter-membership", "filter-membership", "rows",
       "src/execution/operator/join/physical_hash_join.cpp",
       array({"column", "pool", "values", "mode"}),
       "Detached keep and exclude fixtures for local JSON-list and whole-input column membership.",
       "Exact matching and preserved rows, positions, multiplicity and encounter order.",
       "memberships", "calls_per_membership", "exact_row_membership", "sequences"});
}

Path qualify_detached_row(const std::string &target, const Path &package,
                          const std::string &pin, const Path &registry,
                          const std::string &registry_pin, const Path &work) {
  static const RowScope first_matching{
      "first_matching_field", "retained-first-matching-field", "first-matching-field",
       "rows", "src/function/window/window_value_function.cpp",
       array({"keys", "order_by", "frame", "condition", "value", "field"}),
       "Detached whole-partition and strictly preceding first-match fixtures.",
       "Presence flags, exact carried fields, stable window ties and original row order.",
       "windows", "calls_per_window", "first_matching_window", "sequences"};
  static const RowScope conditional{
      "conditional_field", "retained-conditional-field", "conditional-field",
       "rows", "src/execution/expression_executor/execute_case.cpp",
       array({"column", "type", "comparison", "value", "when_true", "when_false"}),
       "Detached text and integer comparisons with independently checked branch values.",
       "Selected field or literal, signed decimal boundaries and preserved row positions.",
       "branches", "calls_per_branch", "conditional_row_field", "decisions"};
  static const RowScope graph{
      "graph_witnesses", "retained-graph-witnesses", "graph-witnesses",
      "rows", "src/execution/operator/set/physical_recursive_cte.cpp",
      array({"source", "target", "length"}),
      "Detached bounded fixtures for exact-length directed walks and positive closure.",
      "Distinct source, first hop and destination, direct-edge flags, and lexical ranks.",
      "witnesses", "calls_per_graph", "directed_walk_witnesses", "decisions"};
  static const RowScope intervals{
      "match_intervals", "retained-match-intervals", "match-intervals",
      "rows", "src/execution/operator/join/physical_hash_join.cpp",
      array({"key", "id", "start", "stop", "relation"}),
      "Detached half-open overlap, directional touches and proper containment fixtures.",
      "Key isolation, pair orientation and order, signed endpoints, and left source positions.",
      "pairs", "calls_per_interval_set", "interval_pair_relations", "analytics"};
  static const RowScope endpoints{
      "interval_endpoints", "retained-interval-endpoints", "interval-endpoints",
      "rows", "src/execution/operator/projection/physical_unnest.cpp",
      array({"key", "start", "stop"}),
      "Detached endpoint expansion with signed minute and half-open event ordering.",
      "Canonical minutes, departure precedence, stable ties, and original positions.",
      "events", "calls_per_interval_set", "ordered_interval_endpoints", "sequences"};
  static const RowScope reachability{
      "reachable_nodes", "retained-reachable-nodes", "reachable-nodes",
      "strings", "src/execution/operator/set/physical_recursive_cte.cpp",
      array({"from_column", "to_column", "seed"}),
      "Detached forward and reverse seed reachability with a finite edge relation.",
      "Distinct result labels, seed exclusion, lexical order and cyclic paths.",
      "nodes", "calls_per_graph", "seeded_reachability", "relations"};
  static const RowScope length{
      "field_text_length", "retained-field-text-length", "field-text-length",
      "rows", "src/function/scalar/string/length.cpp", array({"column"}),
      "Detached UTF-8 code point counts and the reviewed H048 title-selection chain.",
      "Canonical nonnegative counts, original rows, and earliest-max title on tested sections.",
      "lengths", "calls_per_sequence", "utf8_code_point_counts", "decisions"};
  for (const auto *scope :
       {&first_matching, &conditional, &graph, &intervals, &endpoints, &reachability, &length})
    if (target == scope->operation)
      return qualify_rows(package, pin, registry, registry_pin, *scope, work);
  throw std::runtime_error("Unknown registered detached-row qualification");
}

Path qualify_first_matching_field(const Path &package, const std::string &pin,
                                  const Path &registry,
                                  const std::string &registry_pin) {
  return qualify_detached_row("first_matching_field", package, pin, registry, registry_pin, {});
}
} // namespace v5
