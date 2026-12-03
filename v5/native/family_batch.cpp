#include "family_batch.hpp"
#include "digest_qualification.hpp"
#include "frame_qualification.hpp"
#include "png_qualification.hpp"
#include "bulk_qualification.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QTemporaryDir>
#include <algorithm>
#include <chrono>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr auto approved_parent = "1822836cbc91f88f4be6f49895747f59e5f65aab900d8fad09689b545b6038ff";
constexpr auto approval_pin = "5f0f1326f6ab7398abad78c34c2c3a22fd5fcf2cdd08f1a7d5979fb4f15b104c";
constexpr auto scope_pin = "af748ae3d1102cdd8f81b740c1c0cb73332013be780d27c9a1391667e5db47b2";
constexpr auto registry_pin = "de1a3717403fedb0a77e5943d907ed4895ff9edce87b84fde636b91b3d39f5bd";
constexpr auto detached_pin = "945e92213e9236a6e68c0b76cbd1439024dbf46941f51abd11e459e4aa12a962";
constexpr auto preparation_pin = "65791446c5eb038e291cfffaba5527111887910536b04209b4762d7286be90be";
constexpr auto keyring = "/etc/pacman.d/gnupg/pubring.kbx";
constexpr auto gcc_notice = "usr/share/licenses/gcc15/RUNTIME.LIBRARY.EXCEPTION";
constexpr auto gcc_notice_target = "/usr/share/licenses/gcc-libs/RUNTIME.LIBRARY.EXCEPTION";
constexpr auto gcc_notice_dependency = "/usr/share/licenses/gcc15-libs/RUNTIME.LIBRARY.EXCEPTION";
constexpr auto gcc_notice_pin = "9d6b43ce4d8de0c878bf16b54d8e7a10d9bd42b75178153e3af6a815bdc90f74";
constexpr auto gcc_libraries = "/var/cache/pacman/pkg/gcc15-libs-15.3.0+r0.g4db0e8df15be-2-x86_64.pkg.tar.zst";
constexpr auto gcc_libraries_pin = "2cb1d67809b9089ddc812ead5458904fc67ea44108562e0cbb6576069631cc16";
constexpr auto gcc_libraries_sig = "831d8fb259fb9d6fcb843c8978c7c58f10b91c55a2cf91cd82f6ec4010892e49";
constexpr auto cxx_include = "usr/lib/gcc/x86_64-pc-linux-gnu/15.3.0/include/c++/";
Path family_public() { return volume / "unllm/experiments/v5-first-family-batch-TyJVs2G6/public"; }

J sqlite_control_authority(const Path &direction) {
  const auto expected = volume / "unllm/experiments/v5-semantic-selection-o2fzr5ok/public/sqlite-profile-direction.txt";
  constexpr auto pin = "5823199b177f080ab088577b057fbfc4a00a1822b7a86746e4429ec2ee9ac18e";
  check(direction == expected && fs::is_regular_file(direction) && !fs::is_symlink(direction) &&
        digest(direction) == pin,"SQLite prepared control authority differs");
  return object({{"direction",direction.string()},{"sha256",pin},{"scope","prepared-development-control-only"}});
}

struct Package {
  const char *id, *version, *archive, *hash, *signature, *signer, *license;
  Strings headers, runtime, notices;
};

