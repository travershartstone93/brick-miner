#include <QFile>
#include <QCryptographicHash>
#include "evidence.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <memory>
#include <regex>

namespace miner::program {
namespace {
constexpr std::size_t mib=1024*1024;
RunOptions bounded() {
  RunOptions opts;
  opts.wall_ms=20000;
  opts.max_output_bytes=mib;
  opts.own_process_group=true;
  return opts;
}
std::string hash_by(const Path &path,const char *tool) {
  const auto out=run({tool,path},bounded());
  return out.substr(0,out.find(' '));
}
J verify_source(const J &entry,const Path &source) {
  const auto &proof=entry["provenance"];
  auto signed_path=source;
  if(proof["method"]=="signed_arch_recipe") signed_path=verify_pin(proof["binary"]);
  else check(proof["method"]=="gnu_detached_signature" || proof["method"]=="upstream_detached_signature",
             "Unsupported source provenance method");
  const auto ring=verify_pin(proof["keyring"],8),sig=verify_pin(proof["signature"],1);
  const auto status=run({"/usr/bin/gpgv","--homedir",ring.parent_path(),"--keyring",ring,"--status-fd","1",sig,signed_path},bounded());
  const auto signer=proof["signer"].asString();
  check(signer.size()==40 && status.find("[GNUPG:] VALIDSIG "+signer+" ")!=status.npos,
        "Source signing key differs for "+entry["source_id"].asString());
  if(proof["method"]=="signed_arch_recipe") {
    const auto path=verify_pin(proof["recipe"],1);
    const auto info=run({"/usr/bin/bsdtar","-xOf",signed_path,".BUILDINFO"},bounded());
    check(("\n"+info+"\n").find("\npkgbuild_sha256sum = "+proof["recipe"]["sha256"].asString()+"\n")!=info.npos,
          "Signed package recipe mismatch");
    const bool b2=proof["archive_blake2b"].isString();
    const auto digest=b2?hash_by(source,"/usr/bin/b2sum"):entry["archive"]["sha256"].asString();
    const auto recipe=bytes(path);
    const std::regex form(std::string(b2?"^b2sums":"^sha256sums")+"=\\(([^)]*)\\)",std::regex::multiline);
    std::smatch values;
    check((!b2 || digest==proof["archive_blake2b"].asString()) && std::regex_search(recipe,values,form) &&
          std::regex_search(values[1].str(),std::regex("(^|[^0-9a-f])"+digest+"([^0-9a-f]|$)")),
          "Source archive absent from the authenticated recipe");
  }
  auto verified=proof;
  verified["verified_signer"]=signer;
  return verified;
}

bool selected(const std::string &member) {
  const auto path=Path(member);
  const auto ext=path.extension().string();
  return member.starts_with("tests/") || member.starts_with("testsuite/") ||
      ext==".c" || ext==".cc" || ext==".cpp" || ext==".cxx" ||
      ext==".h" || ext==".hpp" || ext==".texi" || ext==".mk" || ext==".am" ||
      member.starts_with("COPYING") || member.starts_with("LICENSE") || member=="README" ||
      path.filename()=="Makefile" || path.filename()=="plugin.xml.in";
}
}

Path verify_pin(const J &pin,unsigned limit_mib) {
  const Path path=pin["path"].asString();
  const auto expected=pin["sha256"].asString();
  check(path.is_absolute() && fs::is_regular_file(path) && !fs::is_symlink(path) &&
      fs::file_size(path)<=mib*limit_mib && expected.size()==64,"Invalid pinned artifact "+path.string());
  QFile file(QString::fromStdString(path.string()));
  QCryptographicHash digest(QCryptographicHash::Sha256);
  check(file.open(QIODevice::ReadOnly) && digest.addData(&file) &&
        digest.result().toHex().toStdString() == expected, "Artifact digest differs "+path.string());
  return path;
}
J pinned_json(const J &pin,unsigned limit_mib) {return load(verify_pin(pin,limit_mib));}

Source materialize(const J &entry) {
  const auto artifact=verify_pin(entry["archive"]);
  Source source{entry,{}};
  source.registration["provenance"]=verify_source(entry,artifact);
  const auto raw=bytes(artifact);
  check(sha(raw)==entry["archive"]["sha256"].asString(),"Archive changed during verification");
  using Handle=std::unique_ptr<archive,decltype(&archive_read_free)>;
  Handle reader(archive_read_new(),archive_read_free);
  check(bool(reader),"Cannot allocate archive reader");
  archive_read_support_filter_all(reader.get());
  archive_read_support_format_tar(reader.get());
  check(archive_read_open_memory(reader.get(),raw.data(),raw.size())==ARCHIVE_OK,"Cannot open signed source archive");
  const auto prefix=entry["archive_root"].asString()+"/";
  check(prefix.size()>1 && prefix.find('/')==prefix.size()-1,"Invalid archive root");
  archive_entry *next=nullptr;
  std::size_t touched=0,total=0;
  int outcome;
  while((outcome=archive_read_next_header(reader.get(),&next))==ARCHIVE_OK) {
    check(++touched<=20000,"Too many source members");
    if(archive_entry_filetype(next)!=AE_IFREG || archive_entry_hardlink(next)) continue;
    const auto *name=archive_entry_pathname(next);
    const std::string member=name?name:"";
    check(member.starts_with(prefix),"Unexpected archive member prefix");
    const auto relative=member.substr(prefix.size());
    const auto path=Path(relative);
    check(!relative.empty() && !path.is_absolute() && path.lexically_normal()==path &&
          *path.begin()!="..","Unsafe source member path");
    if(!selected(relative)) continue;
    const auto size=archive_entry_size(next);
    check(size>=0 && size<=4*static_cast<long>(mib) && total+size<=128*mib,"Source intake member budget exceeded");
    total+=size;
    std::string body(size,'\0');
    std::size_t read=0;
    while(read<body.size()) {
      const auto count=archive_read_data(reader.get(),body.data()+read,body.size()-read);
      check(count>0,"Truncated source archive member: "+relative);
      read+=count;
    }
    check(source.files.emplace(relative,std::move(body)).second,"Repeated source archive member: "+relative);
  }
  check(outcome==ARCHIVE_EOF,"Invalid source archive directory");
  auto notices=array();
  for(const auto &name:strings(entry["notices"])) notices.append(source.location(name));
  check(!notices.empty(),"Source archive has no reviewed notice path");
  source.registration["notice_evidence"]=notices;
  return source;
}

const std::string &Source::read(const std::string &member) const {
  const auto found=files.find(member);
  check(found!=files.end(),"Missing signed member "+member);
  return found->second;
}
J Source::location(const std::string &member,unsigned line) const {
  auto result=object({{"member",member},{"sha256",sha(read(member))}});
  if(line) result["line"]=line;
  return result;
}
}
