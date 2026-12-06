#include "evidence.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <memory>
#include <regex>
#include <sstream>
#include <tuple>

namespace miner::program {
namespace {
J fields(const std::string &data) {
  auto result=object();
  std::istringstream lines(data);
  std::string key;
  for(std::string line;std::getline(lines,line);) {
    if(line.size()>2 && line.front()=='%' && line.back()=='%') key=line.substr(1,line.size()-2);
    else if(!key.empty() && !line.empty()) result[key].append(line);
  }
  return result;
}

J scope_rows(const J &registry,const Path &ring) {
  const auto archive_pin=object({{"path",registry["path"]},{"sha256",registry["sha256"]}});
  const auto file=verify_pin(archive_pin,32);
  std::string verified,signature_sha;
  if(registry["authority"]=="unsigned_arch_discovery_hint") {
    check(registry["name"]=="arch-core" || registry["name"]=="arch-extra","Unknown unsigned release registry");
    check(!registry.isMember("signature"),"Unsigned release hint also supplies a signature");
  } else {
    const Path sig=registry["signature"].asString();
    check(sig.is_absolute() && fs::is_regular_file(sig) && !fs::is_symlink(sig) && fs::file_size(sig)<65536,
          "Invalid release registry signature");
    RunOptions bounds;
    bounds.max_output_bytes=1024*1024;bounds.wall_ms=12000;
    verified=run({"/usr/bin/gpgv","--homedir",ring.parent_path(),"--keyring",ring,"--status-fd","1",sig,file},bounds);
    check(verified.find("[GNUPG:] VALIDSIG ")!=verified.npos,"Release registry signature has no verified signer");
    signature_sha=sha(bytes(sig));
  }
  const auto raw=bytes(file);
  check(sha(raw)==registry["sha256"].asString(),"Release registry changed after verification");
  using Handle=std::unique_ptr<archive,decltype(&archive_read_free)>;
  Handle reader(archive_read_new(),archive_read_free);
  check(bool(reader),"Cannot create release archive reader");
  archive_read_support_filter_all(reader.get());
  archive_read_support_format_tar(reader.get());
  check(archive_read_open_memory(reader.get(),raw.data(),raw.size())==ARCHIVE_OK,"Cannot open signed release registry");
  auto rows=array();
  std::size_t total=0;
  archive_entry *entry=nullptr;
  int result;
  while((result=archive_read_next_header(reader.get(),&entry))==ARCHIVE_OK) {
    const std::string name=archive_entry_pathname(entry);
    if(archive_entry_filetype(entry)!=AE_IFREG || !name.ends_with("/desc")) continue;
    const auto size=archive_entry_size(entry);
    check(size>=0 && size<=32768 && rows.size()<25000 && total+size<=96*1024*1024,"Registry metadata budget exceeded");
    total+=size;
    std::string text(size,'\0');
    std::size_t read=0;
    while(read<text.size()) {
      const auto got=archive_read_data(reader.get(),text.data()+read,text.size()-read);
      check(got>0,"Registry description member truncated");
      read+=got;
    }
    const auto x=fields(text);
    check(x["NAME"].size()==1 && x["VERSION"].size()==1,"Registry row lacks package identity");
    rows.append(object({{"package",x["NAME"][0]},{"version",x["VERSION"][0]},{"upstream",x["URL"][0]},
      {"description",x["DESC"][0]},{"licenses",x["LICENSE"]},{"binary_archive_sha256",x["SHA256SUM"][0]},
      {"filename",x["FILENAME"][0]},{"registry",registry["name"]},{"member",name},{"member_sha256",sha(text)}}));
    if(registry["authority"]=="unsigned_arch_discovery_hint") {
      auto &row=rows[rows.size()-1];
      row["package_base"]=x["BASE"][0];
      row["architecture"]=x["ARCH"][0];
      row["compressed_bytes"]=x["CSIZE"][0];
      row["signature_base64"]=x["PGPSIG"][0];
      row["provides"]=x["PROVIDES"].isArray()?x["PROVIDES"]:array();
    }
  }
  check(result==ARCHIVE_EOF,"Incomplete release registry");
  return object({{"rows",rows},{"signatures",verified},{"signature_sha256",signature_sha}});
}

std::string project(const J &row) {
  auto url=row["upstream"].asString();
  if(const auto at=url.find("://");at!=url.npos) url=url.substr(at+3);
  if(url.starts_with("www.")) url=url.substr(4);
  while(url.ends_with('/')) url.pop_back();
  if(url.ends_with(".git")) url.resize(url.size()-4);
  return url.empty()?row["package"].asString():url;
}

struct Signal {
  std::string family;
  std::regex pattern;
  unsigned priority;
};
const std::vector<Signal> signals{
  {"spreadsheet",std::regex("\\b(spreadsheet|worksheet|formula evaluation)\\b",std::regex::icase),5},
  {"sql_engine",std::regex(R"(\b(object.relational dbms|in.process sql database management system|sql database (engine|server)|relational database management system)\b)",std::regex::icase),5},
  {"structured_data",std::regex("\\b(json processor|json query|data processing|structured data|query processor|table processing)\\b",std::regex::icase),5},
  {"image_conversion",std::regex("\\b(image conversion|image manipulation|image processing|graphic images|graphics conversion)\\b",std::regex::icase),5},
  {"numerical",std::regex("\\b(numerical computing|mathematical software|computer algebra|symbolic mathematics|statistical computing|arbitrary precision calculator|numerical analysis)\\b",std::regex::icase),4},
  {"text_transform",std::regex("\\b(stream editor|text processing|text transformation|text converter|file comparison|text comparison)\\b",std::regex::icase),4},
  {"document_conversion",std::regex("\\b(document conversion|document converter|format converter|document processing|markdown processor|markup converter)\\b",std::regex::icase),4},
  {"media",std::regex("\\b(multimedia|audio conversion|audio processing|video processing|video transcoding)\\b",std::regex::icase),3},
  {"file_transform",std::regex("\\b(archiver|compression utility|file compression|archive manager|data conversion)\\b",std::regex::icase),3}
};
}

J discover_programs(const J &scope,const std::string &pin,unsigned quota,bool interpreters) {
  check(scope["schema"]=="unllm.operator.source-registry-scope/1" && scope["registries"].isArray() &&
        !scope["registries"].empty() && scope["registries"].size()<=8 && quota>0 && quota<=128,
        "Invalid signed program-release scope or quota");
  const auto ring=verify_pin(scope["keyring"],4);
  auto rows=array(),registries=array(),counters=object();
  std::map<std::string,std::vector<J>> candidates;
  std::set<std::string> exact;
  const auto exclusion=std::regex(R"(^(library|bindings|[[:alpha:]]+ bindings|debug symbols|plugin for)\b)",std::regex::icase);
  const Signal interpreter{"language_interpreter",std::regex(R"(\b(common[ -]lisp|scheme interpreter|scheme compiler|lisp interpreter|lisp compiler|language interpreter|language runtime)\b)",std::regex::icase),5};
  const std::regex common_lisp_name(R"(\bcommon[ -]lisp\b)",std::regex::icase);
  for(const auto &entry:scope["registries"]) {
    const auto source=scope_rows(entry,ring);
    registries.append(object({{"registry",entry},{"signature_sha256",source["signature_sha256"]},
       {"gpgv",source["signatures"]},{"packages",source["rows"].size()}}));
    for(auto row:source["rows"]) {
      const auto id=dump(array({row["package"],row["version"],row["binary_archive_sha256"]}),false);
      const auto match_text=row["description"].asString();
      const bool common_lisp=interpreters && std::regex_search(match_text,common_lisp_name);
      const auto &provides=static_cast<const J &>(row)["provides"];
      const bool advertised=std::any_of(provides.begin(),provides.end(),[](const J &item){return item=="common-lisp";});
      const auto surface=std::find_if(signals.begin(),signals.end(),[&](const auto &s){
        return std::regex_search(match_text,s.pattern);
      });
      const auto *signal=interpreters && std::regex_search(match_text,interpreter.pattern) ? &interpreter :
          surface==signals.end() ? nullptr : &*surface;
      if(!exact.insert(id).second) row["disposition"]="duplicate_release_identity";
      else if(interpreters && common_lisp && row.isMember("architecture") && !advertised && surface==signals.end())
        row["disposition"]="dialect_mentioned_without_interpreter_provider";
      else if(!signal) row["disposition"]="no_program_surface_signal";
      else if(std::regex_search(match_text,exclusion)) row["disposition"]="library_or_extension_description";
      else if(!row["upstream"].isString() || row["upstream"].asString().empty()) row["disposition"]="missing_upstream_locator";
      else {
        row["disposition"]="promising_source_lead";
        row["family"]=signal->family;row["score"]=signal->priority;
        row["upstream_identity"]=project(row);
        candidates[signal->family].push_back(row);
      }
      const auto status=row["disposition"].asString();
      counters[status]=counters[status].asUInt64()+1;
      rows.append(row);
    }
  }
  auto selected=array();
  std::set<std::string> projects;
  for(auto &[family,matches]:candidates) {
    std::sort(matches.begin(),matches.end(),[](const J &left,const J &right){
      return std::tuple(left["package"].asString(),left["version"].asString(),left["registry"].asString())<
             std::tuple(right["package"].asString(),right["version"].asString(),right["registry"].asString());
    });
    unsigned admitted=0;
    for(const auto &row:matches) {
      if(admitted>=quota) break;
      if(!projects.insert(row["upstream_identity"].asString()).second) continue;
      selected.append(row);++admitted;
    }
  }
  return object({{"schema","unllm.program-release-screen/1"},{"scope_sha256",pin},{"policy","metadata-domain-signals/1"},
    {"quota_per_family",quota},{"registries",registries},{"packages",rows},{"selected_projects",selected},
    {"counts",object({{"package_rows",rows.size()},{"selected_projects",selected.size()},
      {"dispositions",counters},{"archives_or_programs_executed",0}})}});
}
}