const std::vector<Package> packages{
    {"libstdcxx", "15.3.0+r0.g4db0e8df15be-2",
     "/var/cache/pacman/pkg/gcc15-15.3.0+r0.g4db0e8df15be-2-x86_64.pkg.tar.zst",
     "827ea95be9ef8be6b6f866723a3bff495b6733ab750bed1710b8a7bc18cf8565",
     "a718ea122cf2259ad81632eda8ae86abdb34e753872d8ea083b6e9698cc5d387",
     "04CF0CD6F6EE93AE1896F58407D06351CA5B31BE",
     "GPL-3.0-or-later WITH GCC-exception-3.1 and file-level notices",
     {std::string(cxx_include) + "algorithm", std::string(cxx_include) + "bits/stl_algo.h"}, {},
     {gcc_notice}},
    {"qtcore", "6.12.0-5.1", "/var/cache/pacman/pkg/qt6-base-6.12.0-5.1-x86_64_v3.pkg.tar.zst",
     "a71be33abc20d7602a7fdddf30a4aa158e1df3b34c7daae5ad2fcbe21e1da2a4",
     "b006b7e8ef06a65d3cca4cd881360fc6cb320ad6908dc14ffd4c1a3ea2b51e3a",
     "882DCFE48E2051D48E2562ABF3B607488DB35A47", "QtCore local dynamic linking, LGPL-3.0-only option",
     {"usr/include/qt6/QtCore/qbytearray.h","usr/include/qt6/QtCore/qdatetime.h","usr/include/qt6/QtCore/qstring.h"},
     {"usr/lib/libQt6Core.so.6.12.0"}, {"usr/share/licenses/qt6-base/LGPL-3.0-only.txt",
        "usr/share/licenses/qt6-base/GPL-3.0-only.txt","usr/share/licenses/qt6-base/Qt-GPL-exception-1.0.txt"}},
    {"sqlite", "3.53.3-1", "/var/cache/pacman/pkg/sqlite-3.53.3-1-x86_64.pkg.tar.zst",
     "455409b65f8f1a549694b52572c77a33e74e74f426c43daffefe506287e302d1",
     "fe5e54e3aeae9c9bf7e07f8eb1ac6995ebe90dc585c9bbfb26315575ccfc4877",
     "ADC8A1FCC15E01D45310419E94657AB20F2A092B", "LicenseRef-Sqlite (packaged public-domain notice)",
     {"usr/include/sqlite3.h"}, {"usr/lib/libsqlite3.so.3.53.3"}, {"usr/share/licenses/sqlite/license.txt"}}};

J approved_packages() {
  auto result = array();
  for (const auto &p : packages)
    result.append(object({{"id",p.id},{"version",p.version},{"archive",p.archive},
        {"sha256",p.hash},{"signature_sha256",p.signature},{"signer",p.signer},
        {"license",p.license},{"headers",string_array(p.headers)},{"runtime",string_array(p.runtime)},
        {"notices",string_array(p.notices)}}));
  return result;
}

J live_tools() {
  auto result = object();
  for (const Path &p : {Path(keyring), Path("/usr/bin/gpgv"), Path("/usr/bin/readelf"),
          Path("/usr/bin/bsdtar"), Path("/usr/bin/taskset"), Path("/usr/bin/prlimit"),
          Path("/usr/lib/ld-linux-x86-64.so.2"), Path("/usr/lib/libc.so.6"), Path("/usr/lib/libm.so.6"),
          Path(gcc_notice_dependency), Path(gcc_libraries), Path(std::string(gcc_libraries) + ".sig"),
          Path("/usr/bin/pkgconf"), Path("/usr/lib/libstdc++.so.6"), Path("/usr/lib/libgcc_s.so.1"),
          Path("/usr/include/sqlite3.h"), Path("/usr/lib/libsqlite3.so.0"),
          Path("/usr/lib/libQt6Core.so.6.12.0")})
    result[p.string()] = digest(p);
  return result;
}

void approved_header(const Path &parent, const std::string &pin, const Path &approval) {
  check(pin == approved_parent && digest(parent / "manifest.json") == pin &&
        approval == family_public() / "approval.txt" && digest(approval) == approval_pin &&
        digest(family_public() / "scope.txt") == scope_pin &&
        digest(family_public() / "BEFORE-SCORING.txt") == preparation_pin &&
        digest(v5_root() / "sources.json") == registry_pin,
        "Family batch approval, registry or baseline differs");
}
J read_frozen(const Path &parent, const std::string &pin, const Path &file, const std::string &hash) {
  check_corpus(file);
  check(fs::is_regular_file(file) && !fs::is_symlink(file) && fs::file_size(file) <= 1024*1024 &&
        digest(file) == hash, "Family freeze pin differs");
  const auto frozen = load(file);
  if (frozen.isMember("sqlite_lifecycle_control"))
    check(frozen["sqlite_lifecycle_control"] ==
          sqlite_control_authority(frozen["sqlite_lifecycle_control"]["direction"].asString()),
          "SQLite prepared control authority changed");
  approved_header(parent,pin, frozen["approval"].asString());
  check(frozen["schema"] == family_batch_schema && frozen["scope_sha256"] == scope_pin &&
        frozen["approval_sha256"] == approval_pin && frozen["parent"] == parent.string() &&
        frozen["parent_sha256"] == pin && frozen["packages"] == approved_packages() &&
        frozen["environment"] == environment_pins() && frozen["extra_tools"] == live_tools() &&
        frozen["worker_revision"].isString() &&
        frozen["time_budget_seconds"] == 3600 && frozen["initial_family_seconds"] == 1200 &&
        frozen["reference_policy"] == "bounded-typed-observation/2" &&
        frozen["preparation_ledger_sha256"] == digest(v5_root() / "FAMILY_PREPARATION.json") &&
        frozen["preflight_correction_sha256"] == preparation_pin,
        "Family scope, profile or native environment differs from freeze");
  return frozen;
}

