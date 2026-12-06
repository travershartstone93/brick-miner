#include "../program/evidence.hpp"
#include "common.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <archive.h>
#include <archive_entry.h>
#include <iostream>
#include <regex>
#include <sstream>

namespace {
using namespace miner;
J pin(const Path &path) {
  QFile file(QString::fromStdString(path.string()));
  QCryptographicHash hash(QCryptographicHash::Sha256);
  check(file.open(QIODevice::ReadOnly) && hash.addData(&file),
        "Cannot hash " + path.string());
  return object({{"path", path.string()},
                 {"sha256", hash.result().toHex().toStdString()}});
}
std::map<std::string, std::string> toolkit(const J &source, const Path &sdk) {
  const auto pkg = program::verify_pin(source["binary"]["artifact"], 96);
  using A = std::unique_ptr<archive, decltype(&archive_read_free)>;
  A a(archive_read_new(), archive_read_free);
  archive_read_support_filter_all(a.get());
  archive_read_support_format_tar(a.get());
  check(archive_read_open_filename(a.get(), pkg.c_str(), 65536) == ARCHIVE_OK,
        "Invalid PostgreSQL package");
  archive_entry *e = nullptr;
  int status = 0;
  std::map<std::string, std::string> files;
  std::uint64_t total = 0;
  while ((status = archive_read_next_header(a.get(), &e)) == ARCHIVE_OK) {
    std::string name = archive_entry_pathname(e);
    if (archive_entry_filetype(e) != AE_IFREG || archive_entry_hardlink(e) ||
        (!name.starts_with("usr/include/postgresql/server/") &&
         !(name.starts_with("usr/lib/postgresql/bitcode/postgres/utils/adt/") &&
           name.ends_with(".bc"))))
      continue;
    auto n = archive_entry_size(e);
    check(n >= 0 && n <= 8 * 1024 * 1024 && (total += n) <= 180 * 1024 * 1024,
          "PostgreSQL SDK bounds");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    char buf[32768];
    la_ssize_t got;
    size_t seen = 0;
    while ((got = archive_read_data(a.get(), buf, sizeof(buf))) > 0) {
      hash.addData(QByteArrayView(buf, got));
      seen += got;
    }
    std::string h = hash.result().toHex().toStdString();
    Path path = sdk / name;
    check(got == 0 && seen == static_cast<size_t>(n) &&
              fs::canonical(path) == path && pin(path)["sha256"] == h &&
              files.emplace(name, h).second,
          "Signed SDK member changed");
  }
  check(status == ARCHIVE_EOF && files.size() > 100,
        "Incomplete PostgreSQL SDK");
  for (const auto &entry : fs::recursive_directory_iterator(
           sdk / "usr/include/postgresql/server")) {
    check(!entry.is_symlink() &&
              (entry.is_directory() ||
               files.contains(fs::relative(entry.path(), sdk).string())),
          "Unsigned include in PostgreSQL SDK");
  }
  return files;
}
bool eligible(const J &d) {
  static const std::set<std::string> tags{
      "bool",     "int2",  "int4", "int8", "float4",    "float8",
      "text",     "bytea", "date", "time", "timestamp", "timestamptz",
      "interval", "point", "lseg", "box",  "circle",    "line",
      "uuid",     "inet",  "cidr", "bit",  "varbit",    "numeric"};
  // Only local computation and the narrow memory/error ABI implemented by
  // pg_memory.cpp.
  static const std::set<std::string> externals{"palloc",
                                               "palloc0",
                                               "palloc_mul",
                                               "palloc0_mul",
                                               "repalloc_mul",
                                               "pfree",
                                               "repalloc",
                                               "pg_detoast_datum",
                                               "pg_detoast_datum_copy",
                                               "pg_detoast_datum_packed",
                                               "errstart",
                                               "errstart_cold",
                                               "errcode",
                                               "errmsg",
                                               "errmsg_internal",
                                               "errhint",
                                               "errdetail",
                                               "errfinish",
                                               "float_overflow_error",
                                               "float_underflow_error",
                                               "float_zero_divide_error",
                                               "__errno_location",
                                               "memcpy",
                                               "memmove",
                                               "memset",
                                               "memcmp",
                                               "bcmp",
                                               "strlen",
                                               "strnlen",
                                               "strchr",
                                               "strrchr",
                                               "strcmp",
                                               "strncmp",
                                               "memchr",
                                               "acos",
                                               "acosf",
                                               "acosh",
                                               "asin",
                                               "asinf",
                                               "asinh",
                                               "atan",
                                               "atan2",
                                               "atanf",
                                               "atanh",
                                               "cbrt",
                                               "ceil",
                                               "cos",
                                               "cosf",
                                               "cosh",
                                               "exp",
                                               "expm1",
                                               "floor",
                                               "fmod",
                                               "frexp",
                                               "hypot",
                                               "ldexp",
                                               "log",
                                               "log10",
                                               "log1p",
                                               "log2",
                                               "nearbyint",
                                               "pow",
                                               "rint",
                                               "round",
                                               "scalbn",
                                               "sin",
                                               "sincos",
                                               "sinf",
                                               "sinh",
                                               "sqrt",
                                               "sqrtf",
                                               "tan",
                                               "tanh",
                                               "trunc"};
  const auto &m = d["materialization"];
  if (d["disposition"] != "extracted_native_closure" ||
      !m.isMember("source_sha256") ||
      !tags.contains(d["prorettype"].asString()))
    return false;
  for (const auto &v : d["args"])
    if (!tags.contains(v.asString()))
      return false;
  for (const auto &v : m["external_symbols"])
    if (!externals.contains(v.asString()))
      return false;
  return true;
}
std::string descriptor(const J &row) {
  std::ostringstream out;
  out << "const char* v5_pg_input_type(unsigned i){static const char* const "
         "a[]={";
  for (const auto &t : row["args"])
    out << '"' << t.asString() << "\",";
  out << "};return a[i];}\nconst char* v5_pg_output_type(){return \""
      << row["prorettype"].asString() << "\";}\nunsigned v5_pg_arity(){return "
      << row["args"].size() << ";}\nunsigned v5_pg_oid(){return "
      << row["oid"].asString() << "u;}\n";
  return out.str();
}
} // namespace
int main(int argc, char **argv) {
  using namespace miner;
  try {
    check(argc == 4, "v5-build-pg-native-parts PLAN SHA NEW-DIRECTORY");
    const auto pp = pin(fs::absolute(argv[1]));
    check(pp["sha256"] == argv[2], "Changed PostgreSQL build plan");
    const auto plan = load(argv[1]);
    const auto src = root / "v5" / "relational";
    check(plan["schema"] == "unllm.materialize-native-postgresql/1" &&
              plan["budget"].isUInt() && plan["budget"].asUInt() <= 1100,
          "Build scope");
    for (const auto &name : {"pg_abi.hpp", "pg_values.hpp", "pg_extended.hpp",
                             "pg_memory.cpp", "pg_file.cpp"})
      check(plan["sources"][name] == pin(src / name)["sha256"],
            "Changed PG ABI source");
    auto tool = [&](const std::string &n, const Path &p) {
      const auto actual = fs::canonical(p);
      check(pin(actual) == plan["tools"][n], "Changed " + n);
      return actual;
    };
    const auto cc = tool("compiler", "/usr/bin/g++-15"),
               llc = tool("llc", "/usr/bin/llc"),
               copy = tool("objcopy", "/usr/bin/objcopy");
    const auto census = program::verify_pin(plan["census"], 32);
    const auto report = load(census);
    check(report["schema"] == "unllm.pg-native-parts/1" &&
              report["candidate_executions"] == 0,
          "Wrong source census");
    const auto sdk = census.parent_path() / "sdk";
    const auto signed_sdk = toolkit(report["source"], sdk);
    const auto opt = tool("opt", "/usr/bin/opt");
    auto header = sdk / "usr/include/postgresql/server";
    const auto inc = "-isystem" + header.string();
    const auto flags = command_args(object(
        {{"command",
          run({"pkg-config", "--libs", "--cflags", "Qt6Core", "jsoncpp"})}}));
    const auto out = fs::absolute(argv[3]);
    check(!fs::exists(out), "Output exists");
    fs::create_directories(out);
    const auto common = out / "file.o", memory = out / "memory.o",
               main = out / "driver.o";
    auto compile = [&](const Path &file, const Path &target) {
      Strings cmd{cc,  "-O1", "-g0", "-std=c++20", "-fPIC",
                  inc, "-c",  file,  "-o",         target};
      append(cmd, flags);
      run(cmd);
    };
    compile(src / "pg_file.cpp", common);
    compile(src / "pg_memory.cpp", memory);
    const auto driver = root / "v5/standard/file_main.cpp";
    check(pin(driver)["sha256"] == plan["driver_source"],
          "Changed file driver");
    compile(driver, main);
    const auto version = out / "exports";
    save(version, "{ global: unllm_standard_file_1; local: *; };\n");
    std::map<std::string, J> ranks;
    J holds = array(), parts = array();
    for (const auto &d : report["declarations"]) {
      if (!eligible(d)) {
        holds.append(
            object({{"oid", d["oid"]},
                    {"status", "unsupported_domain_or_external_dependency"}}));
        continue;
      }
      const auto name = d["prosrc"].asString();
      check(std::regex_match(name, std::regex("[a-zA-Z_][a-zA-Z0-9_]*")) &&
                std::regex_match(d["oid"].asString(),
                                 std::regex("[1-9][0-9]{0,9}")),
            "Malformed native symbol identity");
      const auto id =
          sha(dump(array({"unllm.postgres-native-closure/1",
                          report["source"]["archive"]["artifact"]["sha256"],
                          name, d["args"], d["prorettype"]}),
                   false));
      auto r = d;
      r["id"] = id;
      ranks.try_emplace(sha(id + plan["ranking_seed"].asString()), r);
    }
    for (const auto &[rank, d] : ranks) {
      if (parts.size() >= plan["budget"].asUInt())
        break;
      const auto slot = out / d["id"].asString().substr(0, 26);
      fs::create_directory(slot);
      const auto sym = d["prosrc"].asString();
      const auto bc = program::verify_pin(d["materialization"]["part"], 8);
      auto obj = slot / "native.o", thunk = slot / "entry.o",
           meta = slot / "metadata.o", service = slot / "part.so",
           exe = slot / "program";
      const auto mod = d["materialization"]["module"].asString();
      check(signed_sdk.contains(mod) &&
                signed_sdk.at(mod) ==
                    d["materialization"]["module_sha256"].asString(),
            "Crossed signed LLVM module");
      const auto rebuilt = slot / "closure.bc";
      run({opt, "-passes=internalize,globaldce",
           "-internalize-public-api-list=" + sym, sdk / mod, "-o", rebuilt});
      check(pin(rebuilt)["sha256"] == d["materialization"]["part"]["sha256"],
            "Source-extracted bitcode differs from clean signed replay");
      run({llc, "-O=1", "-filetype=obj", "-relocation-model=pic", bc, "-o",
           obj});
      run({copy, "--redefine-sym", "v5_pg_source=" + sym, memory, thunk});
      save(slot / "metadata.cpp", descriptor(d));
      compile(slot / "metadata.cpp", meta);
      Strings link{cc,
                   "-shared",
                   "-Wl,-z,defs",
                   "-Wl,-Bsymbolic",
                   "-Wl,-soname,part.so",
                   "-Wl,--version-script=" + version.string(),
                   thunk,
                   obj,
                   meta,
                   common,
                   "-lm",
                   "-o",
                   service};
      append(link, flags);
      auto res = execute(link);
      if (res.status || res.timed_out) {
        holds.append(object({{"oid", d["oid"]},
                             {"status", "unresolved_native_link"},
                             {"reason", res.err.substr(0, 500)}}));
        continue;
      }
      run({cc, main, "-Wl,-rpath,$ORIGIN", "-L" + slot.string(), "-l:part.so",
           "-o", exe});
      auto rec = d;
      rec["rank"] = rank;
      rec["service"] = pin(service);
      rec["driver"] = pin(exe);
      rec["runtime"] = object();
      rec["linkage"] = "signed_llvm_globaldce_strong_direct_reference";
      parts.append(rec);
    }
    write(out / "parts.json",
          object({{"schema", "unllm.native-postgres-materialization/1"},
                  {"source", report["source"]},
                  {"census", plan["census"]},
                  {"plan", pp},
                  {"eligible", Json::UInt64(ranks.size())},
                  {"scope_holds", holds},
                  {"parts", parts},
                  {"candidate_executions", 0},
                  {"qualification_credit", 0}}));
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
