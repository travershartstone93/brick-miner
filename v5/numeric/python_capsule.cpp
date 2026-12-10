#include "followthrough.hpp"
#include <QLockFile>
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <iostream>
#include <regex>
#include <sstream>
using namespace miner;
namespace ft = miner::program::followthrough;
namespace {
using Reader = std::unique_ptr<archive, decltype(&archive_read_free)>;
std::map<std::string, std::string> supplied(const Path &file, J &notices,
                                            J &extras) {
  Reader ar(archive_read_new(), archive_read_free);
  archive_read_support_filter_all(ar.get());
  archive_read_support_format_tar(ar.get());
  check(archive_read_open_filename(ar.get(), file.c_str(), 65536) == ARCHIVE_OK,
        "Bad signed package");
  std::map<std::string, std::string> modules;
  archive_entry *e = nullptr;
  size_t size = 0;
  int status = 0;
  static const std::regex library(
      R"(^usr/lib/python([0-9]+\.[0-9]+)/site-packages/([A-Za-z_][A-Za-z0-9_/]*\.py)$)");
  while ((status = archive_read_next_header(ar.get(), &e)) == ARCHIVE_OK) {
    std::string path = archive_entry_pathname(e);
    std::smatch match;
    if (archive_entry_filetype(e) != AE_IFREG || archive_entry_hardlink(e) ||
        path.find("..") != path.npos)
      continue;
    const bool python = std::regex_match(path, match, library);
    const bool notice = path.starts_with("usr/share/licenses/") ||
                        path.find(".dist-info/licenses/") != path.npos;
    if (!python && !notice) {
      if (path.find("/site-packages/") != path.npos &&
          !path.ends_with(".pyc") && path.find(".dist-info/") == path.npos)
        extras.append(path);
      continue;
    }
    const auto n = archive_entry_size(e);
    check(n >= 0 && n <= 4 * 1024 * 1024 && (size += n) <= 128 * 1024 * 1024,
          "Oversized pure package");
    std::string data(n, '\0');
    size_t offset = 0;
    while (offset < data.size()) {
      const auto got = archive_read_data(ar.get(), data.data() + offset,
                                         data.size() - offset);
      check(got > 0, "Truncated pure package");
      offset += got;
    }
    if (notice) {
      notices.append(
          object({{"path", path}, {"sha256", sha(data)}, {"text", data}}));
      continue;
    }
    const auto name = match[2].str();
    check(modules.emplace(name, std::move(data)).second,
          "Duplicate signed module");
  }
  check(status == ARCHIVE_EOF && !modules.empty(),
        "Missing source modules in signed distribution");
  return modules;
}
void archive_modules(const Path &dest,
                     const std::map<std::string, std::string> &modules) {
  using Writer = std::unique_ptr<archive, decltype(&archive_write_free)>;
  Writer ar(archive_write_new(), archive_write_free);
  check(archive_write_set_format_zip(ar.get()) == ARCHIVE_OK &&
            archive_write_zip_set_compression_deflate(ar.get()) == ARCHIVE_OK &&
            archive_write_open_filename(ar.get(), dest.c_str()) == ARCHIVE_OK,
        "Cannot open deterministic module archive");
  for (const auto &[name, data] : modules) {
    using E = std::unique_ptr<archive_entry, decltype(&archive_entry_free)>;
    E e(archive_entry_new(), archive_entry_free);
    archive_entry_set_pathname(e.get(), name.c_str());
    archive_entry_set_size(e.get(), data.size());
    archive_entry_set_filetype(e.get(), AE_IFREG);
    archive_entry_set_perm(e.get(), 0444);
    archive_entry_set_mtime(e.get(), 315532800, 0);
    check(archive_write_header(ar.get(), e.get()) == ARCHIVE_OK &&
              archive_write_data(ar.get(), data.data(), data.size()) ==
                  (la_ssize_t)data.size(),
          "Failed writing signed module");
  }
  check(archive_write_close(ar.get()) == ARCHIVE_OK,
        "Incomplete module archive");
}
} // namespace
int main(int argc, char **argv) {
  try {
    check(argc == 5 || (argc == 6 && std::string_view(argv[5]) == "--offline"),
          "v5-pure-program-runtime COLD_RESOLVER_RETURN PIN CACHE_DIR NEW_OUT "
          "[--offline]");
    const auto proof = miner::program::pinned_json(
        object({{"path", argv[1]}, {"sha256", argv[2]}}), 48);
    check(proof["schema"] == "unllm.program-source-followthrough/1",
          "Wrong signed source handoff");
    const Path cache_path = fs::absolute(argv[3]), out = fs::absolute(argv[4]);
    check_corpus(cache_path);
    fs::create_directories(cache_path);
    QLockFile lock(
        QString::fromStdString((cache_path / "writer.lock").string()));
    check(lock.tryLock(), "Runtime cache in use");
    check(!fs::exists(out), "Existing runtime output");
    fs::create_directories(out);
    ft::Cache cache{cache_path, argc == 6, 128 * ft::mib, 512 * ft::mib};
    if (fs::is_regular_file(cache_path / "download-ledger.json")) {
      const auto ledger = load(cache_path / "download-ledger.json");
      check(ledger["schema"] == "unllm.program-source-download-budget/1" &&
                ledger["reserved_bytes"].isUInt64(),
            "Invalid signed package download budget");
      cache.previously_reserved = ledger["reserved_bytes"].asUInt64();
      check(cache.previously_reserved <= cache.download_limit,
            "Runtime download budget exhausted");
    }
    cache.headroom(0);
    fs::create_directory(cache_path / "objects");
    fs::create_directory(cache_path / "transfers");
    const auto screen = miner::program::pinned_json(proof["screen"], 96);
    std::map<std::string, J> rows;
    for (const auto &r : screen["packages"])
      if (ft::arch_row(r))
        rows[r["package"].asString()] = r;
    auto reports = array();
    for (const auto &pr : proof["projects"]) {
      const auto &s = pr["source"];
      if (!s.isObject())
        continue;
      const auto name = s["release"]["package"].asString();
      if (!name.starts_with("python-"))
        continue;
      std::map<std::string, std::string> modules;
      J packages = array(), manifest = object(), notice = array(),
        extras = array(), host = array(), conditional = array();
      std::vector<J> todo{s};
      std::set<std::string> seen;
      while (!todo.empty()) {
        auto pack = todo.back();
        todo.pop_back();
        const auto pkg = pack["release"]["package"].asString();
        if (!seen.insert(pkg).second)
          continue;
        check(seen.size() <= 10, "Pure runtime dependency bound");
        const auto file =
            miner::program::verify_pin(pack["binary"]["artifact"], 96);
        const auto key = miner::program::verify_pin(pack["keyring"], 8),
                   sig = miner::program::verify_pin(pack["signature"], 1);
        const auto checked =
            run({"/usr/bin/gpgv", "--homedir", cache_path, "--keyring", key,
                 "--status-fd", "1", sig, file},
                ft::bounded());
        check(checked.find("[GNUPG:] VALIDSIG " + pack["signer"].asString() +
                           " ") != checked.npos,
              "Package crossed signed release");
        auto sources = supplied(file, notice, extras);
        auto proofs = object();
        for (auto &[member, text] : sources) {
          const auto digest = sha(text);
          proofs[member] = digest;
          check(modules.emplace(member, std::move(text)).second,
                "Two distributions own the same module");
          manifest[member] = object({{"package", pkg}, {"sha256", digest}});
        }
        packages.append(object({{"package", pkg},
                                {"proof", pack},
                                {"modules", Json::UInt64(sources.size())}}));
        std::istringstream metadata(
            ft::package_member(file, ".PKGINFO", ft::mib));
        for (std::string line; std::getline(metadata, line);)
          if (line.starts_with("depend = ")) {
            auto dep = line.substr(9);
            const auto op = dep.find_first_of("<=>");
            if (op != dep.npos)
              dep = dep.substr(0, op);
            if (dep == "python") {
              host.append(dep);
              continue;
            }
            if (dep == "python-gmpy2" && pkg == "python-mpmath") {
              const std::string member = "mpmath/libmp/backend.py";
              const auto it = modules.find(member);
              check(it != modules.end() &&
                        it->second.find("BACKEND = 'python'") !=
                            std::string::npos &&
                        it->second.find(
                            "if 'MPMATH_NOGMPY' not in os.environ:") !=
                            std::string::npos &&
                        it->second.find("import gmpy2 as gmpy") !=
                            std::string::npos,
                    "Unknown accelerator fallback");
              constexpr auto fallback_backend = "mpmath.libmp.backend.BACKEND=python";
              conditional.append(
                  object({{"package", dep},
                          {"owner", pkg},
                          {"source_member", member},
                          {"sha256", sha(it->second)},
                          {"required_environment", "MPMATH_NOGMPY=1"},
                          {"required_backend", fallback_backend}}));
              continue;
            }
            check(dep.starts_with("python-") && rows.contains(dep),
                  "Unresolved external package dependency: " + dep);
            if (!seen.contains(dep))
              todo.push_back(
                  ft::resolve_package(cache, rows.at(dep), s["keyring"]));
          }
      }
      const auto dir = out / name;
      fs::create_directory(dir);
      const auto archive = dir / "signed-modules.zip";
      archive_modules(archive, modules);
      write(dir / "members.json", manifest);
      write(dir / "licenses.json", notice);
      write(dir / "excluded-data-files.json", extras);
      auto result = object({{"schema", "unllm.pure-program-capsule/1"},
                            {"program", name},
                            {"producer_source", s["archive"]["artifact"]},
                            {"modules", ft::pin(archive)},
                            {"manifest", ft::pin(dir / "members.json")},
                            {"packages", packages},
                            {"licenses", ft::pin(dir / "licenses.json")},
                            {"outside_module_profile",
                             ft::pin(dir / "excluded-data-files.json")},
                            {"host_dependencies", host},
                            {"scoped_accelerators", conditional},
                            {"candidate_executions", 0}});
      write(dir / "capsule.json", result);
      reports.append(ft::pin(dir / "capsule.json"));
    }
    write(out / "capsules.json", reports);
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