J source_record(const J &family) {
  const auto archive = family["archive"].asString();
  check(digest(archive) == family["sha256"].asString() &&
        digest(archive + ".sig") == family["signature_sha256"].asString(), "Family source pin differs");
  auto status = run({"/usr/bin/gpgv","--homedir","/etc/pacman.d/gnupg","--keyring",keyring,
                     "--status-fd","1",archive + ".sig",archive}, {.seconds=30,.max_output_bytes=65536});
  check(status.find("[GNUPG:] VALIDSIG " + family["signer"].asString() + " ") != status.npos,
        "Family archive signer differs");
  auto evidence = family;
  if (family["id"] == "libstdcxx")
    evidence["resolved_notice"] = object({{"packaged_link",gcc_notice},{"packaged_link_target",gcc_notice_target},
        {"signed_dependency_member",std::string(gcc_notice_dependency).substr(1)},
        {"dependency_archive_sha256",gcc_libraries_pin},{"sha256",gcc_notice_pin}});
  evidence["installed_members"] = object();
  evidence["runtime_state"] = "matched";
  auto pins = family_member_bytes(family);
  check(pins[".PKGINFO"].asString().find("\npkgver = " + family["version"].asString() + "\n") !=
        std::string::npos,"Signed package version differs from approved family");
  for (const auto *group : {"headers","runtime"})
    for (const auto &member : family[group]) {
      const auto path = "/" + member.asString();
      const auto &from_package = pins[member.asString()];
      const auto member_pin = std::string_view(group) == "runtime" ? from_package.asString() : sha(from_package.asString());
      const auto installed = fs::is_regular_file(path) ? digest(path) : std::string();
      evidence["installed_members"][member.asString()] = object({{"package_sha256",member_pin},
          {"installed_sha256", installed.empty() ? J() : J(installed)}});
      if (installed != member_pin)
        evidence["runtime_state"] = "authorized_package_member_not_used_by_host";
    }
  evidence["member_sha256"] = object();
  for (const auto &member : pins.getMemberNames())
    evidence["member_sha256"][member] = member.starts_with("usr/lib/lib") ? pins[member].asString() : sha(pins[member].asString());
  return evidence;
}

J archived_sqlite_runtime(const J &source, const Path &scratch) {
  const auto member = source["runtime"][0u].asString();
  const auto image = scratch / Path(member).filename();
  const auto extracted = execute({"bsdtar","-xOf",source["archive"].asString(),member},
                                  {.seconds=30,.output=image});
  check(!extracted.status && digest(image) == source["member_sha256"][member].asString(),
        "Exact SQLite runtime member was not retained from the approved archive");
  const auto dynamic = run({"readelf","-d",image},{.seconds=8,.max_output_bytes=65536});
  const std::regex row(R"(\((NEEDED|SONAME)\)[^\[]+\[([^\]]+)\])");
  auto names = object();
  std::string soname;
  for (std::sregex_iterator i(dynamic.begin(),dynamic.end(),row), end; i != end; ++i) {
    const auto name = (*i)[2].str();
    if ((*i)[1] == "SONAME")
      soname = name;
    else {
      check(name == "libc.so.6" || name == "libm.so.6","Unreviewed SQLite native dependency");
      names[name] = digest(Path("/usr/lib") / name);
    }
  }
  check(soname == "libsqlite3.so.0" && names.size() == 2,
        "Approved SQLite library has a different native closure");
  return object({{"archive_sha256",source["sha256"]},{"exact_header_sha256",source["member_sha256"]["usr/include/sqlite3.h"]},
      {"member",member},{"exact_runtime_sha256",source["member_sha256"][member]},{"soname",soname},
      {"native_dependencies",names},{"host_runtime_status",source["runtime_state"]},
      {"independent_profile","unavailable_for_scanned_stateful_signatures"}});
}

