#include "common.hpp"
#include "../program/evidence.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <archive.h>
#include <archive_entry.h>
#include <iostream>
#include <regex>
#include <sstream>
namespace {
using namespace miner;
struct Doc {
  std::string member, body, hash;
};
struct Factory {
  std::string cls, member, method;
  std::size_t line;
  bool aggregate;
};
J pin(const Path &f) {
  QFile file(QString::fromStdString(f.string()));
  QCryptographicHash hash(QCryptographicHash::Sha256);
  check(file.open(QIODevice::ReadOnly) && hash.addData(&file),
        "Cannot hash SQL asset");
  return object(
      {{"path", f.string()}, {"sha256", hash.result().toHex().toStdString()}});
}
std::map<std::string, Doc> documents(const Path &src,
                                     const std::string &prefix) {
  using A = std::unique_ptr<archive, decltype(&archive_read_free)>;
  A ar(archive_read_new(), archive_read_free);
  archive_read_support_filter_all(ar.get());
  archive_read_support_format_tar(ar.get());
  check(archive_read_open_filename(ar.get(), src.c_str(), 65536) == ARCHIVE_OK,
        "SQL source archive unreadable");
  std::map<std::string, Doc> docs;
  archive_entry *e = nullptr;
  int status = 0;
  size_t total = 0;
  while ((status = archive_read_next_header(ar.get(), &e)) == ARCHIVE_OK) {
    std::string full = archive_entry_pathname(e);
    if (archive_entry_filetype(e) != AE_IFREG || archive_entry_hardlink(e) ||
        !full.starts_with(prefix))
      continue;
    const auto f = full.substr(prefix.size());
    Path rel = f;
    if (rel.is_absolute() || rel.lexically_normal() != rel ||
        *rel.begin() == "..")
      continue;
    const bool code = (f.starts_with("src/") || f.starts_with("extension/")) &&
                      (f.ends_with("functions.json") ||
                       f.ends_with("functions.hpp") || f.ends_with(".cpp"));
    if (!code)
      continue;
    auto n = archive_entry_size(e);
    if (n < 0 || n > 2 * 1024 * 1024)
      continue;
    check((total += n) <= 128 * 1024 * 1024 && docs.size() < 20000,
          "SQL source budget");
    std::string body(n, '\0');
    size_t pos = 0;
    while (pos < body.size()) {
      auto got =
          archive_read_data(ar.get(), body.data() + pos, body.size() - pos);
      check(got > 0, "Truncated SQL source");
      pos += got;
    }
    auto hash = sha(body);
    check(docs.emplace(f, Doc{f, std::move(body), std::move(hash)}).second,
          "Repeated SQL source member");
  }
  check(status == ARCHIVE_EOF, "Truncated SQL archive");
  return docs;
}
std::size_t line_of(const std::string &s, std::size_t p) {
  return 1 + std::count(s.begin(), s.begin() + p, '\n');
}
std::map<std::string, Factory>
factories(const std::map<std::string, Doc> &docs) {
  std::map<std::string, Factory> out;
  static const std::regex start(R"(struct ([A-Za-z][A-Za-z0-9_]*)\s*\{)"),
      name(R"sql(\bName\s*=\s*"([^"\\]+)")sql"),
      method(
          R"(static\s+(Scalar|Aggregate)Function(Set)?\s+(GetFunctions?)\(\))");
  for (const auto &[path, d] : docs) {
    if (!path.ends_with("functions.hpp"))
      continue;
    for (std::sregex_iterator i(d.body.begin(), d.body.end(), start), end;
         i != end; ++i) {
      const auto at = static_cast<size_t>(i->position()),
                 close = d.body.find("};", at);
      if (close == std::string::npos)
        continue;
      const auto part = d.body.substr(at, close - at);
      std::smatch n, m;
      if (!std::regex_search(part, n, name) ||
          !std::regex_search(part, m, method))
        continue;
      Factory factory{(*i)[1], path, m[3], line_of(d.body, at),
                      m[1] == "Aggregate"};
      out.emplace(factory.cls, std::move(factory));
    }
  }
  return out;
}
std::map<std::string, J> definitions(const std::map<std::string, Doc> &docs) {
  static const std::regex fun(
      R"(\b([A-Za-z_][A-Za-z0-9_]*Fun)::(GetFunctions?)\s*\(\s*\)\s*\{)");
  std::map<std::string, J> out;
  for (const auto &[path, d] : docs)
    if (path.ends_with(".cpp"))
      for (std::sregex_iterator i(d.body.begin(), d.body.end(), fun), end;
           i != end; ++i) {
        auto &refs = out[(*i)[1]];
        if (!refs.isArray())
          refs = array();
        refs.append(
            object({{"method", (*i)[2].str()},
                    {"file", path},
                    {"line", Json::UInt64(line_of(d.body, i->position()))},
                    {"sha256", d.hash}}));
      }
  return out;
}
} // namespace
int main(int argc, char **argv) {
  using namespace miner;
  try {
    check(argc == 4,
          "v5-relational-program-census DISCOVERY SHA256 NEW-DIRECTORY");
    Path file = argv[1], out = fs::absolute(argv[3]);
    check(pin(file)["sha256"] == argv[2] && !fs::exists(out),
          "Changed mining input or reused output directory");
    fs::create_directories(out);
    auto ledger = load(file);
    check(ledger["schema"] == "unllm.program-source-followthrough/1",
          "Unexpected release ledger");
    J projects = array();
    for (const auto &row : ledger["projects"]) {
      if (!row["source"].isObject())
        continue;
      const auto &source = row["source"];
      const auto src = program::verify_pin(source["archive"]["artifact"], 768);
      const auto base = source["archive_root"].asString();
      const auto docs = documents(src, base.empty() ? base : base + "/");
      auto signed_factories = factories(docs);
      if (signed_factories.empty())
        continue;
      const auto implementations = definitions(docs);
      const auto dst = out / row["row"]["package"].asString();
      fs::create_directory(dst);
      J rows = array();
      std::map<std::string, std::vector<std::string>> by_name;
      static const std::regex c_name(R"sql(\bName\s*=\s*"([^"\\]+)")sql");
      for (const auto &[cls, f] : signed_factories) {
        const auto &d = docs.at(f.member);
        const auto at = d.body.find("struct " + cls + " {");
        if (at == d.body.npos)
          continue;
        std::smatch m;
        auto body = d.body.substr(at, d.body.find("};", at) - at);
        if (std::regex_search(body, m, c_name))
          by_name[m[1]].push_back(cls);
      }
      for (const auto &[member, d] : docs) {
        if (!member.ends_with("/functions.json"))
          continue;
        J entries;
        try {
          entries = parse(d.body);
        } catch (...) {
          continue;
        }
        if (!entries.isArray())
          continue;
        for (Json::ArrayIndex i = 0; i < entries.size(); ++i) {
          const auto &e = entries[i];
          if (!e.isObject() || !e["name"].isString())
            continue;
          const auto name = e["name"].asString(), type = e["type"].asString();
          auto record = object({{"name", name},
                                {"metadata", e},
                                {"source", object({{"member", member},
                                                   {"sha256", d.hash},
                                                   {"index", i}})}});
          auto cls = e["struct"].asString();
          const auto names = by_name.find(name);
          if (cls.empty() && names != by_name.end() &&
              names->second.size() == 1)
            cls = names->second.front();
          if (!signed_factories.contains(cls)) {
            record["status"] = "no_unique_native_declaration";
            rows.append(record);
            continue;
          }
          const auto &f = signed_factories.at(cls);
          const auto &decl = docs.at(f.member);
          const auto inc = f.member.find("/include/");
          if (inc == f.member.npos) {
            record["status"] = "header_location_unverified";
            rows.append(record);
            continue;
          }
          const auto header = f.member.substr(inc + 9);
          auto placed = dst / "include" / header;
          fs::create_directories(placed.parent_path());
          if (!fs::exists(placed))
            save(placed, decl.body);
          record["declaration"] = object({{"class", cls},
                                          {"method", f.method},
                                          {"member", f.member},
                                          {"line", Json::UInt64(f.line)},
                                          {"sha256", decl.hash},
                                          {"header", header},
                                          {"include_file", pin(placed)}});
          auto defs = implementations.find(cls);
          if (defs == implementations.end() || defs->second.size() != 1 ||
              defs->second[0]["method"] != f.method)
            record["status"] = "native_implementation_not_resolved";
          else {
            record["implementation"] = defs->second[0];
            record["status"] =
                f.aggregate ? "native_aggregate_part" : "native_scalar_part";
          }
          rows.append(record);
        }
      }
      projects.append(object({{"package", row["row"]["package"]},
                              {"source", source},
                              {"declarations", rows}}));
    }
    auto report =
        object({{"schema", "unllm.native-relational-program-census/1"},
                {"discovery", pin(file)},
                {"projects", projects},
                {"candidate_executions", 0},
                {"catalog_additions", 0}});
    write(out / "census.json", report);
    std::cout << projects.size() << " relational sources reconciled\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
