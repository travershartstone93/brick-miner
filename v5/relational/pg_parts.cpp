#include "../program/evidence.hpp"
#include "common.hpp"
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
namespace {
using namespace miner;
using Docs = std::map<std::string, std::string>;
Docs select_members(const Path &source, const std::string &prefix,
                    const Path &sdk, bool binary) {
  using A = std::unique_ptr<archive, decltype(&archive_read_free)>;
  A a(archive_read_new(), archive_read_free);
  archive_read_support_filter_all(a.get());
  archive_read_support_format_tar(a.get());
  check(archive_read_open_filename(a.get(), source.c_str(), 65536) ==
            ARCHIVE_OK,
        "Cannot read PG archive");
  Docs docs;
  archive_entry *e = nullptr;
  int status;
  uint64_t total = 0;
  while ((status = archive_read_next_header(a.get(), &e)) == ARCHIVE_OK) {
    if (archive_entry_filetype(e) != AE_IFREG || archive_entry_hardlink(e))
      continue;
    std::string name = archive_entry_pathname(e);
    if (!name.starts_with(prefix))
      continue;
    name.erase(0, prefix.size());
    Path rel = name;
    if (rel.is_absolute() || rel.lexically_normal() != rel ||
        *rel.begin() == "..")
      continue;
    bool keep = binary
                    ? (name.starts_with("usr/include/postgresql/server/") ||
                       (name.starts_with(
                            "usr/lib/postgresql/bitcode/postgres/utils/adt/") &&
                        name.ends_with(".bc")))
                    : (name == "src/include/catalog/pg_proc.h" ||
                       name == "src/include/catalog/pg_proc.dat" ||
                       name == "src/include/catalog/pg_operator.dat" ||
                       name == "src/include/catalog/pg_type.dat" ||
                       (name.starts_with("src/backend/utils/adt/") &&
                        name.ends_with(".c")));
    if (!keep)
      continue;
    auto n = archive_entry_size(e);
    check(n >= 0 && n <= 8 * 1024 * 1024 && (total += n) <= 180 * 1024 * 1024,
          "PG source member budget");
    std::string data(n, '\0');
    size_t pos = 0;
    while (pos < data.size()) {
      auto got =
          archive_read_data(a.get(), data.data() + pos, data.size() - pos);
      check(got > 0, "Truncated PG member");
      pos += got;
    }
    if (binary) {
      auto file = sdk / rel;
      fs::create_directories(file.parent_path());
      check(!fs::exists(file), "Duplicate package member");
      save(file, data);
    } else
      check(docs.emplace(name, std::move(data)).second,
            "Duplicate PG source member");
  }
  check(status == ARCHIVE_EOF, "Invalid archive");
  return docs;
}
std::vector<J> records(const std::string &s) {
  std::vector<J> all;
  std::istringstream in(s);
  std::string buf;
  unsigned line = 0, first = 0;
  static const std::regex field(
      R"(\b([a-z_][a-z_0-9]*)\s*=>\s*'((?:[^'\\]|\\.)*)')");
  for (std::string l; std::getline(in, l);) {
    ++line;
    if (l.starts_with("#"))
      continue;
    if (l.starts_with("{")) {
      first = line;
      buf.clear();
    }
    if (!first)
      continue;
    buf += l + "\n";
    if (!std::regex_search(l, std::regex(R"(\}\s*,?\s*$)")))
      continue;
    J rec = object({{"line", first}});
    for (std::sregex_iterator i(buf.begin(), buf.end(), field), end; i != end;
         ++i)
      rec[(*i)[1]] = (*i)[2].str();
    if (rec["oid"].isString())
      all.push_back(rec);
    first = 0;
  }
  return all;
}
std::string val(const J &v, const char *k, const char *fallback) {
  return v.isMember(k) ? v[k].asString() : fallback;
}
std::set<std::string> unresolved(const std::string &nm) {
  std::istringstream in(nm);
  std::set<std::string> out;
  for (std::string kind, name; in >> kind >> name;)
    if (kind == "U")
      out.insert(name);
  return out;
}
J strings_json(const std::set<std::string> &v) {
  J a = array();
  for (auto &s : v)
    a.append(s);
  return a;
}
} // namespace
int main(int argc, char **argv) {
  using namespace miner;
  try {
    check(argc == 4, "v5-pg-native-parts DISCOVERY SHA256 NEW-OUTPUT");
    Path f = fs::absolute(argv[1]), out = fs::absolute(argv[3]);
    check(sha(bytes(f)) == argv[2] && !fs::exists(out),
          "Changed discovery or reused census");
    auto discovery = load(f);
    check(discovery["schema"] == "unllm.program-source-followthrough/1",
          "Invalid discovery");
    fs::create_directories(out);
    J packages = array();
    for (auto &pr : discovery["projects"]) {
      if (!pr["source"].isObject())
        continue;
      auto rel = pr["source"];
      auto src = program::verify_pin(rel["archive"]["artifact"], 768);
      auto prefix = rel["archive_root"].asString();
      auto docs = select_members(src, prefix.empty() ? prefix : prefix + "/",
                                 {}, false);
      if (!docs.contains("src/include/catalog/pg_proc.dat"))
        continue;
      auto work = out / pr["row"]["package"].asString(), sdk = work / "sdk";
      fs::create_directories(work);
      const auto &header = docs.at("src/include/catalog/pg_proc.h");
      for (const auto &proof :
           {"prolang BKI_DEFAULT(internal)", "prokind BKI_DEFAULT(f)",
            "provolatile BKI_DEFAULT(i)", "proretset BKI_DEFAULT(f)",
            "proisstrict BKI_DEFAULT(t)"})
        check(header.find(proof) != header.npos,
              "Unverified target ABI catalog defaults");
      select_members(program::verify_pin(rel["binary"]["artifact"], 96), "",
                     sdk, true);
      const auto &layout = docs.at("src/backend/utils/adt/numeric.c");
      const std::regex base(
          R"(#if 1\s*#define NBASE\s+10000[\s\S]{0,600}typedef int16 NumericDigit;)");
      check(std::regex_search(layout, base),
            "Unknown PostgreSQL packed decimal base");
      for (const auto &marker :
           {"struct NumericShort", "struct NumericLong", "NUMERIC_NEG",
            "NUMERIC_SHORT_WEIGHT_SIGN_MASK", "NUMERIC_SHORT_DSCALE_SHIFT"})
        check(layout.find(marker) != layout.npos,
              "Unknown PostgreSQL numeric representation");
      std::map<std::string, std::vector<J>> ops;
      for (auto &op : records(docs.at("src/include/catalog/pg_operator.dat")))
        ops[op["oprcode"].asString()].push_back(op);
      const auto bcdir = sdk / "usr/lib/postgresql/bitcode/postgres/utils/adt";
      std::map<std::string, std::vector<Path>> locator;
      for (const auto &e : fs::directory_iterator(bcdir)) {
        if (e.path().extension() != ".bc")
          continue;
        auto so = run(
            {"/usr/bin/llvm-nm", "--defined-only", "--format=posix", e.path()});
        std::istringstream t(so);
        for (std::string line; std::getline(t, line);) {
          std::istringstream fields(line);
          std::string name, type;
          fields >> name >> type;
          if (type == "T")
            locator[name].push_back(e.path());
        }
      }
      static const std::set<std::string> types{
          "bool",     "int2",  "int4", "int8", "float4",    "float8",
          "text",     "bytea", "date", "time", "timestamp", "timestamptz",
          "interval", "point", "lseg", "box",  "circle",    "line",
          "uuid",     "inet",  "cidr", "bit",  "varbit",    "numeric"};
      static const std::regex symbol(R"([A-Za-z_][A-Za-z_0-9]*)");
      const auto procfile = "src/include/catalog/pg_proc.dat";
      auto decls = records(docs.at(procfile));
      J report = array();
      std::map<std::string, J> cached;
      std::map<std::string, unsigned> reasons;
      for (auto d : decls) {
        std::string sym = d["prosrc"].asString(), status;
        J arg = array();
        std::istringstream words(d["proargtypes"].asString());
        for (std::string x; words >> x;)
          arg.append(x);
        if (!std::regex_match(sym, symbol) ||
            val(d, "prolang", "internal") != "internal" ||
            val(d, "prokind", "f") != "f" ||
            val(d, "provolatile", "i") != "i" ||
            val(d, "proretset", "f") != "f" ||
            val(d, "proisstrict", "t") != "t" || d.isMember("provariadic"))
          status = "nonportable_or_context_dependent_declaration";
        else if (arg.empty() || arg.size() > 6 ||
                 !types.contains(d["prorettype"].asString()) ||
                 std::any_of(arg.begin(), arg.end(), [&](const J &x) {
                   return !types.contains(x.asString());
                 }))
          status = "outside_typed_file_abi";
        else if (!locator.contains(sym) || locator.at(sym).size() != 1)
          status = "no_unique_signed_native_definition";
        else {
          const auto module = locator.at(sym).front();
          const auto sourcefile =
              "src/backend/utils/adt/" + module.stem().string() + ".c";
          auto material = cached.find(sym);
          if (material == cached.end()) {
            const auto part = work / "extracted" / (sym + ".bc");
            fs::create_directories(part.parent_path());
            auto ret = execute({"/usr/bin/opt", "-passes=internalize,globaldce",
                                "-internalize-public-api-list=" + sym, module,
                                "-o", part});
            if (ret.status || ret.timed_out)
              cached[sym] = object({{"status", "llvm_closure_failed"}});
            else {
              auto missing = unresolved(
                  run({"/usr/bin/llvm-nm", "--undefined-only", part}));
              J loc = object({{"module", fs::relative(module, sdk).string()},
                              {"module_sha256", sha(bytes(module))},
                              {"part", object({{"path", part.string()},
                                               {"sha256", sha(bytes(part))}})},
                              {"external_symbols", strings_json(missing)}});
              if (docs.contains(sourcefile)) {
                loc["source_member"] = sourcefile;
                loc["source_sha256"] = sha(docs.at(sourcefile));
              }
              cached[sym] = loc;
            }
          }
          d["materialization"] = cached.at(sym);
          d["args"] = arg;
          d["ops"] = array();
          if (ops.contains(d["proname"].asString())) {
            for (const auto &op : ops.at(d["proname"].asString())) {
              auto types = array();
              for (const auto field : {"oprleft", "oprright"}) {
                auto name = op[field].asString();
                if (!name.empty() && name != "0")
                  types.append(name);
              }
              if (types == arg && op["oprresult"] == d["prorettype"])
                d["ops"].append(op);
            }
          }
          status = cached.at(sym).isMember("part") ? "extracted_native_closure"
                                                   : "llvm_closure_failed";
        }
        d["disposition"] = status;
        ++reasons[status];
        report.append(d);
      }
      J counts = object();
      for (auto &[reason, n] : reasons)
        counts[reason] = n;
      write(work / "parts.json",
            object({{"schema", "unllm.pg-native-parts/1"},
                    {"package", pr["row"]["package"]},
                    {"source", rel},
                    {"source_catalog_sha256", sha(docs.at(procfile))},
                    {"decimal_layout_source",
                     object({{"member", "src/backend/utils/adt/numeric.c"},
                             {"sha256", sha(layout)}})},
                    {"declarations", report},
                    {"counts", counts},
                    {"candidate_executions", 0}}));
      packages.append(object({{"path", (work / "parts.json").string()},
                              {"sha256", sha(bytes(work / "parts.json"))},
                              {"counts", counts}}));
    }
    write(out / "census.json",
          object({{"schema", "unllm.pg-source-materialization/1"},
                  {"registry_sha256", argv[2]},
                  {"projects", packages},
                  {"qualifications", 0}}));
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