J discover(const J &source, const J &material, bool controls, bool sqlite_control = false) {
  J result = array();
  const auto id = source["id"].asString();
  const std::regex range(R"(inline bool\s+([a-z][a-z0-9_]*)\s*\((_\w+) __first,\s*\2 __last\))");
  const std::regex position(R"(inline (_\w+)\s+([a-z][a-z0-9_]*)\s*\(\1 __first,\s*\1 __last\))");
  const std::regex calendar(R"(\n +int ([a-z][a-zA-Z0-9_]*)\(\) const;)");
  const std::regex database(R"(SQLITE_API +int +(sqlite3_[a-z_0-9]+)\((sqlite3(?:_stmt)?\s*\*[^;]*)\);)");
  const std::regex prepared(R"(SQLITE_API +int +(sqlite3_reset)\(sqlite3_stmt \*pStmt\);)");
  const std::regex text(R"(QByteArray ([a-z][a-zA-Z0-9_]*)\(\) const(?: &)?(?: noexcept)?;)");
  for (const auto &member : source["headers"]) {
    const auto name = member.asString(), data = material[name].asString();
    const auto *rule = sqlite_control ? (id == "sqlite" ? &prepared : nullptr) :
        id == "libstdcxx" && name.ends_with("/stl_algo.h") ? &range :
        id == "qtcore" && name.ends_with("/qdatetime.h") ? &calendar :
        id == "qtcore" && name.ends_with("/qbytearray.h") ? &text :
        id == "sqlite" ? &database : nullptr;
    if (!rule || (controls && rule != &range && rule != &calendar && rule != &prepared))
      continue;
    auto start = 0ul, size = data.size();
    if (rule == &calendar) {
      start = data.find("// Gregorian-optimized:");
      check(start != data.npos, "Missing public Gregorian scope");
      const auto end = data.find("\n\n",start);
      check(end != data.npos, "Missing Gregorian boundary");
      size = end - start;
    }
    if (rule == &text) {
      start = data.find("class Q_CORE_EXPORT QByteArray");
      const auto end = data.find("\n};",start);
      check(start != data.npos && end != data.npos,"Missing signed public byte-array type");
      size = end - start;
    }
    const auto window = data.substr(start,size);
    auto scan = [&](const std::regex &signature, const std::string &form, unsigned symbol) {
      for (std::sregex_iterator i(window.begin(),window.end(),signature), end; i != end; ++i) {
      const auto match = *i;
      const bool newline = match.str().starts_with("\n");
      const auto at = start + match.position() + newline;
      auto previous = at == 0 ? data.npos : data.rfind('\n',at-1);
      const auto column = previous == data.npos ? at : at-previous-1;
      auto comment = data.rfind("/**",at);
      std::string doc;
      if ((form == "two-iterator-bool" || form == "two-iterator-position") &&
          comment != data.npos && at - comment <= 1800 &&
          data.find("*/",comment) < at)
        doc = data.substr(comment, data.find("*/",comment) + 2 - comment);
      if (rule == &prepared) {
        const auto begin = data.rfind("** CAPI3REF: Reset A Prepared Statement Object",at);
        check(begin != data.npos && at-begin < 4000 && data.find("** METHOD: sqlite3_stmt",begin) < at,
              "Prepared read-statement transition lacks its signed API documentation");
        doc = data.substr(begin,at-begin);
      }
      auto row = object({{"family",id},{"form",form},{"symbol",match[symbol].str()},
          {"member",name},{"header_sha256",sha(data)},{"signature",match.str().substr(newline)},
          {"column",Json::UInt64(column)},
          {"line",Json::UInt64(1 + std::count(data.begin(),data.begin() + at,'\n'))},{"upstream",doc}});
      const auto profile = family_profile(row);
      row["profile"] = profile;
      row["disposition"] = profile["preparation_control"] == true ? J("development_control") :
          profile.isNull() ? J("blocked_no_independent_profile") :
          source["runtime_state"] != "matched" ? J("blocked_runtime_lock") : J("scheduled");
      result.append(row);
      }
    };
    scan(*rule,rule == &prepared ? sqlite_lifecycle_form : rule == &range ? "two-iterator-bool" : rule == &calendar ? "gregorian-int-getter" :
         rule == &text ? "bytearray-transform" : "sqlite-handle-int",1);
    if (rule == &range && !controls)
      scan(position,"two-iterator-position",2);
  }
  return result;
}

