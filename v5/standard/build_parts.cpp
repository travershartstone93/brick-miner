#include "common.hpp"
#include <archive.h>
#include <archive_entry.h>
#include <iostream>
#include <memory>
#include <regex>
#include <sstream>

using namespace miner;
namespace {
constexpr std::uintmax_t mib = 1048576;
J pin(const Path &path) {
  return object({{"path", path.string()}, {"sha256", sha(bytes(path))}});
}
Path checked(const J &ref, unsigned limit = 64) {
  const Path p = ref["path"].asString();
  check(p.is_absolute() && fs::is_regular_file(p) &&
            fs::file_size(p) <= limit * mib && pin(p) == ref,
        "Crossed input pin for " + p.string());
  return p;
}
using Files = std::map<std::string, std::string>;
Files members(const Path &path, const std::regex &keep) {
  std::unique_ptr<archive, decltype(&archive_read_free)> reader(
      archive_read_new(), archive_read_free);
  check(bool(reader), "Archive allocation failed");
  archive_read_support_filter_all(reader.get());
  archive_read_support_format_tar(reader.get());
  check(archive_read_open_filename(reader.get(), path.c_str(), 65536) ==
            ARCHIVE_OK,
        "Archive open failed");
  Files result;
  std::uintmax_t total = 0;
  archive_entry *item = nullptr;
  int status;
  while ((status = archive_read_next_header(reader.get(), &item)) ==
         ARCHIVE_OK) {
    const std::string name = archive_entry_pathname(item);
    if (!std::regex_match(name, keep) ||
        archive_entry_filetype(item) != AE_IFREG)
      continue;
    auto size = archive_entry_size(item);
    check(size >= 0 && size <= 32 * 1024 * 1024 &&
              (total += size) <= 64 * mib && !result.contains(name),
          "Ambiguous or oversized archive member");
    std::string data(size, '\0');
    size_t offset = 0;
    while (offset < data.size()) {
      auto n = archive_read_data(reader.get(), data.data() + offset,
                                 data.size() - offset);
      check(n > 0, "Truncated archive member");
      offset += static_cast<size_t>(n);
    }
    result.emplace(name, std::move(data));
  }
  check(status == ARCHIVE_EOF, "Truncated archive");
  return result;
}
struct Registration {
  std::string name, symbol;
  int arity;
  unsigned line;
};
std::map<std::string, Registration> registrations(const std::string &content) {
  const std::regex shape(
      R"re(^\{"([^"]+)" ECL_FUN\("(cl_[A-Za-z0-9_]+)", (?:ECL_NAME\()?([A-Za-z0-9_]+)\)?, (-?[0-9]+)\) ECL_VAR\(CL_ORDINARY,)re");
  std::map<std::string, Registration> result;
  std::istringstream lines(content);
  unsigned number = 0;
  for (std::string line; std::getline(lines, line);) {
    ++number;
    std::smatch m;
    if (std::regex_search(line, m, shape) && m[2].str() == m[3].str())
      check(
          result
              .emplace(m[1], Registration{m[1], m[2], std::stoi(m[4]), number})
              .second,
          "Repeated public registration");
  }
  check(!result.empty(), "No callable native registration");
  return result;
}
Strings words(const std::string &s) {
  Strings out;
  std::istringstream in(s);
  for (std::string word; in >> word;)
    out.push_back(word);
  return out;
}
std::set<std::string> exported(const Path &runtime) {
  std::set<std::string> result;
  std::istringstream table(
      run({"/usr/bin/nm", "-D", "--defined-only", runtime}));
  for (std::string line; std::getline(table, line);) {
    const auto cols = words(line);
    if (cols.size() == 3 && (cols[1] == "T" || cols[1] == "W"))
      result.insert(cols[2]);
  }
  return result;
}
void materialize(const J &plan, const Path &work, const std::string &plan_pin) {
  check(plan["schema"] == "unllm.standard-native-build/1" && !fs::exists(work),
        "Unexpected plan or existing output");
  const auto pkg = checked(plan["package"]), source = checked(plan["source"]),
             recipe = checked(plan["recipe"], 2);
  const auto key = checked(plan["keyring"], 8),
             sig = checked(plan["signature"], 1);
  const auto manifest = load(checked(plan["reference"]));
  check(manifest["schema"] == "unllm.standard-program-reference/1" &&
            manifest["declarations"].isArray(),
        "Wrong reference schema");
  const auto proof =
      run({"/usr/bin/gpgv", "--status-fd=1", "--keyring", key, sig, pkg});
  check(proof.find("[GNUPG:] VALIDSIG ") != std::string::npos,
        "Unsigned native program distribution");
  auto package = members(
      pkg,
      std::regex(
          R"(\.BUILDINFO|\.PKGINFO|usr/include/ecl/(?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_.-]+\.h|usr/lib/libecl\.so\.[0-9.]+)"));
  check(package.at(".BUILDINFO")
                .find("pkgbuild_sha256sum = " + sha(bytes(recipe)) + "\n") !=
            std::string::npos,
        "Recipe differs from the signed build");
  const auto sum = words(run({"/usr/bin/b2sum", source})).at(0);
  check(bytes(recipe).find("'" + sum + "'") != std::string::npos,
        "Source differs from the authenticated recipe");
  const auto native =
      members(source, std::regex(R"([^/]+/src/c/symbols_list\.h)"));
  check(native.size() == 1, "Donor symbol registry missing or ambiguous");
  const auto &code = native.begin()->second;
  const auto table = registrations(code);
  fs::create_directories(work / "include/ecl");
  fs::create_directory(work / "runtime");
  Path library;
  for (const auto &[name, data] : package) {
    if (name.starts_with("usr/include/ecl/")) {
      const auto relative = Path(name).lexically_relative("usr/include");
      check(!relative.is_absolute() && relative == relative.lexically_normal(),
            "Invalid header path");
      const auto dest = work / "include" / relative;
      fs::create_directories(dest.parent_path());
      save(dest, data);
    } else if (name.starts_with("usr/lib/libecl.so.")) {
      check(library.empty(), "More than one native runtime");
      library = work / "runtime" / Path(name).filename();
      save(library, data);
    }
  }
  check(!library.empty(), "Missing signed runtime");
  const auto exports = exported(library);
  const auto dynamic = run({"/usr/bin/readelf", "-d", library});
  std::smatch soname;
  check(std::regex_search(
            dynamic, soname,
            std::regex(R"(Library soname: \[(libecl\.so\.[0-9.]+)\])")),
        "Invalid native SONAME");
  const auto soname_path = library.parent_path() / soname[1].str();
  if (soname_path != library)
    fs::create_hard_link(library, soname_path);
  const auto libpin = sha(bytes(library));
  const auto unit = checked(plan["file_transport"], 1),
             sel = checked(plan["selector"], 1),
             main = checked(plan["file_main"], 1);
  const Path compiler = "/usr/bin/g++";
  auto flags =
      words(run({"/usr/bin/pkg-config", "--cflags", "Qt6Core", "jsoncpp"}));
  auto libs =
      words(run({"/usr/bin/pkg-config", "--libs", "Qt6Core", "jsoncpp"}));
  Strings common{compiler,
                 "-std=c++20",
                 "-Os",
                 "-fPIC",
                 "-fvisibility=hidden",
                 "-DQT_NO_KEYWORDS",
                 "-I" + (work / "include").string()};
  auto compile = common;
  append(compile, flags);
  append(compile, {"-c", unit, "-o", work / "native_file.o"});
  run(compile);
  run({compiler, "-std=c++20", "-Os", "-c", main, "-o", work / "file_main.o"});
  J rows = array(), counts = object();
  std::set<std::string> selected;
  for (const auto &item : manifest["declarations"]) {
    const auto name = item["name"].asString();
    auto entry =
        object({{"name", name}, {"source_status", item["disposition"]}});
    auto state = [&]() -> std::string {
      if (item["disposition"] != "prepared_independent_reference")
        return "upstream_hold";
      const auto found = table.find(name);
      if (found == table.end())
        return "no_common_lisp_native_registration";
      const auto &reg = found->second;
      const auto &claim = item["registration"];
      check(claim["symbol"] == reg.symbol &&
                claim["line"].asUInt() == reg.line &&
                claim["sha256"] == sha(code),
            "Reference crossed the signed native registry");
      if (!exports.contains(reg.symbol))
        return "no_runtime_export";
      if (reg.arity > 12 || reg.arity < -13)
        return "arity_outside_transport";
      check(selected.insert(reg.symbol).second,
            "Duplicate registered provider");
      const auto dir = work / reg.symbol;
      fs::create_directory(dir);
      auto cmd = common;
      append(cmd, {"-DUNLLM_ECL_LINK_NAME=\"" + reg.symbol + "\"",
                   "-DUNLLM_ECL_ARITY=" + std::to_string(reg.arity),
                   "-DUNLLM_ECL_SHA=\"" + libpin + "\"", "-c", sel, "-o",
                   dir / "selector.o"});
      run(cmd);
      Strings ld{compiler,
                 "-shared",
                 "-Wl,-z,defs,-z,now",
                 "-Wl,-rpath,$ORIGIN",
                 work / "native_file.o",
                 dir / "selector.o",
                 library};
      append(ld, libs);
      append(ld, {"-ldl", "-o", dir / "part.so"});
      run(ld);
      fs::create_hard_link(library, dir / soname[1].str());
      run({compiler, work / "file_main.o", "-L" + dir.string(), "-l:part.so",
           "-Wl,-rpath-link," + dir.string(), "-Wl,-rpath,$ORIGIN", "-o",
           dir / "program"});
      const auto undef = words(
          run({"/usr/bin/nm", "-D", "--undefined-only", dir / "part.so"}));
      check(std::find(undef.begin(), undef.end(), reg.symbol) != undef.end(),
            "Part did not link the selected native symbol");
      entry["reference_group"] = item["operation_group"];
      entry["reference_sha256"] = sha(dump(item, false));
      entry["symbol"] = reg.symbol;
      entry["arity"] = reg.arity;
      entry["line"] = reg.line;
      entry["library"] = pin(dir / soname[1].str());
      entry["service"] = pin(dir / "part.so");
      entry["program"] = pin(dir / "program");
      return "linked_native_component";
    }();
    entry["disposition"] = state;
    counts[state] = counts[state].asUInt() + 1;
    rows.append(entry);
  }
  write(work / "parts.json",
        object({{"schema", "unllm.standard-native-parts/1"},
                {"plan_sha256", plan_pin},
                {"reference", plan["reference"]},
                {"source", plan["source"]},
                {"package", plan["package"]},
                {"registry_member", native.begin()->first},
                {"registry_sha256", sha(code)},
                {"signer_receipt", proof},
                {"runtime", pin(library)},
                {"soname", soname[1].str()},
                {"compiler", pin(compiler)},
                {"counts", counts},
                {"declarations", rows},
                {"candidate_executions", 0}}));
}
} // namespace
int main(int argc, char **argv) try {
  check(argc == 4, "usage: v5-standard-native-parts PLAN SHA256 NEW_OUTPUT");
  const Path file = fs::canonical(argv[1]);
  const std::string digest = argv[2];
  check(sha(bytes(file)) == digest, "Wrong build plan");
  materialize(load(file), fs::absolute(argv[3]), digest);
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << "\n";
  return 1;
}
