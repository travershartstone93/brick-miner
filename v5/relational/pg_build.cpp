#include "common.hpp"
#include "evidence.hpp"
#include <QCryptographicHash>
#include <QFile>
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
bool eligible(const J &d) {
  static const std::set<std::string> tags{
      "bool",      "int2",        "int4",     "int8",  "float4",
      "float8",    "text",        "bytea",    "date",  "time",
      "timestamp", "timestamptz", "interval", "point", "lseg",
      "box",       "circle",      "line",     "uuid"};
  // Only local computation and the narrow memory/error ABI implemented by
  // pg_memory.cpp.
  static const std::set<std::string> externals{"palloc",
                                               "palloc0",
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
    for (const auto &name :
         {"pg_abi.hpp", "pg_values.hpp", "pg_memory.cpp", "pg_file.cpp"})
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
    auto header = census.parent_path() / "sdk/usr/include/postgresql/server";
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