bool known(const J &ids, const J &candidate) {
  const auto id = candidate["profile"]["id"];
  return std::any_of(ids.begin(),ids.end(),[&](const J &known) { return known == id; });
}

J discovery_plan(const J &frozen, const Path &parent, bool controls) {
  const auto review_path = runs / family_detached_review;
  check(digest(review_path) == detached_pin, "Family detached comparison pin differs");
  const auto raw = load(parent / "bundle/providers/contracts.json");
  const auto prior = load(review_path);
  auto catalog_ids = array(), detached = array();
  for (const auto &row : raw["providers"])
    catalog_ids.append(row["id"]);
  for (const auto &row : prior["active_bindings"])
    if (row["disposition"] == "detached-current-parent" || row["disposition"] == "isolated-stage")
      detached.append(row["binding"]["key"]["binding_id"]);
  check(catalog_ids.size() == 108 && !detached.empty(), "Family comparison inventory is incomplete");
  auto report = array();
  auto jobs = object();
  const bool sqlite_control = frozen.isMember("sqlite_lifecycle_control");
  check(!sqlite_control || controls,"SQLite prepared control cannot schedule a scored candidate");
  // Exact same family-level rules apply even when a package yields no callable with sufficient evidence.
  for (const auto &f : frozen["packages"]) {
    if (sqlite_control && f["id"] != "sqlite")
      continue;
    auto source = source_record(f);
    if (source["id"] == "sqlite") {
      check(frozen["sqlite_archived_runtime"]["archive_sha256"] == source["sha256"] &&
            frozen["sqlite_archived_runtime"]["exact_header_sha256"] == source["member_sha256"]["usr/include/sqlite3.h"] &&
            frozen["sqlite_archived_runtime"]["exact_runtime_sha256"] ==
                source["member_sha256"][source["runtime"][0u].asString()],
            "Frozen SQLite runtime differs from the signed member evidence");
      source["isolated_runtime"] = frozen["sqlite_archived_runtime"];
    }
    auto candidates = discover(source,family_member_bytes(source),controls,sqlite_control);
    unsigned index = 0;
    for (auto &row : candidates) {
      if (controls && row["disposition"] == "development_control" &&
          (source["runtime_state"] == "matched" || sqlite_control))
        row["disposition"] = "scheduled";
      if (row["disposition"] != "scheduled")
        continue;
      if (known(catalog_ids,row) || known(detached,row)) {
        row["disposition"] = "known_catalog_or_detached";
        continue;
      }
      if (index == 12) {
        row["disposition"] = "deferred_family_candidate_cap";
        continue;
      }
      const auto name = "family-" + source["id"].asString() + "-" + std::to_string(++index);
      row["job"] = name;
      jobs[name] = row;
    }
    report.append(object({{"source",source},{"declarations",candidates},{"scheduled",index}}));
  }
  check(!sqlite_control || jobs.size() == 1,"Expected only the single prepared SQLite control");
  return object({{"families",report},{"jobs",jobs},{"catalog_raw_count",catalog_ids.size()},
      {"detached_identity_count",detached.size()},{"detached_sha256",detached_pin}});
}
} // namespace

