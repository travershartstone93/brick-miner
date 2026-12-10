#include "common.hpp"
#include "../program/evidence.hpp"
#include "cohort_history.hpp"
#include <tuple>
#include <QCryptographicHash>
#include <QFile>
#include <archive.h>
#include <archive_entry.h>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
namespace {
using namespace miner;
J pin(const Path &p) {
  QFile file(QString::fromStdString(p.string()));
  QCryptographicHash hash(QCryptographicHash::Sha256);
  check(file.open(QIODevice::ReadOnly) && hash.addData(&file),
        "Cannot hash file");
  return object(
      {{"path", p.string()}, {"sha256", hash.result().toHex().toStdString()}});
}
void sdk(const Path &package, const Path &dst) {
  using A = std::unique_ptr<archive, decltype(&archive_read_free)>;
  A a(archive_read_new(), archive_read_free);
  archive_read_support_filter_all(a.get());
  archive_read_support_format_tar(a.get());
  check(archive_read_open_filename(a.get(), package.c_str(), 65536) ==
            ARCHIVE_OK,
        "Cannot read signed SQL runtime");
  archive_entry *e = nullptr;
  int status = 0;
  size_t total = 0;
  unsigned files = 0;
  while ((status = archive_read_next_header(a.get(), &e)) == ARCHIVE_OK) {
    if (archive_entry_filetype(e) != AE_IFREG || archive_entry_hardlink(e))
      continue;
    std::string f = archive_entry_pathname(e);
    if (f != "usr/lib/libduckdb.so" && f != "usr/include/duckdb.hpp" &&
        f != "usr/include/duckdb.h" && !f.starts_with("usr/include/duckdb/") &&
        !f.starts_with("usr/share/licenses/"))
      continue;
    Path rel(f);
    check(!rel.is_absolute() && rel.lexically_normal() == rel &&
              *rel.begin() != "..",
          "Unsafe SDK member");
    const auto n = archive_entry_size(e);
    check(n >= 0 && n <= 64 * 1024 * 1024 &&
              (total += n) <= 160 * 1024 * 1024 && ++files <= 18000,
          "SDK size limit");
    auto out = dst / rel;
    fs::create_directories(out.parent_path());
    check(!fs::exists(out), "Duplicate SDK member");
    std::ofstream stream(out, std::ios::binary);
    char buffer[65536];
    la_ssize_t got;
    while ((got = archive_read_data(a.get(), buffer, sizeof(buffer))) > 0)
      stream.write(buffer, got);
    stream.close();
    check(got == 0 && stream && fs::file_size(out) == static_cast<uint64_t>(n),
          "Incomplete signed SDK member");
  }
  check(status == ARCHIVE_EOF && fs::exists(dst / "usr/lib/libduckdb.so"),
        "SQL library missing from release");
}
bool scoped(const J &d) {
  if (d["status"] != "native_scalar_part" &&
      d["status"] != "native_aggregate_part")
    return false;
  const auto category =
      Path(d["source"]["member"].asString()).parent_path().filename().string();
  static const std::set<std::string> groups{
      "array",  "bit",    "blob",  "date",   "enum",     "geometry",
      "list",   "map",    "math",  "nested", "operator", "operators",
      "string", "struct", "union", "variant"};
  if (d["status"] != "native_aggregate_part" && !groups.contains(category))
    return false;
  const auto &e = d["metadata"];
  return e["description"].isString() && !e["description"].asString().empty() &&
         (e["example"].isString() || e["examples"].isArray()) &&
         !e.isMember("alias_of");
}
J canonical_tool(const Path &p, const J &expected) {
  auto artifact = pin(fs::canonical(p));
  check(artifact == expected, "Unapproved materialization tool: " + p.string());
  return artifact;
}
} // namespace
int main(int argc, char **argv) {
  using namespace miner;
  try {
    check(argc == 4, "v5-build-relational-parts PLAN SHA NEW-DIRECTORY");
    const auto planpin = pin(fs::absolute(argv[1]));
    check(planpin["sha256"] == argv[2], "Changed build plan");
    const auto plan = load(argv[1]);
    check(plan["schema"] == "unllm.materialize-native-relational/1" &&
              plan["budget"].isUInt() && plan["budget"].asUInt() <= 700,
          "Unknown build scope");
    const auto census = load(program::verify_pin(plan["census"], 16));
    check(census["schema"] == "unllm.native-relational-program-census/1",
          "Unknown census");
    const auto out = fs::absolute(argv[3]);
    check(!fs::exists(out), "Output already exists");
    fs::create_directories(out);
    const auto cc = Path(
        canonical_tool("/usr/bin/g++-15", plan["compiler"])["path"].asString());
    const auto copy = Path(
        canonical_tool("/usr/bin/objcopy", plan["objcopy"])["path"].asString());
    const auto nm =
        Path(canonical_tool("/usr/bin/nm", plan["nm"])["path"].asString());
    const auto assets = root / "v5";
    const auto service_src = assets / "relational/file_service.cpp",
               thunk_src = assets / "relational/factory.cpp",
               main_src = assets / "standard/file_main.cpp";
    check(pin(service_src)["sha256"] == plan["service_source"] &&
              pin(thunk_src)["sha256"] == plan["factory_source"] &&
              pin(main_src)["sha256"] == plan["driver_source"],
          "Native compiler inputs changed");
    const auto deps = command_args(object(
        {{"command",
          run({"pkg-config", "--cflags", "--libs", "Qt6Core", "jsoncpp"})}}));
    cohort::History history;
    for (const auto &pin : plan["cohort_history"])
      history.add(pin, plan);
    J projects = array();
    for (const auto &project : census["projects"]) {
      const auto src =
          program::verify_pin(project["source"]["binary"]["artifact"], 96);
      const auto pkg = project["package"].asString();
      check(std::regex_match(pkg, std::regex("[a-z][a-z0-9+.-]*")),
            "Invalid package");
      const auto work = out / pkg, toolkit = work / "sdk";
      fs::create_directories(toolkit);
      sdk(src, toolkit);
      const Path inc = toolkit / "usr/include",
                 lib = toolkit / "usr/lib/libduckdb.so";
      const auto libpin = pin(lib);
      RunOptions opts;
      opts.max_output_bytes = 24 * 1024 * 1024;
      opts.wall_ms = 25000;
      const auto symbols = run({nm, "-D", "--defined-only", lib}, opts);
      std::istringstream exports(symbols);
      std::set<std::string> strong;
      std::string address, kind, symbol;
      while (exports >> address >> kind >> symbol)
        if (kind == "T" || kind == "W")
          strong.insert(symbol);
      const auto common = work / "service.o", main = work / "driver.o",
                 single = work / "single.o", set = work / "set.o",
                 agg = work / "aggregate.o", aggset = work / "aggregate-set.o";
      auto compile = [&](const Path &input, const Path &output, Strings extra) {
        Strings cmd{
            cc,   "-std=c++20", "-O1", "-g0", "-fPIC", "-I" + inc.string(),
            "-c", input,        "-o",  output};
        append(cmd, extra);
        run(cmd);
      };
      compile(service_src, common, deps);
      compile(main_src, main, {});
      compile(thunk_src, single, {});
      compile(thunk_src, set, {"-DUNLLM_SQL_OVERLOAD_SET"});
      compile(thunk_src, agg, {"-DUNLLM_SQL_AGGREGATE"});
      compile(thunk_src, aggset,
              {"-DUNLLM_SQL_AGGREGATE", "-DUNLLM_SQL_OVERLOAD_SET"});
      J holds = array(), parts = array();
      std::set<std::string> signed_cases;
      for (const auto &pin : plan["selection_references"]) {
        const auto reference = cohort::read(pin);
        if (reference["source"]["package"] != pkg) continue;
        const auto policy = cohort::read(reference["independent"]["plan"]);
        check(reference["schema"] == "unllm.native-file-program-source/1" &&
                reference["source"]["archive"] == project["source"]["archive"]["artifact"] &&
                reference["independent"]["candidate_executions"] == 0 &&
                policy["census"] == plan["census"], "Selection reference crossed the signed census");
        for (const auto &row : reference["declarations"])
          if (row["disposition"] == "prepared_upstream_scalar_source_fragment")
            signed_cases.insert(dump(row["identity"]["metadata"], false));
      }
      const auto &release_info = project["source"];
      const auto source_id = object({{"package",pkg},{"version",release_info["release"]["version"]},
          {"signer",release_info["signer"]},{"archive",release_info["archive"]["artifact"]}});
      std::map<std::tuple<bool, bool, std::string>, J> ranked;
      J selection = array();
      for (const auto &row : project["declarations"]) {
        if (!scoped(row)) {
          holds.append(
              object({{"name", row["name"]},
                      {"status", "outside_native_scalar_file_profile"}}));
          continue;
        }
        auto cls = row["declaration"]["class"].asString(),
             method = row["declaration"]["method"].asString();
        auto strong_name = "_ZN6duckdb" + std::to_string(cls.size()) + cls +
                           std::to_string(method.size()) + method + "Ev";
        if (!strong.contains(strong_name)) {
          holds.append(object(
              {{"name", row["name"]}, {"status", "factory_symbol_absent"}}));
          continue;
        }
        J entry = row;
        entry["elf_symbol"] = strong_name;
        const auto id =
            sha(dump(array({"unllm.native-sql-function/1",
                            project["source"]["archive"]["artifact"]["sha256"],
                            cls, method}),
                     false));
        entry["id"] = id;
        const auto &impl = row["implementation"];
        const auto declaration = object({{"member",impl["file"]},{"member_sha256",impl["sha256"]},
                                         {"line",impl["line"]},{"symbol",strong_name}});
        const auto prior = history.factories.find(cohort::factory_key(source_id, declaration));
        const bool seen = prior != history.factories.end();
        const bool upstream = signed_cases.contains(dump(row["source"], false));
        const auto rank = sha(plan["ranking_seed"].asString() + id);
        if (history.enabled())
          entry["selection"] = object({{"id",id},{"fallback_rank",rank},{"declaration",declaration},
             {"signed_cases_available",upstream},{"prior_factory_profiles",seen ? prior->second : array()}});
        ranked.emplace(std::tuple{seen, history.enabled() && !upstream, rank}, entry);
      }
      for (const auto &[order, row] : ranked) {
        const bool selected = parts.size() < plan["budget"].asUInt();
        if (history.enabled()) {
          auto receipt = row["selection"];
          receipt["disposition"] = selected ? "materialized" :
              std::get<0>(order) ? "deferred_seen_factory_pending_exact_signature" : "materialization_budget";
          selection.append(receipt);
        }
        if (!selected) continue;
        const auto d = work / row["id"].asString().substr(0, 26);
        fs::create_directory(d);
        const auto sym = row["elf_symbol"].asString();
        const auto obj = d / "native.o";
        const auto template_obj =
            row["status"] == "native_aggregate_part"
                ? (row["declaration"]["method"] == "GetFunction" ? agg : aggset)
                : (row["declaration"]["method"] == "GetFunction" ? single
                                                                 : set);
        run({copy, "--redefine-sym", "unllm_source_factory=" + sym,
             template_obj, obj});
        const Path slot = d / "part.so", linked = d / "libduckdb.so",
                   exe = d / "program";
        fs::create_hard_link(lib, linked);
        Strings link{cc,
                     "-shared",
                     "-Wl,-z,defs",
                     "-Wl,-soname,part.so",
                     "-Wl,-rpath,$ORIGIN",
                     common,
                     obj,
                     "-L" + d.string(),
                     "-l:libduckdb.so",
                     "-o",
                     slot};
        append(link, deps);
        run(link);
        run({cc, main, "-Wl,-rpath,$ORIGIN", "-Wl,-rpath-link," + d.string(),
             "-L" + d.string(), "-l:part.so", "-o", exe});
        parts.append(object(
            {{"id", row["id"]},
             {"rank", std::get<2>(order)},
             {"kind", row["status"]},
             {"name", row["name"]},
             {"elf_symbol", sym},
             {"implementation", row["implementation"]},
             {"declaration", row["declaration"]},
             {"metadata", row["metadata"]},
             {"service", pin(slot)},
             {"driver", pin(exe)},
             {"runtime", object({{"libduckdb.so", libpin}})},
             {"linkage", "strong_undefined_factory_from_signed_declaration"},
             {"candidate_executions", 0}}));
      }
      auto release = object({{"package", pkg},
                              {"source", project["source"]},
                              {"scope_holds", holds},
                              {"eligible", Json::UInt64(ranked.size())},
                              {"parts", parts},
                              {"runtime", libpin}});
      if (history.enabled())
        release["cohort_selection"] = object({{"history",history.summary()},
            {"budget",plan["budget"]},{"rows",selection}});
      if (plan.isMember("original_reference_sources")) {
        const auto original = assets / "relational/original";
        for (const auto &name : {"worker.cpp", "types.cpp", "types.hpp"})
          check(pin(original / name)["sha256"] == plan["original_reference_sources"][name],
                "Original reference source changed");
        const auto worker = work / "original-reference-worker";
        Strings cmd{cc, "-std=c++20", "-O1", "-g0", "-fPIC",
                    "-isystem", inc, "-I" + (root / "src/host").string(),
                    original / "worker.cpp", original / "types.cpp", lib, "-o", worker};
        append(cmd, deps);
        run(cmd);
        release["original_reference_worker"] = pin(worker);
      }
      projects.append(release);
    }
    write(out / "parts.json",
          object({{"schema", "unllm.native-sql-materialization/1"},
                  {"plan", planpin},
                  {"census", plan["census"]},
                  {"projects", projects},
                  {"qualification_credit", 0}}));
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
