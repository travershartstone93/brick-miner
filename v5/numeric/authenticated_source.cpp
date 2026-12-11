#include "source_evidence.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <QSaveFile>
#include <regex>

namespace numeric_parts::evidence {
namespace {
RunOptions limits(std::size_t max=2*1024*1024) {
  RunOptions opts;
  opts.wall_ms=20000;
  opts.max_output_bytes=max;
  opts.own_process_group=true;
  return opts;
}

void detached(const Path &package,const J &signature,const J &keyring) {
  const auto sig=pinned(signature,64*1024),ring=pinned(keyring,8*1024*1024);
  const auto verdict=run({"/usr/bin/gpgv","--homedir",ring.parent_path(),"--keyring",ring,
      "--status-fd","1",sig,package},limits(128*1024));
  check(verdict.find("[GNUPG:] VALIDSIG ")!=verdict.npos,"Artifact has no trusted detached signature");
}

std::string field_value(const std::string &text,const char *key) {
  const auto prefix="\n"+std::string(key)+" = ";
  const auto at=("\n"+text).find(prefix);
  if (at==text.npos) return {};
  const auto begin=at+prefix.size()-1;
  return text.substr(begin,text.find('\n',begin)-begin);
}

void join_recipe(const J &source,const Path &binary,const Path &archive) {
  const auto recipe=pinned(source["recipe"]["artifact"],1024*1024);
  const auto build=archive_member(binary,".BUILDINFO");
  check(field_value(build,"pkgbuild_sha256sum")==source["recipe"]["artifact"]["sha256"].asString(),
        "Exact recipe bytes do not match the signed package");
  const auto algorithm=source["archive"]["algorithm"].asString();
  const auto expected=source["archive"]["expected"].asString();
  check(algorithm=="sha512" || algorithm=="sha256","Unsupported signed archive checksum type");
  const auto program="/usr/bin/"+algorithm+"sum";
  const auto hash=run({program,archive},limits(1024));
  check(hash.substr(0,hash.find(' '))==expected,"Signed source archive checksum differs");
  const auto source_recipe=bytes(recipe);
  const std::regex declared(algorithm+"sums=\\(([^)]*)\\)");
  std::smatch sums;
  check(std::regex_search(source_recipe,sums,declared) &&
        std::regex_search(sums[1].str(),std::regex("(^|[^a-f0-9])"+expected+"([^a-f0-9]|$)")),
        "Archive checksum is absent from authenticated recipe");
}
}

Path pinned(const J &value,std::uint64_t limit) {
  const Path file=value["path"].asString();
  const auto digest=value["sha256"].asString();
  check(value.isObject() && file.is_absolute() && fs::is_regular_file(file) && !fs::is_symlink(file) &&
        fs::file_size(file)<=limit && digest.size()==64 && sha(bytes(file))==digest,
        "Missing or changed pinned artifact: "+file.string());
  return file;
}

J pin(const Path &file) { return object({{"path",file.string()},{"sha256",sha(bytes(file))}}); }
J pinned_json(const J &value,std::uint64_t limit) { return load(pinned(value,limit)); }

void publish(const Path &file,const J &value) {
  QSaveFile writer(QString::fromStdString(file.string()));
  const auto content=dump(value);
  check(writer.open(QIODevice::WriteOnly) && writer.write(content.data(),content.size())==static_cast<qint64>(content.size()) &&
      writer.commit(),"Cannot publish "+file.string());
}

Files archive_members(const Path &file,const std::function<bool(std::string_view)> &select) {
  using Reader=std::unique_ptr<archive,decltype(&archive_read_free)>;
  Reader reader(archive_read_new(),archive_read_free);
  check(bool(reader),"Cannot allocate archive reader");
  archive_read_support_filter_all(reader.get());
  archive_read_support_format_tar(reader.get());
  archive_read_support_format_zip(reader.get());
  check(archive_read_open_filename(reader.get(),file.c_str(),32768)==ARCHIVE_OK,"Cannot open signed archive");
  archive_entry *entry=nullptr;
  int status;
  std::size_t total=0,headers=0;
  Files members;
  while ((status=archive_read_next_header(reader.get(),&entry))==ARCHIVE_OK) {
    check(++headers<=45000,"Archive header count is outside bounded scope");
    if (archive_entry_filetype(entry)!=AE_IFREG || archive_entry_hardlink(entry)) continue;
    const char *name=archive_entry_pathname(entry);
    const Path path=name?name:"";
    check(!path.empty() && !path.is_absolute() && path.lexically_normal()==path &&
        std::ranges::none_of(path,[](const auto &component){return component==".." || component==".";}),"Unsafe signed member name");
    const auto relative=path.generic_string();
    if (!select(relative)) continue;
    const auto size=archive_entry_size(entry);
    check(size>=0 && size<=16*1024*1024 && total+size<=96*1024*1024 && members.size()<12000,
          "Selected archive content exceeds bound");
    std::string content(size,'\0');
    std::size_t read=0;
    while (read<content.size()) {
      const auto got=archive_read_data(reader.get(),content.data()+read,content.size()-read);
      check(got>0,"Truncated signed archive member");
      read+=got;
    }
    total+=read;
    check(members.emplace(relative,std::move(content)).second,"Repeated signed member "+relative);
  }
  check(status==ARCHIVE_EOF,"Truncated signed archive");
  return members;
}

std::string archive_member(const Path &archive,const std::string &member) {
  const auto parsed=archive_members(archive,[&](std::string_view path){return path==member;});
  check(parsed.contains(member),"Signed archive does not contain "+member);
  return parsed.at(member);
}

void authenticate_grammar(const J &proof) {
  const auto binary=pinned(proof["package"],1024*1024), parser=pinned(proof["grammar"],4*1024*1024);
  detached(binary,proof["signature"],proof["keyring"]);
  check(field_value(archive_member(binary,".PKGINFO"),"pkgname")=="tree-sitter-python" &&
        sha(archive_member(binary,proof["member"].asString()))==sha(bytes(parser)),
        "Grammar loader differs from signed Tree-sitter package");
}

J authenticate(const J &registry,const J &census,const J &capsule) {
  check(registry["projects"].isArray() && census["schema"]=="unllm.signed-doctest-census/1" &&
        capsule["schema"]=="unllm.pure-program-capsule/1" && capsule["candidate_executions"].asUInt()==0,
        "Unsupported source discovery, census, or capsule schema");
  const auto package=capsule["program"].asString();
  J ro, raw;
  for (const auto &entry:registry["projects"])
    if (entry["row"]["package"]==package) {
      check(ro.isNull(),"Duplicate ranked program");
      ro=entry["source"];
    }
  for (const auto &entry:census["projects"])
    if (entry["project"]==package) {
      check(raw.isNull(),"Duplicate provisional census");
      raw=entry;
    }
  check(ro.isObject() && raw.isObject(), "Capsule program lacks its ranked source and provisional census");
  const auto artifact=ro["archive"]["artifact"], binary_pin=ro["binary"]["artifact"];
  check(artifact==capsule["producer_source"] && artifact==raw["source"],"Program source identity diverges from census or capsule");
  const auto archive=pinned(artifact), binary=pinned(binary_pin,64*1024*1024);
  detached(binary,ro["signature"],ro["keyring"]);
  const auto pkginfo=archive_member(binary,".PKGINFO");
  check(field_value(pkginfo,"pkgname")==package &&
        field_value(pkginfo,"pkgver")==ro["release"]["version"].asString(),
        "Signed package identity does not match registry");
  join_recipe(ro,binary,archive);
  const auto capsule_members=pinned_json(capsule["manifest"]);
  bool owner=false;
  for (const auto &pkg:capsule["packages"]) {
    const auto &proof=pkg["proof"];
    const auto p=pinned(proof["binary"]["artifact"],64*1024*1024);
    detached(p,proof["signature"],proof["keyring"]);
    if (pkg["package"]!=package) continue;
    check(!owner && proof["binary"]["artifact"]==binary_pin && proof["archive"]["artifact"]==artifact,
          "Capsule provider diverges from the signed acquisition");
    owner=true;
  }
  check(owner && capsule_members.isObject(),"Capsule does not contain the authenticated provider");
  const auto license=(ro["archive_root"].asString().empty()?"":ro["archive_root"].asString()+"/")+"LICENSE";
  return object({{"package",package},{"version",ro["release"]["version"]},{"archive",artifact},{"binary",binary_pin},
      {"signature",ro["signature"]},{"keyring",ro["keyring"]},{"recipe",ro["recipe"]["artifact"]},
      {"upstream_revision",ro["archive"]["revision"]},{"archive_root",ro["archive_root"]},
      {"licenses",array({object({{"member",license},{"sha256",sha(archive_member(archive,license))}})})}});
}
}