Path bind_sqlite_family_runtime(const J &source, const J &material, const Path &work) {
  const auto dest = work / "archived-sqlite";
  check(fs::create_directory(dest),"Could not reserve archived SQLite runtime");
  const auto runtime = archived_sqlite_runtime(source,dest);
  check(dump(runtime) == dump(source["isolated_runtime"]),
        "Archived SQLite library or dependency closure changed");
  const std::string header_member = "usr/include/sqlite3.h";
  const auto header = material[header_member].asString();
  check(runtime["exact_header_sha256"] == sha(header),"Archived SQLite header changed");
  const auto soname = runtime["soname"].asString();
  fs::create_directory(dest / "lib");
  fs::rename(dest / Path(runtime["member"].asString()).filename(),dest / "lib" / soname);
  save(dest / "include/sqlite3.h",header);
  save(dest / "sqlite3.pc",
       "Name: Archived SQLite\nDescription: Pinned development runtime\nVersion: 3.53.3\n"
       "Cflags: -I${pcfiledir}/include\n"
       "Libs: ${pcfiledir}/lib/libsqlite3.so.0 -Wl,-rpath,/opt/brick-sqlite\n");
  write(dest / "archive.json",runtime);
  return dest;
}

J family_preflight_source(const J &archived_freeze, const std::string &family) {
  const auto registered = approved_packages();
  check(archived_freeze["schema"] == family_batch_schema && archived_freeze["packages"] == registered,
        "Preflight source inventory differs from the sealed signed package set");
  const auto it = std::find_if(registered.begin(),registered.end(),[&](const J &entry) {
    return entry["id"] == family;
  });
  check(it != registered.end(),"Family is outside the sealed signed package set");
  return source_record(*it);
}

J family_member_bytes(const J &family, const Path &out) {
  std::set<std::string> members{".PKGINFO"};
  for (const auto *field : {"headers","runtime","notices"})
    for (const auto &member : family[field])
      if (std::string_view(field) != "runtime" && member != gcc_notice)
        members.insert(member.asString());
  auto data = packaged_evidence_members(family["archive"].asString(),members);
  auto result = object();
  for (const auto &[name,content] : data)
    result[name] = content;
  if (family["id"] == "libstdcxx") {
    const auto link = run({"bsdtar","-tvf",family["archive"].asString(),gcc_notice},
                          {.seconds=30,.max_output_bytes=8192});
    check(link.starts_with("l") && link.ends_with(std::string(gcc_notice) + " -> " + gcc_notice_target + "\n"),
          "GCC notice symlink differs from its signed package");
    const auto notice = bytes(gcc_notice_dependency);
    check(sha(notice) == gcc_notice_pin,"Installed GCC dependency notice differs");
    result[gcc_notice] = notice;
  }
  // Large shared objects are hashed through a streaming subprocess. Keep only the digest.
  for (const auto &member : family["runtime"]) {
    const auto name = member.asString();
    const auto verified = run({"bash","-c",
        "set -o pipefail; bsdtar -xOf \"$1\" \"$2\" | sha256sum","member",family["archive"].asString(),name},
        {.seconds=30,.max_output_bytes=4096});
    result[name] = verified.substr(0,64);
  }
  if (!out.empty())
    for (const auto &notice : family["notices"])
      save(out / Path(notice.asString()).filename(),result[notice.asString()].asString());
  return result;
}

void check_scoped_declaration(const J &source, const J &material, const J &candidate, bool controls) {
  auto expected = candidate;
  expected.removeMember("job");
  expected["disposition"] = controls ? "development_control" : "scheduled";
  const auto derived = discover(source,material,controls,candidate["form"] == sqlite_lifecycle_form);
  const auto canonical = dump(expected);
  check(std::count_if(derived.begin(),derived.end(),[&](const J &row) { return dump(row) == canonical; }) == 1,
        "Scheduled declaration was not derived from the approved signed member and signature family");
}

