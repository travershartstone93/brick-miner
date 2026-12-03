#include "bulk_discovery.hpp"
#include "family_batch.hpp"
#include <QSaveFile>
#include <QTemporaryDir>
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <fcntl.h>
#include <regex>
#include <sys/file.h>
#include <unistd.h>

namespace v5 {
namespace {
constexpr auto schema = "unllm.bulk-declaration-inventory/1";
constexpr unsigned page_headers = 16;
constexpr std::uint64_t mib = 1024 * 1024;
constexpr auto gpgv = "/usr/bin/gpgv";
constexpr auto prlimit = "/usr/bin/prlimit";
constexpr auto database_name = "bulk.sqlite";
constexpr auto sql_schema = R"sql(
  PRAGMA journal_mode=DELETE;
  PRAGMA synchronous=FULL;
  PRAGMA foreign_keys=ON;
  CREATE TABLE run (key TEXT PRIMARY KEY, value TEXT NOT NULL);
  CREATE TABLE source (ordinal INTEGER PRIMARY KEY, package TEXT UNIQUE NOT NULL, material TEXT NOT NULL);
  CREATE TABLE page (number INTEGER PRIMARY KEY, source INTEGER NOT NULL REFERENCES source, headers INTEGER NOT NULL);
  CREATE TABLE header (source INTEGER NOT NULL REFERENCES source, member TEXT NOT NULL, sha256 TEXT NOT NULL,
    disposition TEXT NOT NULL, details TEXT NOT NULL, page INTEGER REFERENCES page,
    PRIMARY KEY(source,member));
  CREATE TABLE dependency (path TEXT PRIMARY KEY, sha256 TEXT NOT NULL);
  CREATE TABLE declaration (id TEXT PRIMARY KEY, source INTEGER NOT NULL, member TEXT NOT NULL,
    line INTEGER NOT NULL, column_number INTEGER NOT NULL, candidate TEXT NOT NULL,
    entity TEXT NOT NULL, record TEXT NOT NULL, FOREIGN KEY(source,member) REFERENCES header);
  CREATE INDEX declaration_candidate ON declaration(candidate);
)sql";

class Lease {
  int fd;
public:
  explicit Lease(const Path &file) : fd(open(file.c_str(), O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_RDWR, 0600)) {
    check(fd >= 0, "Cannot open bulk discovery lease");
    if (flock(fd, LOCK_EX | LOCK_NB)) {
      close(fd);
      throw std::runtime_error("Bulk discovery queue is already leased");
    }
  }
  ~Lease() { close(fd); }
  Lease(const Lease &) = delete;
};

std::string get(Database &db, const std::string &key) {
  const auto row = db.query("SELECT value FROM run WHERE key=?", {key});
  check(row.size() == 1, "Missing bulk discovery checkpoint: " + key);
  return row[0][0];
}

void put(Database &db, const std::string &key, const std::string &value) {
  db.insert("INSERT INTO run VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value", {key,value});
}

Path regular_pin(const J &reference) {
  const Path path = reference["path"].asString();
  check(path.is_absolute() && fs::is_regular_file(path) && !fs::is_symlink(path) &&
        reference["sha256"].isString() && digest(path) == reference["sha256"].asString(),
        "Bulk discovery input pin differs: " + path.string());
  return path;
}

J read_pinned_json(const J &reference) {
  const auto path = regular_pin(reference);
  check(fs::file_size(path) <= 4 * mib, "Oversized discovery input: " + path.string());
  const auto content = bytes(path);
  check(sha(content) == reference["sha256"].asString(), "Discovery input changed while reading");
  return parse(content);
}

J reference(const Path &path, const std::string &pin) {
  return object({{"path",path.string()},{"sha256",pin}});
}

Path scanner() {
  return fs::canonical("/proc/self/exe").parent_path() / "brick-scan";
}

J tools() {
  auto result = object();
  for (const Path &path : {fs::canonical("/proc/self/exe"), scanner(), Path(gpgv), Path(prlimit)})
    result[path.filename().string()] = digest(path);
  return result;
}

bool public_header(const Path &member) {
  const auto suffix = member.extension();
  return suffix == ".h" || suffix == ".hpp" || suffix == ".hxx";
}

bool safe_member(const Path &member) {
  static const std::regex name("[A-Za-z0-9_.+-]+");
  return !member.empty() && !member.is_absolute() &&
      std::all_of(member.begin(),member.end(),[](const Path &part) {
        return part != "." && part != ".." && std::regex_match(part.string(),name);
      });
}

std::string archive_bytes(archive *reader, archive_entry *entry, std::uint64_t &total) {
  const auto size = archive_entry_size(entry);
  check(size >= 0 && size <= 8 * mib && total + size <= 64 * mib, "Bulk archive member exceeded extraction bounds");
  std::string data(size, '\0');
  std::size_t offset = 0;
  while (offset < data.size()) {
    const auto count = archive_read_data(reader,data.data()+offset,data.size()-offset);
    check(count > 0, "Truncated signed archive member");
    offset += count;
  }
  total += data.size();
  return data;
}

J archive_material(const J &source, const Path &destination = {}) {
  const auto path = regular_pin(source["archive"]);
  std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
  check(reader && archive_read_support_filter_zstd(reader.get()) == ARCHIVE_OK &&
        archive_read_support_format_tar(reader.get()) == ARCHIVE_OK &&
        archive_read_open_filename(reader.get(),path.c_str(),65536) == ARCHIVE_OK,
        "Cannot open pinned package: " + path.string());
  check(source["notice_members"].isArray(), "Missing package notice inventory");
  const auto names = strings(source["notice_members"]);
  const std::set<std::string> notices(names.begin(),names.end());
  std::map<std::string,std::string> pins;
  auto headers = object(), excluded = object(), notice_pins = object();
  std::uint64_t total = 0;
  unsigned archive_members = 0;
  std::string metadata;
  archive_entry *entry = nullptr;
  int result;
  while ((result = archive_read_next_header(reader.get(),&entry)) == ARCHIVE_OK) {
    check(++archive_members <= 20000, "Bulk archive entry bound exceeded");
    const std::string member = archive_entry_pathname(entry);
    const bool include = member.starts_with("usr/include/") && !member.ends_with('/');
    const bool support = member == "usr/lib/glib-2.0/include/glibconfig.h";
    const bool notice = notices.contains(member);
    if (!include && !support && !notice && member != ".PKGINFO")
      continue;
    check(safe_member(member), "Unsafe signed archive member: " + member);
    const bool header = include && public_header(member);
    const bool regular = archive_entry_filetype(entry) == AE_IFREG && !archive_entry_hardlink(entry);
    if (!regular) {
      check(!notice && member != ".PKGINFO", "Expected a regular signed metadata member");
      auto &target = header ? headers : excluded;
      check(!target.isMember(member), "Duplicate signed archive path: " + member);
      target[member] = object({{"sha256",""},{"reason","nonregular_archive_member"}});
      continue;
    }
    const auto data = archive_bytes(reader.get(),entry,total);
    const auto pin = sha(data);
    check(pins.emplace(member,pin).second, "Duplicate signed archive path: " + member);
    if (header)
      headers[member] = object({{"sha256",pin}});
    else if (include)
      excluded[member] = object({{"sha256",pin},{"reason","outside_signed_header_suffix_policy"}});
    if (notice)
      notice_pins[member] = pin;
    if (member == ".PKGINFO")
      metadata = data;
    if (!destination.empty() && (include || support)) {
      fs::create_directories((destination/member).parent_path());
      save(destination/member,data);
    }
  }
  check(result == ARCHIVE_EOF && headers.size() == source["public_header_count"].asUInt() &&
        notice_pins.size() == notices.size() && !metadata.empty(),
        "Signed archive member reconciliation failed: " + source["package"].asString());
  check(("\n" + metadata + "\n").find("\npkgname = " + source["package"].asString() + "\n") != std::string::npos &&
        ("\n" + metadata + "\n").find("\npkgver = " + source["version"].asString() + "\n") != std::string::npos,
        "Signed package metadata differs: " + source["package"].asString());
  return object({{"headers",headers},{"outside_header_policy",excluded},{"notices",notice_pins},
      {"metadata_sha256",sha(metadata)},{"archive_bytes",Json::UInt64(fs::file_size(path))},
      {"headers_and_metadata_bytes",Json::UInt64(total)},{"archive_members",archive_members}});
}

Strings limit_command(const J &limits) {
  return {prlimit,"--as=" + std::to_string(limits["memory_mib_per_worker"].asUInt64()*mib),
      "--cpu=" + limits["cpu_seconds_per_process"].asString(),"--core=0","--"};
}

J admit_source(const J &source, const Path &keyring, const J &limits) {
  const auto archive = regular_pin(source["archive"]), signature = regular_pin(source["signature"]);
  const auto signer = source["signer"].asString();
  check(std::regex_match(signer,std::regex("[0-9A-F]{40}")) &&
        source["licenses"].isArray() && !source["licenses"].empty(),"Missing signed package source metadata");
  auto command = limit_command(limits);
  append(command,{gpgv,"--homedir",keyring.parent_path(), "--keyring",keyring,
      "--status-fd","1",signature,archive});
  const auto status = run(command,{.wall_ms=12000,.max_output_bytes=65536,.own_process_group=true});
  check(status.find("[GNUPG:] VALIDSIG " + signer + " ") != std::string::npos,
        "Signed package signer differs: " + source["package"].asString());
  return archive_material(source);
}

J catalog_callables(const J &catalog, J &calls) {
  const auto base = Path(catalog["path"].asString());
  const auto manifest = read_pinned_json(reference(base/"manifest.json",catalog["sha256"].asString()));
  const auto &files = manifest["files"];
  constexpr auto member = "bundle/providers/contracts.json";
  const auto providers = read_pinned_json(reference(base/member,files[member].asString()))["providers"];
  check(providers.isArray(), "Missing comparison catalog callable registry");
  for (const auto &row : providers) {
    const auto name = row["call"].asString();
    if (!name.empty())
      calls[name].append(object({{"catalog_sha256",catalog["sha256"]},{"binding",row["id"]},{"provider",row["brick"]}}));
  }
  return object({{"catalog",catalog},{"callable_registry_sha256",files[member]},{"raw_rows",providers.size()}});
}

J request(const Path &parent, const std::string &parent_pin, const Path &comparison,
          const std::string &comparison_pin, const Path &batch, const std::string &pin) {
  const auto batch_ref = reference(batch,pin);
  const auto proposal = read_pinned_json(batch_ref);
  const auto approval = family_launch_registry()["approvals"][pin];
  check(proposal["schema"] == "unllm.evaluator-bounded-corpus-batch/1" &&
        approval["kind"] == "scored-corpus-batch", "Missing bulk discovery batch authority");
  const auto decision_ref = reference(batch.parent_path()/"launch-decision.txt",approval["decision_sha256"].asString());
  const auto decision = read_pinned_json(decision_ref);
  check(decision["kind"] == approval["kind"] && decision["decision"] == "approved" &&
        decision["proposal"] == batch_ref, "Bulk discovery crossed the approved batch decision");
  const auto predecessor = reference(parent,parent_pin), successor = reference(comparison,comparison_pin);
  check(proposal["qualification_baseline"] == predecessor &&
        proposal["comparison_catalogs"] == array({successor}), "Bulk discovery comparison pins differ");
  const auto &limits = proposal["limits"];
  check(limits["network_bytes"] == 0 && limits["worker_processes_max"].asUInt() >= 1 &&
        limits["worker_processes_max"].asUInt() <= 2 && limits["wall_seconds"].asUInt() > 0 &&
        limits["wall_seconds"].asUInt() <= 43200 && limits["memory_mib_per_worker"].asUInt() > 0 &&
        limits["memory_mib_per_worker"].asUInt() <= 1024 && limits["cpu_seconds_per_process"].asUInt() > 0 &&
        limits["cpu_seconds_per_process"].asUInt() <= 30 && limits["scratch_mib_total"].asUInt() > 0 &&
        limits["scratch_mib_total"].asUInt() <= 8192 && limits["retain_free_mib"].asUInt() >= 8192,
        "Unsupported bulk discovery resource bounds");
  const auto summary_file = batch.parent_path()/"inventory-summary.json";
  const auto summary_content = bytes(summary_file);
  const auto summary = parse(summary_content);
  check(summary["source_manifest"] == batch_ref && proposal["sources"].isArray() &&
        !proposal["sources"].empty() && proposal["sources"].size() <= 64 &&
        proposal["sources"].size() == summary["packages"].asUInt(),
        "Public inventory summary differs from the authorized sources");
  auto catalogs = array(), calls = object();
  catalogs.append(catalog_callables(predecessor,calls));
  catalogs.append(catalog_callables(successor,calls));
  return object({{"schema",schema},{"batch",batch_ref},{"decision",decision_ref},
      {"keyring",proposal["source_keyring"]},{"catalogs",catalogs},{"catalog_calls",calls},
      {"sources",proposal["sources"]},{"limits",limits},{"tools",tools()},{"headers_per_page",page_headers},
      {"public_summary",reference(summary_file,sha(summary_content))},{"summary",summary}});
}

void check_space(const Path &work, const J &limits) {
  check_queue_space(work,object({{"disk_mib_per_run",limits["scratch_mib_total"]},
      {"reserve_mib",limits["retain_free_mib"]}}));
}

void initialize(const Path &work, const J &plan) {
  const auto &limits = plan["limits"];
  check_space(work,limits);
  const auto ring = regular_pin(plan["keyring"]);
  Database db(work/database_name);
  db.script(sql_schema);
  db.script("BEGIN IMMEDIATE");
  put(db,"request",dump(plan,false));
  put(db,"started",std::to_string(std::time(nullptr)));
  unsigned ordinal = 0, count = 0;
  std::uint64_t bytes = 0;
  for (const auto &source : plan["sources"]) {
    auto material = admit_source(source,ring,limits);
    bytes += material["archive_bytes"].asUInt64();
    count += material["headers"].size();
    const auto &headers = material["headers"];
    const auto key = std::to_string(ordinal++);
    db.insert("INSERT INTO source VALUES(?,?,?)", {key,source["package"].asString(),dump(material,false)});
    for (const auto &member : headers.getMemberNames()) {
      const auto &header = headers[member];
      db.insert("INSERT INTO header VALUES(?,?,?,?,?,NULL)",
          {key,member,header["sha256"].asString(),header.get("reason","pending").asString(),"{}"});
    }
  }
  check(count == plan["summary"]["public_headers"].asUInt() &&
        bytes == plan["summary"]["archive_bytes"].asUInt64(),"Signed corpus totals differ");
  db.script("COMMIT");
}

Strings umbrella_headers(const std::string &member) {
  if (member.starts_with("usr/include/glib-2.0/glib/")) return {"glib.h"};
  if (member.starts_with("usr/include/glib-2.0/gobject/")) return {"glib-object.h"};
  if (member.starts_with("usr/include/glib-2.0/gio/") ||
      member.starts_with("usr/include/gio-unix-2.0/gio/")) return {"gio/gio.h"};
  if (member.starts_with("usr/include/glib-2.0/girepository/")) return {"girepository/girepository.h"};
  if (member.starts_with("usr/include/fribidi/fribidi-")) return {"fribidi.h"};
  if (member.starts_with("usr/include/harfbuzz/hb-aat-")) return {"hb-aat.h"};
  if (member.starts_with("usr/include/harfbuzz/hb-gobject-")) return {"hb-gobject.h"};
  if (member.starts_with("usr/include/harfbuzz/hb-ot-")) return {"hb-ot.h"};
  if (member.starts_with("usr/include/harfbuzz/hb-subset-")) return {"hb-subset.h"};
  if (member.starts_with("usr/include/harfbuzz/hb-")) return {"hb.h"};
  if (member.starts_with("usr/include/freetype2/freetype/")) return {"ft2build.h","freetype/freetype.h"};
  if (member == "usr/include/pixman-1/pixman-version.h") return {"pixman.h"};
  if (member.ends_with("/jpeglib.h") || member.ends_with("/jpegint.h")) return {"stddef.h","stdio.h"};
  return {};
}

std::string include_line(const std::string &name) { return "#include <" + name + ">\n"; }

struct Scan {
  J details = object({{"attempts",array()}});
  J declarations = array(), dependencies = array();
  std::string disposition = "unparsed_header";
};

struct CompilerScan {
  J report, attempt;
};

CompilerScan scan_context(const Path &scratch, const std::string &text, bool cpp,
                          const J &limits, std::time_t deadline) {
  const auto source_root = scratch/"source", include_root = source_root/"usr/include";
  const auto seconds = deadline - std::time(nullptr);
  check(seconds > 0,"Bulk discovery deadline reached mid-page");
  const auto unit = source_root/(cpp ? ".bulk.cpp" : ".bulk.c");
  save(unit,text);
  Strings args{cpp ? "/usr/bin/clang++" : "/usr/bin/clang",
      cpp ? "-std=c++20" : "-std=c17", "-fPIC", "-fsyntax-only", "-ferror-limit=4",
      "-I", include_root, "-I", source_root/"usr/lib/glib-2.0/include"};
  // Use conventional public include roots. Arbitrary subdirectories can shadow system
  // headers (for example, unistring/stdint.h forwards to the real standard header).
  for (const auto *dir : {"cairo","freetype2","fribidi","gio-unix-2.0","glib-2.0",
      "harfbuzz","Imath","libxml2","pixman-1"})
    if (fs::is_directory(include_root/dir))
      append(args,{"-I",include_root/dir});
  // The dependency projection retains the actual system headers Clang opened.
  for (const auto *dir : {"/usr/include/freetype2","/usr/include/harfbuzz","/usr/include/glib-2.0",
      "/usr/lib/glib-2.0/include","/usr/include/libxml2","/usr/include/fribidi","/usr/include/pixman-1"})
    append(args,{"-I",dir});
  args.emplace_back(unit.string());
  write(scratch/"compile_commands.json",array({object({{"directory",scratch.string()},
    {"file",unit.string()},{"arguments",string_array(args)}})}));
  auto command = limit_command(limits);
  append(command,{scanner(),"--bulk-public-declarations",scratch,unit,source_root});
  const auto result = execute(command,{.environment={{"LC_ALL","C"},{"CPATH",""},
       {"C_INCLUDE_PATH",""},{"CPLUS_INCLUDE_PATH",""},{"OBJC_INCLUDE_PATH",""}},
       .wall_ms=static_cast<int>(std::min<std::time_t>(34,seconds)*1000),
       .max_output_bytes=32*mib,.own_process_group=true});
  auto attempt = object({{"language",cpp ? "c++20" : "c17"},{"status",result.status},
      {"timeout",result.timed_out},{"output_limit",result.output_exhausted}});
  if (result.status == 0 && !result.timed_out && !result.output_exhausted)
    return {parse(result.out), attempt};
  attempt["diagnostic"] = replace(result.err,scratch.string()+"/","<scratch>/").substr(0,2500);
  return {J{}, attempt};
}

using ContextCache = std::map<std::pair<bool,std::string>,CompilerScan>;

Scan scan_header(const Path &scratch, const std::string &pkg, const std::string &member,
                 const J &limits, std::time_t deadline, ContextCache &cache) {
  Scan scan;
  const auto context = umbrella_headers(member);
  std::string prelude;
  for (const auto &header : context)
    prelude += include_line(header);
  const bool cpp_first = Path(member).extension() != ".h" || pkg == "icu" ||
      pkg == "fmt" || pkg == "imath" || pkg == "double-conversion";
  for (bool cpp : {cpp_first,!cpp_first}) {
    for (bool direct : {false,true}) {
      if (!direct && prelude.empty()) continue;
      CompilerScan once;
      const CompilerScan *compiled = nullptr;
      if (direct) {
        once = scan_context(scratch,prelude + include_line(member.substr(std::string("usr/include/").size())),
                            cpp,limits,deadline);
        compiled = &once;
      } else {
        const auto key = std::make_pair(cpp,prelude);
        auto cached = cache.find(key);
        if (cached == cache.end())
          cached = cache.emplace(key,scan_context(scratch,prelude,cpp,limits,deadline)).first;
        compiled = &cached->second;
      }
      auto attempt = compiled->attempt;
      attempt["preincludes"] = string_array(context);
      attempt["direct_include"] = direct;
      const auto &data = compiled->report;
      const auto entered = strings(data["entered"]);
      const bool found = std::find(entered.begin(),entered.end(),member) != entered.end();
      attempt["entered"] = found;
      scan.details["attempts"].append(attempt);
      if (!found)
        continue;
      scan.disposition = "parsed_no_declarations";
      scan.dependencies = data["dependencies"];
      for (const auto &row : data["declarations"])
        if (row["member"] == member)
          scan.declarations.append(row);
      if (!scan.declarations.empty())
        scan.disposition = "parsed_declarations";
      return scan;
    }
  }
  return scan;
}

void save_scan(Database &db, const J &source, const Strings &header, const std::string &page,
               const Scan &scan, std::map<std::string,std::string> &dependencies) {
  const auto &member = header[0];
  const auto &pin = header[1];
  auto details = scan.details;
  details["declarations"] = scan.declarations.size();
  db.insert("UPDATE header SET disposition=?,details=?,page=? WHERE source=? AND member=? AND disposition='pending'",
      {scan.disposition,dump(details,false),page,header[2],member});
  for (const auto &dependency : scan.dependencies) {
    const Path path = dependency.asString();
    check(path.is_absolute() && fs::is_regular_file(path),"Unpinnable transitive header: " + path.string());
    if (!dependencies.contains(path.string())) {
      const auto dependency_pin = digest(path);
      db.insert("INSERT INTO dependency VALUES(?,?)",{path,dependency_pin});
      dependencies.emplace(path,dependency_pin);
    }
  }
  for (auto row : scan.declarations) {
    row["package"] = source["package"];
    row["version"] = source["version"];
    row["archive_sha256"] = source["archive"]["sha256"];
    row["header_sha256"] = pin;
    const auto stable = object({{"archive_sha256",row["archive_sha256"]},{"member",member},
        {"line",row["line"]},{"column",row["column"]},{"symbol",row["symbol"]},
        {"kind",row["kind"]},{"signature",row["signature"]}});
    const auto id = compact_hash(stable);
    std::string candidate, entity;
    if (row.isMember("canonical_signature")) {
      auto key = object({{"archive_sha256",row["archive_sha256"]},{"symbol",row["symbol"]},
          {"owner",row["owner"]},{"language_linkage",row["language_linkage"]}});
      if (!row["external_linkage"].asBool())
        key["member"] = member;
      entity = compact_hash(key);
      key["canonical_signature"] = row["canonical_signature"];
      candidate = compact_hash(key);
    }
    db.insert("INSERT INTO declaration VALUES(?,?,?,?,?,?,?,?)",
        {id,header[2],member,row["line"].asString(),row["column"].asString(),candidate,entity,dump(row,false)});
  }
}

void publish(const Path &path, const std::string &text) {
  check(!fs::is_symlink(path), "Unsafe bulk discovery output path");
  QSaveFile file(QString::fromStdString(path.string()));
  check(file.open(QIODevice::WriteOnly) && file.write(text.data(),text.size()) == qint64(text.size())
        && file.commit(), "Cannot publish bulk discovery output: " + path.string());
}

J counts(Database &db, const std::string &table) {
  auto result = object();
  for (const auto &row : db.query("SELECT disposition,count(*) FROM " + table + " GROUP BY disposition ORDER BY disposition"))
    result[row[0]] = Json::UInt64(std::stoull(row[1]));
  return result;
}

J snapshot(Database &db) {
  const auto row = db.query("SELECT (SELECT count(*) FROM source), (SELECT count(*) FROM header),"
      "(SELECT count(*) FROM page),(SELECT count(*) FROM declaration),"
      "(SELECT count(DISTINCT candidate) FROM declaration WHERE candidate!='')")[0];
  return object({{"packages_admitted",Json::UInt64(std::stoull(row[0]))},
      {"signed_headers",Json::UInt64(std::stoull(row[1]))},{"pages_committed",Json::UInt64(std::stoull(row[2]))},
      {"declaration_sites",Json::UInt64(std::stoull(row[3]))},{"candidate_identities",Json::UInt64(std::stoull(row[4]))},
      {"header_dispositions",counts(db,"header")},{"candidate_attempts",0},{"qualified",0},{"staged",0},
      {"corpus_growth_credit",0},{"model_calls",0}});
}

std::string disposition(const J &row, bool ambiguous, bool overlap) {
  if (!row.isMember("canonical_signature")) return "non_callable_declaration";
  if (ambiguous) return "ambiguous_callable_identity";
  if (overlap) return "comparison_callable_name_review";
  if (row["template"].asBool()) return "template_requires_binding";
  if (!row["external_linkage"].asBool()) return "inline_or_internal_linkage_review";
  if (row["variadic"].asBool()) return "variadic_requires_profile";
  if (row["language_linkage"] == "C++" || !row["owner"].asString().empty()) return "cpp_abi_or_receiver_review";
  return "pending_eligibility";
}

void finish(Database &db, const Path &work, const J &plan) {
  const auto rows = db.query("SELECT id,candidate,entity,record FROM declaration ORDER BY source,member,line,column_number,id");
  std::map<std::string,std::set<std::string>> c_entities;
  for (const auto &item : rows)
    if (!item[1].empty() && parse(item[3])["language_linkage"] == "C")
      c_entities[item[2]].insert(item[1]);
  std::map<std::string,std::string> represented_by;
  auto site_counts = object(), candidate_counts = object(), package_counts = object();
  const auto add = [](J &counter, const std::string &key) {
    counter[key] = Json::UInt64(counter.get(key,0).asUInt64()+1);
  };
  std::string declarations, headers;
  for (const auto &item : rows) {
    auto row = parse(item[3]);
    const auto &pkg = row["package"].asString();
    row["site_id"] = item[0];
    const auto &matches = plan["catalog_calls"][row["symbol"].asString()];
    const auto classification = disposition(row,!item[1].empty() && c_entities[item[2]].size()>1,!matches.isNull());
    row["disposition"] = classification;
    if (!item[1].empty()) {
      row["candidate_id"] = item[1];
      row["entity_id"] = item[2];
      row["candidate_disposition"] = classification;
      const auto [first,inserted] = represented_by.emplace(item[1],item[0]);
      if (!inserted) {
        row["disposition"] = "duplicate_declaration_site";
        row["represented_by"] = first->second;
      } else {
        add(candidate_counts,classification);
        add(package_counts[pkg]["candidate_dispositions"],classification);
      }
      if (!matches.isNull()) row["comparison_callable_name_matches"] = matches;
    }
    add(site_counts,row["disposition"].asString());
    add(package_counts[pkg]["site_dispositions"],row["disposition"].asString());
    declarations += dump(row,false);
    if (!declarations.ends_with('\n')) declarations += '\n';
    check(declarations.size() <= 128*mib, "Bulk declaration inventory exceeded its serialization bound");
  }
  for (const auto &item : db.query("SELECT package,member,sha256,disposition,details,coalesce(page,0)"
                                  " FROM header JOIN source ON ordinal=source ORDER BY ordinal,member")) {
    add(package_counts[item[0]]["header_dispositions"],item[3]);
    headers += dump(object({{"package",item[0]},{"member",item[1]},{"sha256",item[2]},
        {"disposition",item[3]},{"details",parse(item[4])},{"page",Json::UInt64(std::stoull(item[5]))}}),false);
    if (!headers.ends_with('\n')) headers += '\n';
  }
  auto sources = array(), dependencies = object();
  for (const auto &item : db.query("SELECT ordinal,package,material FROM source ORDER BY ordinal")) {
    auto material = parse(item[2]);
    material.removeMember("headers"); // Complete header pins are in headers.jsonl.
    sources.append(object({{"source",plan["sources"][static_cast<Json::ArrayIndex>(std::stoul(item[0]))]},
        {"signed_material",material},{"counts",package_counts[item[1]]}}));
  }
  for (const auto &item : db.query("SELECT path,sha256 FROM dependency ORDER BY path"))
    dependencies[item[0]] = item[1];
  auto environment = plan;
  environment.removeMember("catalog_calls");
  environment.removeMember("sources");
  const auto manifest = object({{"schema",schema},{"state","complete"},{"scope","signed declaration discovery only"},
      {"inputs",environment},{"stage_counts",snapshot(db)},{"site_dispositions",site_counts},
      {"candidate_dispositions",candidate_counts},{"sources",sources},{"transitive_headers",dependencies},
      {"outputs",object({{"declarations.jsonl",sha(declarations)},{"headers.jsonl",sha(headers)}})}});
  publish(work/"declarations.jsonl",declarations);
  publish(work/"headers.jsonl",headers);
  publish(work/"bulk-inventory.json",dump(manifest));
}

std::map<std::string,std::string> verify_dependencies(Database &db) {
  std::map<std::string,std::string> dependencies;
  for (const auto &row : db.query("SELECT path,sha256 FROM dependency ORDER BY path")) {
    check(fs::is_regular_file(row[0]) && digest(row[0]) == row[1],
          "Transitive compiler header changed since discovery: " + row[0]);
    dependencies.emplace(row[0],row[1]);
  }
  return dependencies;
}
} // namespace

