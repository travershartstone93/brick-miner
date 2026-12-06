#include "evidence.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QSaveFile>
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <functional>
#include <memory>
#include <regex>
#include <sstream>

namespace relational {
namespace {
using Reader=std::unique_ptr<archive,decltype(&archive_read_free)>;

Members read_members(const Path &file,const std::function<bool(const std::string &)> &use) {
  Reader archive(archive_read_new(),archive_read_free);
  check(archive && archive_read_support_filter_all(archive.get())==ARCHIVE_OK &&
        archive_read_support_format_tar(archive.get())==ARCHIVE_OK &&
        archive_read_open_filename(archive.get(),file.c_str(),65536)==ARCHIVE_OK,
        "Cannot open signed package or source archive");
  Members result;
  unsigned headers=0;
  std::uint64_t kept=0;
  archive_entry *entry=nullptr;
  int status;
  while ((status=archive_read_next_header(archive.get(),&entry))==ARCHIVE_OK) {
    check(++headers<=45000,"Archive exceeds header bound");
    const auto raw=archive_entry_pathname(entry);
    if (!raw || !use(raw)) continue;
    const Path file(raw);
    check(file.is_relative() && file.lexically_normal()==file && archive_entry_filetype(entry)==AE_IFREG &&
          !archive_entry_hardlink(entry) && std::ranges::none_of(file,[](const Path &part){return part=="..";}),
          "Unsafe selected member "+file.string());
    const auto size=archive_entry_size(entry);
    check(size>=0 && size<=16*1024*1024 && kept+size<=64*1024*1024,"Source evidence exceeds read bound");
    std::string bytes(size,'\0');
    std::size_t pos=0;
    while (pos<bytes.size()) {
      const auto offset=archive_read_data(archive.get(),bytes.data()+pos,bytes.size()-pos);
      check(offset>0,"Incomplete archive member");
      pos+=offset;
    }
    kept+=size;
    check(result.emplace(raw,std::move(bytes)).second,"Repeated archive member "+file.string());
  }
  check(status==ARCHIVE_EOF,"Incomplete package scan");
  return result;
}

std::string field(const std::string &record,const std::string &key) {
  const auto prefix=key+" = ";
  for (const auto &line:lines(record)) if (line.starts_with(prefix)) return line.substr(prefix.size());
  return {};
}

std::string file_digest(const Path &path) {
  QFile file(QString::fromStdString(path.string()));
  QCryptographicHash hash(QCryptographicHash::Sha256);
  check(file.open(QIODevice::ReadOnly) && hash.addData(&file),"Unable to hash "+path.string());
  return hash.result().toHex().toStdString();
}

void signature_recipe(const J &source,const Path &archive,const Path &binary) {
  const auto keyring=pinned(source["keyring"],8*1024*1024);
  const auto signature=pinned(source["signature"],65536);
  RunOptions limits;
  limits.seconds=20;
  limits.max_output_bytes=32768;
  const auto verdict=run({"/usr/bin/gpgv","--homedir",keyring.parent_path(),"--keyring",keyring,
      "--status-fd","1",signature,binary},limits);
  const auto signer=source["signer"].asString();
  check((signer.size()==40 || signer.size()==64) &&
        verdict.find("[GNUPG:] VALIDSIG "+signer+" ")!=verdict.npos,"Signed package key differs from registry");
  const auto proof=read_members(binary,[](const auto &name){return name==".BUILDINFO" || name==".PKGINFO";});
  const auto recipe=bytes(pinned(source["recipe"]["artifact"],1024*1024));
  const auto &expected=source["archive"];
  check(field(proof.at(".PKGINFO"),"pkgname")==source["release"]["package"].asString() &&
        field(proof.at(".PKGINFO"),"pkgver")==source["release"]["version"].asString() &&
        field(proof.at(".BUILDINFO"),"pkgbuild_sha256sum")==sha(recipe),
        "Signed release or recipe identity differs");
  const auto algorithm=expected["algorithm"].asString();
  check(algorithm=="sha512" || algorithm=="sha256" || algorithm=="b2","Unsupported recipe hash");
  limits.max_output_bytes=2048;
  const auto checksum=run({"/usr/bin/"+algorithm+"sum",archive},limits);
  const auto hash=checksum.substr(0,checksum.find(' '));
  std::smatch sums;
  const std::regex declaration(algorithm+"sums=\\(([^)]*)\\)");
  check(hash==expected["expected"].asString() && std::regex_search(recipe,sums,declaration) &&
        (sums[1].str().find("'"+hash+"'")!=std::string::npos || sums[1].str().find("\""+hash+"\"")!=std::string::npos),
        "Source archive checksum differs from the signed build recipe");
}
}

Path pinned(const J &value,std::uint64_t byte_limit) {
  const Path path=value["path"].asString();
  check(value.isObject() && value.size()==2 && path.is_absolute() && fs::is_regular_file(path) &&
        !fs::is_symlink(path) && fs::file_size(path)<=byte_limit && value["sha256"]==file_digest(path),
        "Missing or changed artifact "+path.string());
  return path;
}
J pin(const Path &path) { return object({{"path",path.string()},{"sha256",file_digest(path)}}); }
void publish(const Path &path,const J &value) {
  QSaveFile file(QString::fromStdString(path.string()));
  const auto data=dump(value);
  check(file.open(QIODevice::WriteOnly) && file.write(data.data(),data.size())==static_cast<qint64>(data.size()) && file.commit(),
        "Unable to write "+path.string());
}
J Origin::json() const { return object({{"member",member},{"sha256",digest},{"line",line}}); }
void count(J &map,const std::string &key) { map[key]=map.get(key,0).asUInt()+1; }

std::string trim(std::string_view data) {
  const auto first=data.find_first_not_of(" \t\r\n");
  if (first==data.npos) return {};
  return std::string(data.substr(first,data.find_last_not_of(" \t\r\n")-first+1));
}
std::string lower(std::string value) {
  for (auto &c:value) if (c>='A' && c<='Z') c=char(c-'A'+'a');
  return value;
}
std::vector<std::string> split(std::string_view data,char separator) {
  std::vector<std::string> out;
  while (true) {
    const auto stop=data.find(separator);
    out.emplace_back(data.substr(0,stop));
    if (stop==data.npos) break;
    data.remove_prefix(stop+1);
  }
  return out;
}
std::vector<std::string> lines(std::string_view data) {
  auto out=split(data,'\n');
  for (auto &line:out) if (line.ends_with('\r')) line.pop_back();
  return out;
}

Readout authenticate(const J &plan) {
  const auto registry=load(pinned(plan["registry"])),census=load(pinned(plan["census"]));
  check(registry["schema"]=="unllm.program-source-followthrough/1" &&
        registry["target_executions"]==0 && census["candidate_executions"]==0 &&
        census["catalog_additions"]==0 && census["discovery"]==plan["registry"],"Unexpected discovery or census provenance");
  const auto package=plan["package"].asString();
  J source,decls;
  for (const auto &r:registry["projects"])
    if (r["row"]["package"]==package && r["source"].isObject()) source=r["source"];
  for (const auto &r:census["projects"])
    if (r["package"]==package) {
      check(source==r["source"],"Factory census and program registry disagree about signed source");
      decls=r["declarations"];
    }
  check(source.isObject() && decls.isArray() && !decls.empty() && decls.size()<=2000,"No pinned factory census for "+package);
  const auto binary=pinned(source["binary"]["artifact"],64*1024*1024);
  const auto archive=pinned(source["archive"]["artifact"],384*1024*1024);
  signature_recipe(source,archive,binary);
  const auto root=source["archive_root"].asString();
  const auto prefix=root.empty()?root:root+"/";
  std::set<std::string> wanted{"LICENSE","test/sqlite/result_helper.cpp","test/sqlite/sqllogic_parser.cpp"};
  for (const auto &row:decls)
    for (const auto &path:{row["declaration"]["member"].asString(),row["source"]["member"].asString(),
                         row["implementation"]["file"].asString()})
      if (!path.empty()) wanted.insert(path);
  const auto filtered=read_members(archive,[&](const std::string &name){
    if (!name.starts_with(prefix)) return false;
    const auto relative=name.substr(prefix.size());
    if (wanted.contains(relative)) return true;
    if (!relative.ends_with(".test") && !relative.ends_with(".test_slow")) return false;
    return std::ranges::any_of(plan["suites"],[&](const auto &suite){
      return suite.isString() && !suite.asString().empty() && relative.starts_with(suite.asString());
    });
  });
  Members selected;
  for (const auto &[name,data]:filtered) selected.emplace(name.substr(prefix.size()),data);
  check(std::ranges::all_of(wanted,[&](const auto &name){return selected.contains(name);}),"Incomplete retained source tree");
  auto licenses=array({object({{"member",prefix+"LICENSE"},{"sha256",sha(selected.at("LICENSE"))},{"names",source["release"]["licenses"]}})});
  auto sll=array();
  for (const auto *name:{"test/sqlite/result_helper.cpp","test/sqlite/sqllogic_parser.cpp"})
    sll.append(object({{"member",prefix+name},{"sha256",sha(selected.at(name))}}));
  return {object({{"package",package},{"version",source["release"]["version"]},{"archive",source["archive"]["artifact"]},
      {"upstream_revision",source["archive"]["revision"]},{"archive_root",root},{"binary",source["binary"]["artifact"]},
      {"signature",source["signature"]},{"keyring",source["keyring"]},{"signer",source["signer"]},
      {"recipe",source["recipe"]["artifact"]},{"licenses",licenses},{"upstream_slt_format_evidence",sll}}),decls,std::move(selected),plan["suites"]};
}
}