J freeze_family_batch(const Path &parent, const std::string &pin, const Path &approval,
                      const std::string &revision, const Path &sqlite_control_direction) {
  approved_header(parent,pin,approval);
  check(std::regex_match(revision,std::regex("[a-f0-9]{40}")), "Expected an immutable worker source revision");
  verify(parent,pin);
  check_corpus(runs / "v5-family-runtime-preflight-XXXXXX");
  QTemporaryDir scratch(QString::fromStdString((runs / "v5-family-runtime-preflight-XXXXXX").string()));
  check(scratch.isValid(),"Cannot reserve isolated SQLite runtime scratch");
  const auto packages = approved_packages();
  const auto gcc_sig = std::string(gcc_libraries) + ".sig";
  check(digest(gcc_libraries) == gcc_libraries_pin && digest(gcc_sig) == gcc_libraries_sig,
        "GCC notice dependency archive differs");
  auto compiler_signer = run({"/usr/bin/gpgv","--homedir","/etc/pacman.d/gnupg","--keyring",keyring,
      "--status-fd","1",gcc_sig,gcc_libraries},{.seconds=15,.max_output_bytes=65536});
  const auto notice_member = std::string(gcc_notice_dependency).substr(1);
  check(compiler_signer.find("[GNUPG:] VALIDSIG " + packages[0u]["signer"].asString() + " ") != compiler_signer.npos &&
        sha(packaged_evidence_members(gcc_libraries,{notice_member}).at(notice_member)) == gcc_notice_pin,
        "GCC notice text or dependency signer differs from the archive");
  const auto source = source_record(packages[2u]);
  auto sqlite = archived_sqlite_runtime(source,scratch.path().toStdString());
  auto result = object({{"schema",family_batch_schema},{"approval",approval.string()},{"approval_sha256",approval_pin},
      {"scope_sha256",scope_pin},{"worker_revision",revision},{"parent",parent.string()},{"parent_sha256",pin},
      {"packages",packages},{"environment",environment_pins()},{"extra_tools",live_tools()},
      {"sqlite_archived_runtime",sqlite},
      {"time_budget_seconds",3600},{"initial_family_seconds",1200},
      {"preparation_ledger_sha256",digest(v5_root() / "FAMILY_PREPARATION.json")},
      {"reference_policy","bounded-typed-observation/2"},{"preflight_correction_sha256",preparation_pin}});
  if (!sqlite_control_direction.empty())
    result["sqlite_lifecycle_control"] = sqlite_control_authority(sqlite_control_direction);
  return result;
}

J validate_family_freeze(const Path &parent, const std::string &pin, const Path &frozen,
                         const std::string &frozen_pin) {
  return read_frozen(parent,pin,frozen,frozen_pin);
}

J family_release_pin(const J &frozen, const std::string &frozen_pin, bool controls) {
  if (controls)
    return {};
  const auto file = family_public() / "PREFLIGHT.RELEASE";
  check(fs::is_regular_file(file) && !fs::is_symlink(file) && fs::file_size(file) <= 65536,
        "Awaiting exact evaluator preflight release");
  const auto release = bytes(file);
  check(release.find(frozen["worker_revision"].asString()) != release.npos && release.find(frozen_pin) != release.npos,
        "Evaluator preflight release names a different worker or freeze");
  return sha(release);
}

J plan_family_batch(const Path &parent, const std::string &pin, const J &frozen,
                    const std::string &hash, Json::Int64 start, bool controls) {
  const auto ready = family_public() / "BASELINE.READY";
  check(controls || (fs::is_regular_file(ready) && !fs::is_symlink(ready) && fs::file_size(ready) <= 65536),
        "Awaiting public BASELINE.READY");
  verify(parent,pin);
  const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  check(start <= now && now - start < 3600,"Family batch wall budget exhausted during initialization");
  const auto plan = discovery_plan(frozen,parent,controls);
  return object({{"schema",family_batch_schema},{"parent",parent.string()},{"parent_sha256",pin},
      {"freeze",frozen},{"freeze_sha256",hash},{"ready_sha256",controls ? J() : J(digest(ready))},
      {"release_sha256",family_release_pin(frozen,hash,controls)},
      {"development_controls",controls},
      {"started_at",start},{"deadline",start + 3600},
      {"inventory",plan["families"]},{"candidates",plan["jobs"]},
      {"nomination",object({{"comparison_package",parent.string()},{"comparison_manifest_sha256",pin},
          {"family_batch",plan}})}});
}