Path reserve_bulk_discovery(const Path &parent, const std::string &parent_pin,
                            const Path &comparison, const std::string &comparison_pin,
                            const Path &batch, const std::string &pin) {
  const auto plan = request(parent,parent_pin,comparison,comparison_pin,batch,pin);
  const auto work = runs/("v5-bulk-discovery-" + pin);
  check_corpus(work);
  Lease lock(runs/(".v5-bulk-discovery-" + pin + ".lock"));
  if (!fs::exists(work)) {
    QTemporaryDir temp(QString::fromStdString((runs/"v5-bulk-admission-XXXXXX").string()));
    check(temp.isValid(), "Cannot reserve bulk admission workspace");
    const Path partial = temp.path().toStdString();
    initialize(partial,plan);
    fs::rename(partial,work);
    temp.setAutoRemove(false);
    const int dir = open(runs.c_str(),O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    check(dir >= 0,"Cannot open bulk reservation directory");
    const int synced = fsync(dir);
    close(dir);
    check(synced == 0,"Cannot sync bulk reservation directory");
  }
  check(!fs::is_symlink(work) && is_bulk_discovery(work),"Unsafe bulk discovery reservation");
  Database db(work/database_name,true);
  check(get(db,"request") == dump(plan,false),
        "Bulk discovery reservation belongs to different pinned inputs or tools");
  return work;
}

bool is_bulk_discovery(const Path &work) {
  const auto db = work/database_name;
  return fs::is_regular_file(db) && !fs::is_symlink(db);
}

J bulk_discovery_status(const Path &work) {
  check_corpus(work);
  Database db(work/database_name,true);
  db.script("PRAGMA busy_timeout=5000");
  auto status = snapshot(db);
  const auto manifest_path = work/"bulk-inventory.json";
  const bool sealed = fs::is_regular_file(manifest_path);
  status["state"] = sealed ? "complete" : fs::exists(work/"cancelled") ? "cancelled" : "pending";
  if (sealed) {
    const auto manifest = load(manifest_path);
    check(manifest["schema"] == schema && dump(manifest["stage_counts"],false) == dump(snapshot(db),false) &&
          manifest["outputs"]["headers.jsonl"] == digest(work/"headers.jsonl") &&
          manifest["outputs"]["declarations.jsonl"] == digest(work/"declarations.jsonl"),
          "Bulk discovery output pin differs");
    status["inventory"] = reference(manifest_path,digest(manifest_path));
  }
  return status;
}

void cancel_bulk_discovery(const Path &work) {
  check_corpus(work);
  // Atomic cancel marker lets an active worker finish its current page and stop before dispatching the next.
  publish(work/"cancelled","cancelled\n");
}

void advance_bulk_discovery(const Path &work, unsigned pages, bool resume) {
  check_corpus(work);
  Lease lock(work/".worker.lock");
  Database db(work/database_name);
  db.script("PRAGMA synchronous=FULL; PRAGMA foreign_keys=ON; PRAGMA busy_timeout=5000");
  const auto plan = parse(get(db,"request"));
  const auto &left = plan["catalogs"][0]["catalog"], &right = plan["catalogs"][1]["catalog"];
  const auto &batch = plan["batch"];
  check(dump(request(left["path"].asString(),left["sha256"].asString(),right["path"].asString(),
                right["sha256"].asString(),batch["path"].asString(),batch["sha256"].asString()),false) ==
        get(db,"request"),
        "Bulk discovery reservation inputs or tools changed");
  if (fs::exists(work/"bulk-inventory.json")) {
    (void)bulk_discovery_status(work);
    return;
  }
  if (resume) fs::remove(work/"cancelled");
  if (fs::exists(work/"cancelled")) return;
  for (const auto &entry : fs::directory_iterator(work))
    if (entry.path().filename().string().starts_with("scratch-") && entry.is_directory() && !entry.is_symlink())
      fs::remove_all(entry.path());
  auto dependencies = verify_dependencies(db);
  const auto &limits = plan["limits"];
  const auto deadline = std::stoll(get(db,"started")) + limits["wall_seconds"].asUInt();
  auto remaining = db.query("SELECT DISTINCT source FROM header WHERE disposition='pending' ORDER BY source");
  for (const auto &key : remaining) {
    if (!pages || fs::exists(work/"cancelled")) break;
    check(std::time(nullptr) < deadline,"Bulk discovery deadline reached before dispatch");
    check_space(work,limits);
    const auto index = static_cast<Json::ArrayIndex>(std::stoul(key[0]));
    const auto &source = plan["sources"][index];
    QTemporaryDir temp(QString::fromStdString((work/"scratch-XXXXXX").string()));
    check(temp.isValid(),"Cannot prepare bulk header workspace");
    const Path scratch = temp.path().toStdString();
    const auto material = archive_material(source,scratch/"source");
    check(dump(material,false) == db.query("SELECT material FROM source WHERE ordinal=?",key)[0][0],
          "Signed input no longer matches its admitted header inventory");
    ContextCache cache;
    while (pages && !fs::exists(work/"cancelled")) {
      const auto headers = db.query("SELECT member,sha256,source FROM header WHERE source=? AND disposition='pending'"
                                    " ORDER BY member LIMIT ?",{key[0],std::to_string(page_headers)});
      if (headers.empty()) break;
      check(std::time(nullptr) < deadline,"Bulk discovery deadline reached before page");
      check_space(work,limits);
      const auto page = db.query("SELECT coalesce(max(number),0)+1 FROM page")[0][0];
      std::vector<Scan> scans;
      for (const auto &header : headers)
        scans.push_back(scan_header(scratch,source["package"].asString(),header[0],limits,deadline,cache));
      db.script("BEGIN IMMEDIATE");
      db.insert("INSERT INTO page VALUES(?,?,?)",{page,key[0],std::to_string(headers.size())});
      for (std::size_t i = 0; i < headers.size(); ++i)
        save_scan(db,source,headers[i],page,scans[i],dependencies);
      db.script("COMMIT");
      --pages;
    }
  }
  if (db.query("SELECT 1 FROM header WHERE disposition='pending' LIMIT 1").empty())
    finish(db,work,plan);
}
} // namespace v5