void verify_family_batch(const J &batch) {
  if (batch["dispatch_schema"] == png_dispatch_schema) {
    verify_png_dispatch(batch);
    return;
  }
  if (batch["dispatch_schema"] == frame_dispatch_schema) {
    verify_frame_dispatch(batch);
    return;
  }
  if (batch["dispatch_schema"] == digest_dispatch_schema) {
    verify_digest_dispatch(batch);
    return;
  }
  if (batch["dispatch_schema"] == sqlite_projection_dispatch) {
    verify_sqlite_projection(batch);
    return;
  }
  if (batch["dispatch_schema"] == sqlite_dispatch_schema) {
    verify_sqlite_dispatch(batch);
    return;
  }
  const auto &frozen = batch["freeze"], &nomination = batch["nomination"]["family_batch"];
  approved_header(batch["parent"].asString(),batch["parent_sha256"].asString(),frozen["approval"].asString());
  const auto ready = family_public() / "BASELINE.READY";
  const auto controls = batch["development_controls"].asBool();
  if (frozen.isMember("sqlite_lifecycle_control"))
    check(controls && batch["candidates"].size() == 1 &&
          frozen["sqlite_lifecycle_control"] ==
            sqlite_control_authority(frozen["sqlite_lifecycle_control"]["direction"].asString()),
          "SQLite control must remain in the isolated development queue");
  check(batch["schema"] == family_batch_schema && frozen["packages"] == approved_packages() &&
        frozen["schema"] == family_batch_schema && frozen["parent"] == batch["parent"] &&
        frozen["parent_sha256"] == batch["parent_sha256"] && frozen["environment"] == environment_pins() &&
        frozen["extra_tools"] == live_tools() && batch["deadline"].asInt64() - batch["started_at"].asInt64() == 3600 &&
        frozen["preparation_ledger_sha256"] == digest(v5_root() / "FAMILY_PREPARATION.json") &&
        batch["release_sha256"] == family_release_pin(frozen,batch["freeze_sha256"].asString(),controls) &&
        (controls ? batch["ready_sha256"].isNull() : digest(ready) == batch["ready_sha256"].asString()) &&
        sha(dump(frozen)) == batch["freeze_sha256"].asString() && nomination["jobs"] == batch["candidates"] &&
        nomination["families"] == batch["inventory"], "Family batch crossed its scope, freeze or nominations");
  for (const auto &p : frozen["packages"]) {
    const auto archive = p["archive"].asString();
    check(digest(archive) == p["sha256"].asString() &&
          digest(archive + ".sig") == p["signature_sha256"].asString(),
          "Frozen signed family package changed");
  }
  for (const auto &key : batch["candidates"].getMemberNames()) {
    const auto &row = batch["candidates"][key];
    const auto family = row["family"].asString();
    check(std::regex_match(key,std::regex("family-(libstdcxx|qtcore|sqlite)-[1-9][0-9]?")) &&
          row["job"] == key && key.starts_with("family-" + family + "-") &&
          row["disposition"] == "scheduled" && row["profile"] == family_profile(row) &&
          (row["form"] == sqlite_lifecycle_form) == frozen.isMember("sqlite_lifecycle_control") &&
          (row["profile"]["preparation_control"] == true) == controls,
          "Invalid scheduled family declaration");
  }
}

bool standalone_family_dispatch(const J &batch) {
  return batch["dispatch_schema"] == digest_dispatch_schema || batch["dispatch_schema"] == frame_dispatch_schema ||
      batch["dispatch_schema"] == png_dispatch_schema || batch["dispatch_schema"] == bulk_dispatch;
}

std::vector<Job> family_batch_jobs(const J &batch) {
  if (batch["dispatch_schema"] == sqlite_projection_dispatch)
    return {{typed_rows_job,sqlite_projection_form,"api","demand-driven",0,{}},
            {typed_emission_job,sqlite_projection_form,"api","demand-driven",0,{typed_rows_job}}};
  std::vector<Job> jobs;
  Strings requires_;
  for (const auto &name : batch["candidates"].getMemberNames()) {
    const auto family = batch["candidates"][name]["family"].asString();
    jobs.push_back({name,family,"api","exploratory",0,{}});
    requires_.push_back(name);
  }
  if (!standalone_family_dispatch(batch) && !requires_.empty() && (!batch["development_controls"].asBool() ||
                             batch["freeze"].isMember("sqlite_behavior_baseline")))
    jobs.push_back({"family-stage","scoped-family-batch","api","exploratory",0,requires_});
  return jobs;
}
} // namespace v5
