#include "bulk_qualification.hpp"
#include "boxed_qualification.hpp"
#include "json_program.hpp"
#include "standard_program_reference.hpp"
#include "native_file_program.hpp"
#include "relational_enrollment.hpp"
#include "relational_math.hpp"
#include "relational_reference.hpp"
#include "sqlite_projection.hpp"
#include "../relational/cohort_history.hpp"
#include "../relational/pg_aligned_witness.hpp"
#include <QByteArray>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <charconv>
#include <cctype>
#include <memory>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr auto compiler = "/usr/bin/g++-15";
constexpr auto transport = "fixtures/bulk-api-adapter.hpp";
constexpr auto adapter = "native/corpus_program_file.hpp";
constexpr auto abi = "cxx17_string_view_to_string";
constexpr auto limit = 4096;
constexpr auto manifest_limit = 16 * 1024 * 1024;

J ref(const Path &path, const std::string &sha256) {
  return object({{"path",path.string()},{"sha256",sha256}});
}

J pin(const Path &path) { return ref(path,digest(path)); }

bool hex(std::string_view value) {
  return value.size()%2==0 && std::all_of(value.begin(),value.end(),[](char c) {
    return (c>='0' && c<='9') || (c>='a' && c<='f');
  });
}

bool digest_value(const J &value) {
  return value.isString() && value.asString().size()==64 && hex(value.asString());
}

bool member_name(const std::string &name) {
  const Path path(name);
  return !name.empty() && !path.is_absolute() && path.lexically_normal()==path &&
      name.find('\\')==name.npos && name.find('\n')==name.npos && name.find('\0')==name.npos &&
      std::none_of(path.begin(),path.end(),[](const auto &part) { return part==".." || part=="."; });
}

std::string normalized(std::string name) {
  for (auto &ch : name) {
    const auto c=static_cast<unsigned char>(ch);
    ch=std::isalnum(c) ? static_cast<char>(std::tolower(c)) : '_';
  }
  return name;
}

Path archive_input(const J &entry, std::uintmax_t cap) {
  const Path path=entry["path"].asString();
  if (path.parent_path()!="/var/cache/pacman/pkg")
    return pinned_projection_input(entry,cap);
  check(fs::canonical(path)==path && fs::is_regular_file(path) && fs::file_size(path)<=cap &&
        entry==pin(path),"Signed program source archive differs");
  return path;
}

std::string verified_signer(const Path &archive,const Path &signature,const Path &keyring) {
  const auto result=run({"/usr/bin/gpgv","--keyring",keyring,"--status-fd","1",signature,archive},
                        {.seconds=30,.max_output_bytes=65536});
  static const std::regex signer(R"(\[GNUPG:\] VALIDSIG ([0-9A-F]{40}|[0-9A-F]{64}) )");
  std::smatch match;
  check(std::regex_search(result,match,signer),"Signed program archive has no trusted signer");
  return match[1].str();
}

void signed_source(const J &source, const Path &keyring, const Path &archive) {
  const auto signature=archive_input(source["signature"],1024*1024);
  check(source["signer"]==verified_signer(archive,signature,keyring),"Signed program archive signer differs");
}

std::string literal(const std::string &s) { return dump(J(s),false); }

class Closure {
  const Files &source_;
  std::set<std::string> visited_, active_;
  static bool standard(const std::string &header) {
    static const std::set<std::string> allowed{
        "algorithm","array","cassert","cctype","cerrno","charconv","climits","cmath","cstddef",
        "cstdint","cstdio","cstdlib","cstring","functional","initializer_list","iomanip","iterator","limits","locale",
        "map","memory","numeric","optional","ostream","regex","set","sstream","stdexcept","string","string_view",
        "tuple","type_traits","unordered_map","unordered_set","utility","variant","vector"};
    return allowed.contains(header);
  }
public:
  explicit Closure(const Files &source) : source_(source) {}
  bool complete() const { return visited_.size()==source_.size(); }
  std::string expand(const std::string &member) {
    check(source_.contains(member) && active_.insert(member).second,
          "program_include_missing_or_cyclic");
    visited_.insert(member);
    const auto &source=source_.at(member);
    check(source.find('\0')==source.npos && source.find("\\\n")==source.npos &&
          source.find("\\\r\n")==source.npos,"program_unsupported_source_spelling");
    static const std::regex directive(R"(^[ \t]*(#|%:)[ \t]*([a-zA-Z_]+)(.*)$)");
    static const std::regex include(R"(^[ \t]*([<"])([^>"]+)([>"])[ \t]*(//.*)?$)");
    static const std::regex once(R"(^[ \t]+once[ \t]*(//.*)?$)");
    std::istringstream stream(source);
    std::string generated;
    bool pragma_once=false;
    bool block_comment=false;
    for (std::string line;std::getline(stream,line);) {
      if (!line.empty() && line.back()=='\r') line.pop_back();
      auto visible=line;
      const bool continued_comment=block_comment;
      // Keep original source text. Comment removal is only for recognizing directives.
      for (std::size_t i=0;i<visible.size();) {
        if (block_comment) {
          const auto end=visible.find("*/",i);
          const auto stop=end==visible.npos ? visible.size() : end+2;
          std::fill(visible.begin()+i,visible.begin()+stop,' ');
          i=stop;
          block_comment=end==visible.npos;
        } else {
          if (visible.compare(i,2,"//")==0) break;
          if (visible.compare(i,2,"/*")==0) { block_comment=true; continue; }
          if (visible[i]=='"' || visible[i]=='\'') {
            const char quote=visible[i++];
            while (i<visible.size() && visible[i]!=quote) {
              if (visible[i]=='\\' && i+1<visible.size()) ++i;
              ++i;
            }
          }
          if (i<visible.size()) ++i;
        }
      }
      std::smatch match;
      if (std::regex_match(visible,match,directive)) {
        check(!continued_comment && !block_comment,"program_include_crossed_multiline_comment");
        const auto kind=match[2].str(), tail=match[3].str();
        if (kind=="include") {
          std::smatch path;
          check(std::regex_match(tail,path,include),"program_unsupported_include_directive");
          if (path[1]=="\"") {
            check(path[3]=="\"" && member_name(path[2].str()),"program_unsupported_relative_include");
            const auto child=(Path(member).parent_path()/path[2].str()).generic_string();
            generated+=expand(child);
            continue;
          }
          check(path[3]==">" && standard(path[2].str()),"program_nonstandard_include");
        } else if (kind=="include_next" || kind=="import") {
          throw std::runtime_error("program_unsupported_include_directive");
        } else if (kind=="pragma" && std::regex_match(tail,once)) {
          pragma_once=true;
          continue;
        }
      }
      generated+=line+"\n";
    }
    active_.erase(member);
    check(!block_comment && generated.size()<=128*1024,"program_materialized_closure_outside_bound");
    if (pragma_once) {
      const auto guard="BRICK_MINER_EXTRACTED_"+sha(member+"\n"+source).substr(0,24);
      return "#ifndef "+guard+"\n#define "+guard+"\n"+generated+"\n#endif\n";
    }
    return generated;
  }
};

void remember(std::set<std::string> &covered,const J &value) {
  if (value.isString() && !value.asString().empty()) covered.insert(normalized(value.asString()));
}

J comparisons(const J &plan,std::set<std::string> &covered) {
  auto catalogs=plan["comparison_catalogs"], result=array();
  check(catalogs.isArray() && catalogs.size()<=32,"Expected bounded comparison catalogs");
  catalogs.append(plan["qualification_baseline"]);
  for (const auto &catalog : catalogs) {
    const Path path=catalog["path"].asString(), raw=path/"bundle/providers/contracts.json";
    check_corpus(path);
    check(catalog==ref(path,digest(path/"manifest.json")),"Program comparison catalog crossed its pin");
    const auto manifest=load(path/"manifest.json");
    check(manifest["files"]["bundle/providers/contracts.json"]==digest(raw),"Program comparison raw bindings changed");
    const auto rows=load(raw)["providers"];
    for (const auto &row : rows)
      for (const auto *key : {"id","effect","call"}) remember(covered,row[key]);
    result.append(object({{"catalog",catalog},{"bindings",rows.size()}}));
  }
  return result;
}

J reviewed_math_contracts(const J &compared) {
  auto groups=object();
  for (const auto &comparison : compared) {
    const auto &catalog=comparison["catalog"];
    const Path root=catalog["path"].asString();
    const auto manifest=load(pinned_projection_input(ref(root/"manifest.json",catalog["sha256"].asString()),manifest_limit));
    const auto &files=manifest["files"];
    const auto &inventory_pin=files["qualified-bindings.json"];
    if (inventory_pin.isNull()) continue;
    const auto inventory=load(pinned_projection_input(ref(root/"qualified-bindings.json",inventory_pin.asString()),
                                                      manifest_limit));
    const auto &records=inventory["records"];
    check(records.isArray() && records.size()<=limit,"Expected bounded qualified contract records");
    for (const auto &record : records) {
      const auto &binding=record["binding"];
      if (binding["qualification"]!="ordinary-emission-tested") continue;
      const auto path=record["contract"].asString();
      check(member_name(path) && digest_value(files[path]),"Qualified contract crossed its catalog manifest");
      const auto proof=ref(root/path,files[path].asString());
      const auto contract=load(pinned_projection_input(proof));
      const auto &interface=contract["interface"], &claims=contract["claims"];
      if (interface["semantic_input"]!="JSON array of bounded math call arguments" ||
          interface["semantic_output"]!="ordered JSON array of native math results" ||
          claims["preconditions"]["status"]!="declared" || claims["postconditions"]["status"]!="observed" ||
          claims["refinements"]["status"]!="observed") continue;
      const auto domain=claims["preconditions"]["detail"].asString();
      if (domain.find("finite normal binary64 values or zero")==domain.npos ||
          domain.find("RNE; numeric result only")==domain.npos) continue;
      const auto &meaning=claims["postconditions"]["detail"];
      if (!meaning.isString() || contract["description"]!=meaning) continue;
      const auto group=RelationalMath::semantic_group(meaning.asString());
      if (group.empty()) continue;
      groups[group].append(object({{"catalog",catalog},{"contract",proof},{"meaning",meaning},
          {"binding",binding["key"]},{"logical_id",binding["logical_id"]}}));
    }
  }
  return groups;
}

void reserve_known(const J &input,std::set<std::string> &covered,cohort::History &history,const J &plan) {
  const auto evidence=load(pinned_projection_input(input,manifest_limit));
  if (evidence.isMember("proposed_worker_batch")) {
    for (const auto &row : evidence["proposed_worker_batch"]) {
      remember(covered,row["group"]);
      remember(covered,row["symbol"]);
    }
  } else if (evidence["schema"]=="unllm.gsl-array-worker-selection/1") {
    for (const auto *key : {"gsl_proposed","cblas_conditional"})
      for (const auto &group : evidence[key].getMemberNames()) {
        remember(covered,J(group));
        remember(covered,evidence[key][group]["symbol"]);
      }
  } else if (evidence["schema"]=="unllm.gsl-cumulative-worker-references/1") {
    for (const auto &group : evidence["operations"].getMemberNames()) {
      remember(covered,J(group));
      const auto &row=evidence["operations"][group];
      remember(covered,row["symbol"]);
    }
  } else if (evidence["schema"]==cohort::schema) {
    history.add(input,plan);
  } else
    throw std::invalid_argument("Unsupported prepared-cohort exclusion format");
}

J witness_cases(const J &reference,const J &archive,const std::string &operation) {
  const auto &source=reference["source"], &cases=reference["cases"];
  check(reference["origin"]=="independent_implementation" || reference["origin"]=="normative_test_corpus",
        "program_missing_independent_reference");
  const auto evidence=load(pinned_projection_input(source,manifest_limit));
  check(source!=archive && source["sha256"]!=archive["sha256"] &&
        evidence["schema"]=="unllm.program-independent-cases/1" && evidence["origin"]==reference["origin"] &&
        dump(evidence["operations"][operation],false)==dump(cases,false) &&
        cases.isArray() && cases.size()>=2 && cases.size()<=32,"program_reference_not_joined_to_independent_cases");
  auto packed=array();
  std::map<std::string,std::string> relations;
  std::set<std::string> outputs;
  for (const auto &row : cases) {
    const auto input=row["input_hex"].asString(), output=row["output_hex"].asString();
    check(row["input_hex"].isString() && row["output_hex"].isString() && row["line"].isUInt() &&
          row["line"].asUInt()>0 && hex(input) && hex(output) && input.size()<=2*limit && output.size()<=2*limit,
          "program_reference_case_outside_bound");
    check(relations.emplace(input,output).second,"program_duplicate_ordered_input");
    outputs.insert(output);
    packed.append(object({{"bytes_hex",input},{"expected",output}}));
  }
  check(outputs.size()>1 && std::ranges::any_of(relations,[](const auto &row) { return row.first!=row.second; }),
        "program_cases_do_not_distinguish_constant_or_identity");
  return packed;
}

bool within_domain(const J &domain,const std::string &input) {
  if (input.size()>2*domain["maximum_bytes"].asUInt()) return false;
  const auto kind=domain["kind"].asString();
  if (kind=="octets") return true;
  if (kind=="ascii") {
    for (std::size_t i=0;i<input.size();i+=2)
      if (input[i]>'7') return false;
    return true;
  }
  return std::ranges::any_of(domain["values"],[&](const auto &value) { return value==input; });
}

J checked_domain(const J &domain,const Files &archive) {
  const auto kind=domain["kind"].asString();
  const auto max=domain["maximum_bytes"].asUInt();
  const auto &source=domain["source"];
  const auto member=source["member"].asString();
  check((kind=="octets" || kind=="ascii" || kind=="finite") && domain["maximum_bytes"].isUInt() &&
        max>0 && max<=limit && archive.contains(member) && source["sha256"]==sha(archive.at(member)) &&
        source["line"].isUInt() && source["line"].asUInt()>0 &&
        source["line"].asUInt()<=1+std::ranges::count(archive.at(member),'\n'),
        "program_input_domain_is_unproved");
  if (kind=="finite") {
    const auto proof=load(pinned_projection_input(domain["complete_domain_proof"]));
    check(proof["schema"]=="unllm.program-input-domain/1" && proof["source"]==source &&
          proof["values"]==domain["values"] && domain["values"].isArray() &&
          !domain["values"].empty() && domain["values"].size()<=256,
          "program_finite_domain_lacks_complete_source_relation");
    std::set<std::string> seen;
    for (const auto &value : domain["values"])
      check(value.isString() && value.asString().size()<=2*max && hex(value.asString()) &&
            seen.insert(value.asString()).second,"program_finite_domain_has_invalid_member");
  }
  return domain;
}

J refusal_case(const J &domain) {
  const auto kind=domain["kind"].asString();
  std::string input;
  if (kind=="ascii") input="ff";
  else if (kind=="finite") {
    while (within_domain(domain,input)) input+="00";
  } else input=std::string(2*(domain["maximum_bytes"].asUInt()+1),'0');
  const auto reason=input.size()>2*limit ? "Input exceeds the qualified file domain" :
                                         "program_input_outside_reviewed_domain";
  check(!within_domain(domain,input),"Program refusal control unexpectedly satisfies its domain");
  return object({{"bytes_hex",input},{"refuse",true},{"refusal_reason",reason}});
}

J boxed_plugin(const std::string &xml,const std::string &member) {
  QXmlStreamReader reader(QByteArray::fromStdString(xml));
  auto result=object({{"member",member},{"sha256",sha(xml)},{"functions",object()}});
  std::string group;
  while (!reader.atEnd()) {
    const auto token=reader.readNext();
    check(token!=QXmlStreamReader::DTD,"Signed plugin descriptor requires a DTD");
    if (reader.isEndElement() && reader.name()==u"service") group.clear();
    if (!reader.isStartElement()) continue;
    const auto attributes=reader.attributes();
    const auto attr=[&](const char *name) { return attributes.value(QLatin1String(name)).toString().toStdString(); };
    if (reader.name()==u"plugin")
      result["plugin_id"]=attr("id");
    else if (reader.name()==u"loader")
      result["loader"]=attr("type");
    else if (reader.name()==u"attribute" && attr("name")=="module_file")
      result["module"]=attr("value");
    else if (reader.name()==u"service" && attr("type")=="function_group")
      group=attr("id");
    else if (reader.name()==u"function" && !group.empty()) {
      const auto name=attr("name");
      check(!name.empty() && !result["functions"].isMember(name),"Repeated or missing published plugin function");
      result["functions"][name]=object({{"line",static_cast<Json::UInt>(reader.lineNumber())},
          {"descriptor",group+"_functions"}});
    }
  }
  check(!reader.hasError(),"Malformed signed program plugin descriptor");
  return result;
}

J attest_host_libraries(J &host,const Path &keyring) {
  const Path cache="/var/cache/pacman/pkg";
  auto source=object();
  std::set<std::string> packages;
  std::map<std::string,Strings> files;
  const auto words=[](const Strings &args) {
    std::istringstream stream(run(args,{.seconds=15,.max_output_bytes=16384}));
    return Strings(std::istream_iterator<std::string>(stream),std::istream_iterator<std::string>());
  };
  for (const auto &soname : host.getMemberNames()) {
    auto &library=host[soname];
    try {
      const auto owner=words({"/usr/bin/pacman","-Qqo","--",library["path"].asString()});
      check(owner.size()==1,"No unique installed package owns the library");
      packages.insert(owner.front());
      files[owner.front()].push_back(soname);
    } catch (const std::exception &) {
      library["package_provenance"]="installed package owner unavailable";
    }
  }
  check(packages.size()<=128,"Boxed host package inventory exceeds its bound");
  for (const auto &[package,libraries] : files) {
    auto &entry=source[package];
    try {
      const auto installed=words({"/usr/bin/pacman","-Q","--",package});
      check(installed.size()==2 && installed[0]==package,"Installed package release cannot be pinned");
      const auto version=installed[1];
      Path archive;
      for (const auto *arch : {"x86_64","x86_64_v3","x86_64_v4","any"}) {
        const auto path=cache/(package+"-"+version+"-"+arch+".pkg.tar.zst");
        if (!fs::is_regular_file(path) || !fs::is_regular_file(path.string()+".sig")) continue;
        check(archive.empty(),"More than one cached signed archive matches the installed release");
        archive=path;
      }
      check(!archive.empty() && fs::canonical(archive)==archive && fs::file_size(archive)<=256*1024*1024,
            "Exact cached signed release is unavailable");
      const Path sig=archive.string()+".sig";
      check(fs::canonical(sig)==sig && fs::file_size(sig)<=1024*1024,"Cached release signature escaped its bound");
      const auto archive_pin=pin(archive), sig_pin=pin(sig);
      const auto signer=verified_signer(archive,sig,keyring);
      const auto metadata=corpus_archive_members(archive,{".PKGINFO"}).at(".PKGINFO");
      check(metadata.find("\npkgname = "+package+"\n")!=metadata.npos &&
            metadata.find("\npkgver = "+version+"\n")!=metadata.npos,"Cached package metadata differs from the installed release");
      entry=object({{"status","signed"},{"version",version},{"archive",archive_pin},{"signature",sig_pin},
          {"signer",signer},{"package_info_sha256",sha(metadata)}});
      for (const auto &name : libraries) {
        auto &library=host[name];
        const auto member=Path(library["path"].asString()).lexically_relative("/").string();
        const auto original=run({"/usr/bin/bsdtar","-xOf",archive,member},
                                {.seconds=20,.max_output_bytes=64*1024*1024});
        library["archive_member"]=member;
        library["package"]=package;
        library["package_provenance"]=library["elf"]["sha256"]==sha(original) ?
            "signed archive bytes match" : "installed bytes differ from signed release";
      }
      check(archive_pin==pin(archive) && sig_pin==pin(sig),"Cached signed release changed during the readback");
    } catch (const std::exception &error) {
      entry=object({{"status","pending"},{"reason",error.what()}});
      for (const auto &name : libraries) host[name]["package_provenance"]="signed release evidence incomplete";
    }
  }
  return source;
}

J certify_relational_math(const J &input,J &runtime) {
  const auto policy=load(pinned_projection_input(input,1024*1024));
  check(policy["schema"]=="unllm.relational-mpfr-reference/1","Unsupported independent math policy");
  const auto keyring=pinned_projection_input(policy["keyring"],8*1024*1024);
  auto host=object();
  for (const auto *soname : {"libmpfr.so.6","libgmp.so.10"}) {
    const auto file=fs::canonical(Path("/usr/lib")/soname);
    const auto artifact=pin(file);
    check(artifact==policy["libraries"][soname],"Pinned independent math library differs");
    host[soname]=object({{"path",file.string()},{"elf",artifact}});
    runtime[std::string("relational-reference-")+soname]=artifact;
  }
  const auto packages=attest_host_libraries(host,keyring);
  for (const auto &entry : host)
    check(entry["package_provenance"]=="signed archive bytes match","Independent math runtime is not source authenticated");
  for (const auto *package : {"mpfr","gmp"})
    for (const auto *field : {"archive","signature","signer","version"})
      check(packages[package][field]==policy["packages"][package][field],"Independent math package crosses its pin");
  const auto archive=Path(packages["mpfr"]["archive"]["path"].asString());
  const auto header=pin("/usr/include/mpfr.h");
  check(header==policy["header"] &&
        sha(corpus_archive_members(archive,{"usr/include/mpfr.h"}).at("usr/include/mpfr.h"))==header["sha256"].asString(),
        "Independent math development header differs from its signed package");
  return object({{"policy",input},{"runtime",host},{"packages",packages},
      {"domain","binary64, normal arguments or zero with magnitude at most 16, real function domain, normal bounded results or zero"},
      {"rounding","MPFR nearest-even, acceptance within two binary64 ULPs; original exact wire observations retained"}});
}

J formula_declaration(std::string_view section) {
  static const std::regex tags("<[^>]+>");
  static const std::regex kind(R"re(<span class="Value_20_Type">([^<]+)</span>)re");
  const auto paragraph=[&](const char *name) {
    const auto label=std::string("class=\"Label\">")+name+":</span>";
    const auto where=section.find(label);
    if (where==section.npos) return std::string{};
    const auto start=where+label.size();
    const auto end=section.find("</p>",start);
    return end!=section.npos && end-start<=4096 ? std::string(section.substr(start,end-start)) : std::string{};
  };
  const auto types=[](const std::string &html) {
    auto result=array();
    for (auto it=std::sregex_iterator(html.begin(),html.end(),kind);it!=std::sregex_iterator();++it)
      result.append(QString::fromStdString((*it)[1].str()).simplified().toStdString());
    return result;
  };
  const auto syntax=paragraph("Syntax"), returns=paragraph("Returns");
  return object({{"syntax",QString::fromStdString(std::regex_replace(syntax,tags,"")).simplified().toStdString()},
      {"parameter_type_tokens",types(syntax)},{"result_type_tokens",types(returns)}});
}

J join_formula_references(J &records,const J &input,const J &archive,const J &standard,
                          const std::string &prefix,const J &headers) {
  if (input.isNull()) return {};
  const auto evidence=load(pinned_projection_input(input,manifest_limit));
  const auto &declarations=evidence["declarations"];
  check(evidence["schema"]=="unllm.program-openformula-discovery/1" &&
        evidence["source_archive_sha256"]==archive["sha256"] && evidence["standard"]["sha256"]==standard["sha256"] &&
        evidence["counts"]["target_executions"]==0 && declarations.isArray() && declarations.size()<=1500,
        "Boxed reference handoff crossed its source or standard");
  for (const auto *asset : {"tool","runtime"})
    (void)pinned_projection_input(evidence["oracle"][asset],manifest_limit);
  std::map<std::tuple<std::string,std::string,std::string>,const J *> by_entry;
  for (const auto &decl : declarations) {
    const auto member=prefix+decl["entry"]["member"].asString();
    const auto key=std::make_tuple(member,decl["registered_name"].asString(),decl["callback"].asString());
    check(digest_value(decl["candidate_id"]) && by_entry.emplace(key,&decl).second,
          "Repeated boxed reference declaration");
  }
  unsigned joined=0, observed=0, declined=0;
  std::set<std::string> supported_names;
  for (auto &row : records) {
    const auto key=std::make_tuple(row["entry"]["member"].asString(),row["meaning"].asString(),row["symbol"].asString());
    const auto known=by_entry.find(key);
    if (known==by_entry.end() || row["status"]!="awaiting_independent_boxed_witnesses_and_runtime") continue;
    const auto &decl=*known->second, &plugin=static_cast<const J &>(row)["plugin_entry"];
    const auto header=prefix+decl["abi_header"]["member"].asString();
    if (decl["callback_mode"]!="boxed_values" || decl["entry"]["sha256"]!=row["entry"]["sha256"] ||
        decl["definition"]["sha256"]!=row["entry"]["sha256"] || prefix+decl["definition"]["member"].asString()!=std::get<0>(key) ||
        decl["definition"]["line"].asUInt()!=row["callback_line"].asUInt() || decl["argument_abi"]!=row["argument_signature"] ||
        !headers.isMember(header) || headers[header]!=decl["abi_header"]["sha256"] ||
        !plugin["elf_sha256"].isString() || plugin["elf_member"]!=decl["runtime_module"] ||
        plugin["descriptor"]!=decl["descriptor_symbol"] || decl["standard"]["line"].asUInt()!=row["normative_line"].asUInt() ||
        decl["standard"]["sha256"]!=standard["sha256"] ||
        normalized(decl["standard"]["operation"].asString())!=normalized(row["meaning"].asString())) {
      row["reference_join"]="source, type or location differs";
      ++declined;
      continue;
    }
    ++joined;
    row["reference_candidate_id"]=decl["candidate_id"];
    row["reference_join"]=decl["disposition"];
    if (decl["disposition"]!="independent_reference_prepared_runtime_and_semantic_review_pending") continue;
    const auto &cases=decl["cases"], &distinguishing=decl["distinguishing_cases"];
    check(decl["reference_status"]=="distinct_same_type_results" &&
          cases.isArray() && cases.size()<=64 && distinguishing.isArray() && distinguishing.size()>=2,
          "Boxed reference declaration lacks bounded distinguishing cases");
    std::set<std::string> witness, arguments, values;
    std::set<Json::ValueType> types;
    for (const auto &trial : cases) {
      check(digest_value(trial["id"]) && trial["arguments"].isArray() && trial["arguments"].size()<=16,
            "Boxed independent witness identity or input shape differs");
      if (!std::ranges::any_of(distinguishing,[&](const auto &id) { return id==trial["id"]; })) continue;
      const auto &expected=trial["expected"];
      check(expected.isDouble() || expected.isBool() || expected.isString(),"Boxed expected witness is not a supported scalar");
      witness.insert(trial["id"].asString());
      arguments.insert(dump(trial["arguments"],false));
      values.insert(dump(expected,false));
      types.insert(expected.isDouble() ? Json::realValue : expected.type());
    }
    check(witness.size()==distinguishing.size() && arguments.size()>=2 && values.size()>=2 && types.size()==1 &&
          supported_names.insert(normalized(row["meaning"].asString())).second,"Boxed distinguishing witness or operation repeated");
    row["distinguishing_cases"]=distinguishing;
    ++observed;
  }
  return object({{"handoff",input},{"oracle",evidence["oracle"]},{"source_counts",evidence["counts"]},
      {"exact_boxed_joins",joined},{"distinct_boxed_reference_groups",observed},{"crosswalk_conflicts",declined},
      {"ordinary_eligible",0}});
}

J glean_gnumeric(const J &registration,const Path &keyring,const std::set<std::string> &covered) {
  const auto packet=load(pinned_projection_input(registration["opportunity"]));
  check(packet["schema"]=="unllm.operator.program-source-scope/1" && packet["project"]=="Gnumeric",
        "Unrecognized boxed program source packet");
  const auto strip=[](const J &value) { return object({{"path",value["path"]},{"sha256",value["sha256"]}}); };
  const auto &archive=packet["source"], &binary=packet["binary"];
  const auto source_file=pinned_projection_input(strip(archive),64*1024*1024);
  const auto bin=pinned_projection_input(strip(binary),64*1024*1024);
  signed_source(binary,keyring,bin);
  const auto build=corpus_archive_members(bin,{".BUILDINFO",".PKGINFO"});
  const auto recipe=bytes(pinned_projection_input(archive["packaging"]));
  check(build.at(".BUILDINFO").find("\npkgbuild_sha256sum = "+sha(recipe)+"\n")!=std::string::npos &&
        recipe.find("sha256sums=('"+archive["sha256"].asString()+"'")!=std::string::npos,
        "Program source and signed package recipe do not join");
  const auto standard=bytes(pinned_projection_input(strip(packet["independent_standard"]),16*1024*1024));
  static const std::regex anchor(R"re(id="(a_6_[0-9_]+_([A-Z][A-Z0-9._]{0,80}))")re");
  static const std::regex tags("<[^>]+>");
  static const std::regex title(R"(^\s*6\.[0-9]+\.[0-9]+\s+([A-Z][A-Z0-9.]*)\s*$)");
  std::map<std::string,J> normative;
  std::size_t previous_heading=0;
  unsigned section_line=1;
  for (std::size_t start=standard.find("<h3");start!=standard.npos;) {
    section_line+=std::count(standard.begin()+previous_heading,standard.begin()+start,'\n');
    previous_heading=start;
    const auto end=standard.find("</h3>",start);
    check(end!=standard.npos,"Unclosed heading in the pinned formula standard");
    const auto heading=standard.substr(start,end-start);
    const auto plain=std::regex_replace(heading,tags,"");
    std::smatch name, location;
    const auto next=standard.find("<h3",end+5);
    if (std::regex_match(plain,name,title) && std::regex_search(heading,location,anchor)) {
      const auto first=end+5;
      const auto last=next==standard.npos ? standard.size() : next;
      auto entry=formula_declaration(std::string_view(standard).substr(first,last-first));
      entry["anchor"]=location[1].str();
      entry["line"]=section_line;
      normative[normalized(name[1].str())]=entry;
    }
    start=next;
  }
  check(!normative.empty(),"The pinned formula standard lacks indexed function headings");
  const auto list=[](const Path &archive) {
    std::istringstream file(run({"/usr/bin/bsdtar","-tf",archive},{.seconds=45,.max_output_bytes=4*1024*1024}));
    Strings names;
    for (std::string name;std::getline(file,name);) names.push_back(name);
    return names;
  };
  static const std::regex unit(R"(gnumeric-[0-9.]+/plugins/fn-[a-z0-9-]+/functions\.c)");
  const auto version=packet["version"].asString();
  const auto source_prefix="gnumeric-"+version+"/", package_prefix="usr/lib/gnumeric/"+version+"/plugins/";
  const auto notice=source_prefix+"COPYING";
  const Strings abi_headers{"src/expr.h","src/func.h","src/position.h","src/value.h","src/workbook.h"};
  std::set<std::string> members;
  for (const auto &name : list(source_file))
    if (std::regex_match(name,unit)) members.insert(name);
  members.insert(notice);
  for (const auto &header : abi_headers) members.insert(source_prefix+header);
  const auto units=corpus_archive_members(source_file,members);
  auto header_pins=object();
  for (const auto &header : abi_headers) header_pins[source_prefix+header]=sha(units.at(source_prefix+header));
  const auto binary_members=list(bin);
  std::set<std::string> descriptors;
  for (const auto &name : binary_members)
    if (name.starts_with(package_prefix+"fn-") && name.ends_with("/plugin.xml")) descriptors.insert(name);
  const auto xmls=corpus_archive_members(bin,descriptors);
  std::map<std::string,J> plugins;
  for (const auto &[name,xml] : xmls)
    plugins.emplace(Path(name).parent_path().filename().string(),boxed_plugin(xml,name));
  static const std::regex call(R"re(\{\s*"([a-zA-Z0-9_.]+)"\s*,\s*("([^"]*)"|NULL)\s*,\s*([A-Za-z0-9_]+)\s*,\s*([A-Za-z0-9_]+)\s*,\s*([A-Za-z0-9_]+))re");
  auto records=array(), counters=object();
  unsigned registered=0, joined=0, boxed=0;
  auto shapes=object();
  for (const auto &[member,data] : units) {
    if (!std::regex_match(member,unit)) continue;
    const auto group=Path(member).parent_path().filename().string();
    check(plugins.contains(group),"Signed source plugin lacks its installed descriptor");
    const auto &plugin=plugins.at(group);
    const auto member_digest=sha(data);
    unsigned line=1;
    auto prior=data.begin();
    for (auto it=std::sregex_iterator(data.begin(),data.end(),call);it!=std::sregex_iterator();++it) {
      const auto &record=*it;
      const auto start=record[0].first;
      line+=static_cast<unsigned>(std::count(prior,start,'\n'));
      prior=start;
      ++registered;
      const auto name=record[1].str(), key=normalized(name), arguments=record[3].str(), symbol=record[5].str();
      const bool standard_name=normative.contains(key);
      const bool has_boxed_value=standard_name && symbol!="NULL";
      joined+=standard_name;
      boxed+=has_boxed_value;
      if (has_boxed_value) {
        static const std::regex scalar("[fbsS]{0,10}");
        static const std::regex optional("[fbsS]{0,10}\\|[fbsS]{1,10}");
        const char *shape=std::regex_match(arguments,scalar) ? "fixed_scalar" :
            std::regex_match(arguments,optional) ? "optional_scalar" : "array_range_or_other";
        shapes[shape]=shapes[shape].asUInt()+1;
      }
      const auto declaration=has_boxed_value ? data.find("\n"+symbol+" (") : std::string::npos;
      const auto body_line=declaration==data.npos ? 0 : 2+std::count(data.begin(),data.begin()+declaration,'\n');
      const auto state=!standard_name ? "missing_normative_definition" :
          !has_boxed_value ? "expression_callback_requires_distinct_profile" :
          covered.contains("openformula_"+key) || covered.contains(normalized(symbol)) ? "known_behavior_overlap" :
          !body_line ? "callback_location_unresolved" : "awaiting_independent_boxed_witnesses_and_runtime";
      counters[state]=counters[state].asUInt()+1;
      const auto location=object({{"member",member},{"sha256",member_digest},{"line",line}});
      auto row=object({{"source","gnumeric"},{"entry",location},{"meaning",name},{"symbol",symbol},
          {"passive_id",sha(dump(array({"unllm.gnumeric-descriptor/1",archive["sha256"],location,name,symbol,arguments}),false))},
          {"argument_signature",arguments},{"callback_line",body_line},{"status",state}});
      if (standard_name) {
        row["normative_anchor"]=normative.at(key)["anchor"];
        row["normative_line"]=normative.at(key)["line"];
        row["normative_declaration"]=normative.at(key);
      }
      if (plugin["functions"].isMember(name)) {
        row["plugin_entry"]=plugin["functions"][name];
        for (const auto *property : {"member","sha256","plugin_id","loader"})
          row["plugin_entry"][property]=plugin[property];
        const auto module=plugin["module"].asString();
        if (std::regex_match(module,std::regex("[A-Za-z0-9_-]+")))
          row["plugin_entry"]["elf_member"]=package_prefix+group+"/"+module+".so";
      }
      if (standard_name && covered.contains(key)) row["same_name_catalog_entry"]="semantic_overlap_unproved";
      records.append(row);
    }
  }
  check(registered>0 && joined>0 && boxed>0,"The signed Gnumeric descriptor census is empty");

  const auto scratch_pattern=runs/"v5-boxed-elf-preflight-XXXXXX";
  check_corpus(scratch_pattern);
  QTemporaryDir scratch(QString::fromStdString(scratch_pattern.string()));
  check(scratch.isValid(),"Cannot allocate signed boxed program ELF readback");
  const Path work=scratch.path().toStdString();
  auto elfs=object(), dependencies=object();
  std::set<std::string> unavailable, needed_names;
  static const std::regex needed(R"(.*\(NEEDED\).*\[([A-Za-z0-9_.+-]+)\].*)");
  static const std::regex soname(R"(.*\(SONAME\).*\[([A-Za-z0-9_.+-]+)\].*)");
  const auto elf=[&](const Path &file) {
    std::istringstream dynamic(run({"/usr/bin/readelf","--dynamic","--wide",file},
                                  {.seconds=10,.max_output_bytes=262144}));
    auto result=object({{"sha256",digest(file)},{"needed",array()}});
    for (std::string line;std::getline(dynamic,line);) {
      std::smatch match;
      if (std::regex_match(line,match,needed)) {
        result["needed"].append(match[1].str());
        needed_names.insert(match[1].str());
      } else if (std::regex_match(line,match,soname))
        result["soname"]=match[1].str();
    }
    return result;
  };
  const auto extract_elf=[&](const Path &input,const std::string &name,bool include_exports=false) -> J {
    const auto raw=run({"/usr/bin/bsdtar","-xOf",input,name},{.seconds=35,.max_output_bytes=16*1024*1024});
    if (!raw.starts_with("\x7f" "ELF")) return {};
    save(work/"payload",raw);
    auto proof=elf(work/"payload");
    if (include_exports) {
      std::istringstream symbols(run({"/usr/bin/readelf","--dyn-syms","--wide",work/"payload"},
                                     {.seconds=10,.max_output_bytes=2*1024*1024}));
      static const std::regex exported(R"(^\s*[0-9]+:\s+\S+\s+[0-9]+\s+(FUNC|OBJECT)\s+GLOBAL\s+DEFAULT\s+[0-9]+\s+([A-Za-z_][A-Za-z0-9_]*)$)");
      auto exports=array();
      for (std::string line;std::getline(symbols,line);) {
        std::smatch match;
        if (!std::regex_match(line,match,exported)) continue;
        const auto name=match[2].str();
        if (name.ends_with("_functions") || name.starts_with("gnm_") || name.starts_with("value_") ||
            name.starts_with("eval_pos_") || name.starts_with("workbook_"))
          exports.append(name);
      }
      proof["exports"]=exports;
    }
    return proof;
  };
  for (const auto &name : binary_members) {
    if (name!="usr/bin/ssconvert" && !std::regex_match(name,std::regex(R"(usr/lib/libspreadsheet-[0-9.]+\.so(\.[0-9.]+)?)")) &&
        !std::regex_match(name,std::regex(R"(usr/lib/gnumeric/[0-9.]+/plugins/fn-[a-z0-9-]+/[^/]+\.so)")))
      continue;
    const auto proof=extract_elf(bin,name,true);
    if (proof.isObject()) {
      elfs[name]=proof;
      if (proof["soname"].isString())
        dependencies[proof["soname"].asString()]=object({{"archive",strip(binary)},{"member",name},{"elf",proof}});
    }
  }
  check(elfs.size()>1,"Signed Gnumeric packet lacks spreadsheet loader and callback modules");
  unsigned registered_modules=0, boxed_modules=0;
  for (auto &row : records) {
    const auto &registration=static_cast<const J &>(row)["plugin_entry"];
    const auto module=registration["elf_member"].asString();
    const auto descriptor=registration["descriptor"].asString();
    if (module.empty() || descriptor.empty() || !elfs.isMember(module)) continue;
    const auto &proof=static_cast<const J &>(elfs)[module];
    const auto &exports=proof["exports"];
    if (!std::ranges::any_of(exports,[&](const auto &symbol) { return symbol==descriptor; })) continue;
    row["plugin_entry"]["elf_sha256"]=proof["sha256"];
    ++registered_modules;
    boxed_modules+=row["status"]=="awaiting_independent_boxed_witnesses_and_runtime";
  }
  check(registration["dependency_archives"].size()<=16,"Too many passive boxed runtime packages");
  for (const auto &pkg : registration["dependency_archives"]) {
    const auto input=archive_input(pkg["archive"],64*1024*1024);
    signed_source(pkg,keyring,input);
    for (const auto &name : list(input)) {
      if (!std::regex_match(name,std::regex(R"(usr/lib/[^/]+\.so\.[0-9]+(\.[0-9]+)+)"))) continue;
      const auto proof=extract_elf(input,name);
      if (proof["soname"].isString())
        dependencies[proof["soname"].asString()]=object({{"archive",pkg["archive"]},{"member",name},{"elf",proof}});
    }
  }
  auto host=object();
  std::set<std::string> seen;
  while (!needed_names.empty()) {
    const auto name=*needed_names.begin();
    needed_names.erase(needed_names.begin());
    if (!seen.insert(name).second || dependencies.isMember(name)) continue;
    check(seen.size()<=256,"Boxed runtime dependency census exceeds passive bound");
    const auto local=Path("/usr/lib")/name;
    if (!fs::exists(local)) {
      unavailable.insert(name);
      continue;
    }
    const auto path=fs::canonical(local);
    check(path.parent_path()=="/usr/lib" && fs::is_regular_file(path),"Boxed host library escaped its support directory");
    const auto proof=elf(path);
    check(proof["soname"]==name,"Boxed host dependency SONAME differs");
    host[name]=object({{"path",path.string()},{"elf",proof},{"package_provenance","pending signed archive join"}});
  }
  const auto host_packages=attest_host_libraries(host,keyring);
  const auto signed_host=std::ranges::count_if(host,[](const auto &library) {
    return library["package_provenance"]=="signed archive bytes match";
  });
  const auto references=join_formula_references(records,registration["reference_handoff"],archive,
                                                packet["independent_standard"],source_prefix,header_pins);
  const auto counts=object({{"registered_callbacks",registered},{"normative_name_joins",joined},
      {"boxed_value_callbacks",boxed},{"normative_anchors",static_cast<unsigned>(normative.size())},
      {"signed_module_joins",registered_modules},{"boxed_signed_module_joins",boxed_modules},
      {"argument_signature_classes",shapes},{"materialized",0},{"eligible",0},{"dispositions",counters}});
  const auto report=object({{"id","gnumeric"},{"scope","Passive boxed program source discovery"},
      {"authority_input",registration["opportunity"]},{"source_archive",strip(archive)},{"signed_binary",strip(binary)},
      {"independent_standard",strip(packet["independent_standard"])},{"notice_member",notice},{"notice_sha256",sha(units.at(notice))},
      {"counts",counts},{"abi_header_pins",header_pins},{"elf_members",elfs},
      {"signed_dependency_members",dependencies},{"host_dependencies",host},
      {"host_packages",host_packages},{"host_package_matches",static_cast<unsigned>(signed_host)},
      {"formula_references",references},
      {"host_unavailable_needed",string_array(Strings(unavailable.begin(),unavailable.end()))},
      {"candidate_attempts",0}});
  return object({{"report",report},{"records",records}});
}

J program_source_census(const J &input,std::set<std::string> &source_ids) {
  const auto evidence=load(pinned_projection_input(input,manifest_limit));
  const auto &sources=evidence["sources"], &rows=evidence["candidates"], &census=evidence["counts"];
  check(evidence["schema"]=="unllm.program-source-evidence/1" &&
        sources.isArray() && sources.size()<=64 && rows.isArray() && rows.size()<=10000 &&
        census["projects"].asUInt()==sources.size() && census["candidates"].asUInt()==rows.size() &&
        census["executed_targets"]==0,"Unverified source-side program census");
  std::set<std::string> local, candidate_ids;
  for (const auto &source : sources) {
    const auto id=source["source_id"].asString();
    check(!id.empty() && local.insert(id).second && source_ids.insert(id).second,
          "Repeated project in frozen program census");
    (void)archive_input(source["archive"],512*1024*1024);
  }
  auto dispositions=array(), counts=object();
  for (const auto &decl : rows) {
    const auto source=decl["source_id"].asString(), id=decl["candidate_id"].asString();
    const auto status=decl["disposition"]=="reference_ready" ? "needs_execution_adapter" : decl["disposition"].asString();
    check(local.contains(source) && digest_value(decl["candidate_id"]) && candidate_ids.insert(id).second &&
          !status.empty(),"Unjoined program candidate in frozen census");
    counts[status]=counts[status].asUInt()+1;
    dispositions.append(object({{"source",source},{"passive_id",id},{"entry",decl["definition"]},
        {"meaning",decl["operation_group"]},{"status",status},{"detail",decl["reason"]},{"route",decl["route"]}}));
  }
  return object({{"report",object({{"id","program_source_census"},{"importer_evidence",input},
      {"scope","Independent passive source and witness intake"},{"counts",census},{"dispositions",counts}})},
      {"records",dispositions}});
}

Files corpus_archive_members_bounded(const Path &path,const std::set<std::string> &wanted,
                                     std::size_t max_member,std::size_t max_total);

std::string_view trim_sql_line(std::string_view value) {
  const auto begin=value.find_first_not_of(" \t\r");
  if (begin==value.npos) return {};
  return value.substr(begin,value.find_last_not_of(" \t\r")-begin+1);
}

void verify_sql_test_cell(const Strings &lines,const J &origin) {
  const auto &source=origin["source"];
  const auto first_sql=source["at"]["line"].asUInt()-1;
  check(first_sql>0 && first_sql<lines.size() && source["header"].asString()==trim_sql_line(lines[first_sql-1]),
        "Relational test header crossed its signed line: "+source["at"]["member"].asString());
  std::istringstream header(lines[first_sql-1]);
  std::string command, format;
  header>>command>>format;
  const auto result_row=source["sql_result_row"].asUInt(), column=source["sql_result_column"].asUInt();
  check(command=="query" && source["sql_result_row"].isUInt() && source["sql_result_column"].isUInt() &&
        column<format.size() && origin["slt_type"]==format.substr(column,1),
        "Relational case exceeds its signed output columns");
  auto position=first_sql;
  std::string sql;
  for (;position<lines.size() && !lines[position].empty() && trim_sql_line(lines[position])!="----";++position) {
    if (!sql.empty()) sql+='\n';
    sql+=lines[position];
    check(sql.size()<=32768,"Relational signed query exceeds bound");
  }
  check(position<lines.size() && trim_sql_line(lines[position])=="----" &&
        source["sql"]==sql,"Relational case query differs from the cited source");
  const auto first=++position;
  bool tabular=false;
  for (;position<lines.size() && !lines[position].empty();++position)
    tabular|=lines[position].find('\t')!=std::string::npos;
  const auto expected=origin["signed_output_spelling"].asString();
  if (tabular) {
    check(result_row<position-first,"Relational case row is outside its signed result");
    std::string_view line=lines[first+result_row];
    for (unsigned i=0;i<column;++i) {
      const auto tab=line.find('\t');
      check(tab!=line.npos,"Relational case column is outside its signed result");
      line.remove_prefix(tab+1);
    }
    check(expected==line.substr(0,line.find('\t')),"Relational signed test cell differs");
    return;
  }
  const auto offset=static_cast<std::size_t>(result_row)*format.size()+column;
  check(offset<position-first && expected==lines[first+offset],"Relational signed test cell differs");
}

std::map<std::string,J> relational_reference(const J &pin,const J &source,const Path &archive) {
  std::map<std::string,J> fragments;
  if (pin.isNull()) return fragments;
  const auto proof=load(pinned_projection_input(pin,manifest_limit));
  const auto &identity=proof["source"], &independent=proof["independent"], &rows=proof["declarations"];
  check(proof["schema"]=="unllm.native-file-program-source/1" && identity["package"]==source["release"]["package"] &&
        identity["version"]==source["release"]["version"] && identity["archive"]==source["archive"]["artifact"] &&
        identity["binary"]==source["binary"]["artifact"] && identity["recipe"]==source["recipe"]["artifact"] &&
        identity["signature"]==source["signature"] && identity["keyring"]==source["keyring"] &&
        identity["signer"]==source["signer"] && independent["candidate_executions"]==0 &&
        independent["kind"]=="authenticated_upstream_sqllogictest_literal_results" && rows.isArray() &&
        rows.size()<=4096,"Relational reference differs from its source or passive scope");
  const auto suite=load(pinned_projection_input(independent["suite_members"],manifest_limit));
  (void)pinned_projection_input(independent["tool"],32*1024*1024);
  (void)pinned_projection_input(independent["plan"],manifest_limit);
  std::map<std::string,J> suite_members;
  for (const auto &member : suite) {
    const auto name=member["member"].asString();
    check(member_name(name) && digest_value(member["sha256"]) && suite_members.emplace(name,member).second,
          "Relational reference suite repeats or crosses a member");
  }
  std::set<std::string> row_ids, wanted;
  std::map<std::string,J> expected_by_member;
  for (const auto &row : rows) {
    const auto &id=row["identity"], &claim=row["claim"];
    const auto name=id["canonical_id"].asString();
    check(!name.empty() && row_ids.insert(name).second && id["metadata"].isObject() &&
          digest_value(id["closure_sha256"]),"Relational reference repeats its source identity");
    const auto slot=dump(id["metadata"],false);
    auto joined=array();
    unsigned observations=0;
    for (const auto &test : row["cases"]) {
      const auto inputs=load(pinned_projection_input(test["input"]));
      check(inputs["schema"]=="unllm.standard-arguments/1" && inputs["rows"].isArray() &&
            inputs["rows"].size()<=128,"Relational reference has invalid file inputs");
      if (test["kind"]=="refusal") {
        check(test["destination"]=="absent_or_unchanged" &&
              test["origin"]=="transport_control_not_upstream_error","Relational refusal claims unsupported authority");
        continue;
      }
      const auto expected=load(pinned_projection_input(test["expected"]));
      const auto ledger=load(pinned_projection_input(test["join"]));
      check(test["kind"]=="positive" && expected["schema"]=="unllm.standard-results/1" &&
            ledger.isArray() && !ledger.empty() && expected["rows"].isArray() &&
            ledger.size()==inputs["rows"].size() && ledger.size()==expected["rows"].size(),
            "Relational reference has unmatched input, output or case rows");
      std::set<std::string> ids;
      for (Json::ArrayIndex i=0;i<ledger.size();++i) {
        const auto &entry=ledger[i], &origin=entry["origin"], &at=origin["source"]["at"];
        const auto member=at["member"].asString();
        const auto s=suite_members.find(member);
        check(s!=suite_members.end() && at["sha256"]==s->second["sha256"] &&
              origin["source"]["partition"]==s->second["partition"] &&
              at["line"].isUInt() && at["line"].asUInt()>0 &&
              entry["id"].isString() && ids.insert(entry["id"].asString()).second &&
              entry["id"]==inputs["rows"][i]["id"] && entry["arguments"]==inputs["rows"][i]["arguments"] &&
              inputs["rows"][i]["arguments"].size()==claim["domain"]["arity"].asUInt() &&
              entry["id"]==expected["rows"][i]["id"] &&
              array({entry["expected"]})==expected["rows"][i]["values"],
              "Relational reference case crossed signed origin, arity or answer");
        wanted.insert(member);
        if (!expected_by_member.contains(member)) expected_by_member.emplace(member,array());
        expected_by_member.at(member).append(origin);
      }
      observations+=ledger.size();
      joined.append(test);
    }
    if (!fragments.contains(slot)) fragments.emplace(slot,array());
    fragments.at(slot).append(object({{"identity",id},{"claim",claim},
        {"upstream_disposition",row["disposition"]},{"positive_cases",joined},{"observations",observations}}));
  }
  if (wanted.empty()) return fragments;
  const auto contents=corpus_archive_members(archive,wanted,2*1024*1024);
  for (const auto &[member,origins] : expected_by_member) {
    const auto &content=contents.at(member);
    check(suite_members.at(member)["sha256"]==sha(content),"Relational signed test bytes differ: "+member);
    std::vector<std::string> lines;
    std::istringstream input(content);
    for (std::string line;std::getline(input,line);) {
      if (!line.empty() && line.back()=='\r') line.pop_back();
      lines.push_back(line);
    }
    for (const auto &origin : origins) verify_sql_test_cell(lines,origin);
  }
  return fragments;
}

std::map<std::string,J> relational_materialization(const J &input,const J &census_pin,
    const std::string &package,const J &source,const Path &binary) {
  std::map<std::string,J> by_name;
  if (input.isNull()) return by_name;
  const auto manifest=load(pinned_projection_input(input,manifest_limit));
  const auto &projects=manifest["projects"];
  check(manifest["schema"]=="unllm.native-sql-materialization/1" && manifest["census"]==census_pin &&
        manifest["qualification_credit"]==0 && projects.isArray() && projects.size()==1 &&
        projects[0]["package"]==package && projects[0]["source"]==source,
        "Relational materialization crossed its census or signed source");
  const auto plan=load(pinned_projection_input(manifest["plan"]));
  const auto &parts=projects[0]["parts"], &library=projects[0]["runtime"];
  const auto name="lib"+package+".so";
  const auto file=pinned_projection_input(library,64*1024*1024);
  const auto sdk=corpus_archive_members_bounded(binary,{"usr/lib/"+name},64*1024*1024,64*1024*1024);
  check(file.filename()==name && library["sha256"]==sha(sdk.at("usr/lib/"+name)) &&
        plan["schema"]=="unllm.materialize-native-relational/1" && plan["census"]==census_pin &&
        parts.isArray() && !parts.empty() && parts.size()<=plan["budget"].asUInt() && parts.size()<=1024,
        "Relational materialization runtime or build plan differs from its source");
  const auto symbols=run({"/usr/bin/nm","-D","--defined-only",file},{.seconds=12,.max_output_bytes=16*1024*1024});
  static const std::regex identifier("[A-Za-z_][A-Za-z_0-9]*");
  std::set<std::string> ids;
  for (const auto &part : parts) {
    const auto &d=part["declaration"];
    const auto klass=d["class"].asString(), method=d["method"].asString();
    check(std::regex_match(klass,identifier) && (method=="GetFunction" || method=="GetFunctions") &&
          digest_value(part["id"]) && ids.insert(part["id"].asString()).second &&
          part["runtime"]==object({{name,library}}) && part["candidate_executions"]==0,
          "Relational materialization crossed the declaration or repeats a part");
    const auto symbol="_ZN6duckdb"+std::to_string(klass.size())+klass+
        std::to_string(method.size())+method+"Ev";
    const auto service=pinned_projection_input(part["service"],32*1024*1024);
    const auto imports=run({"/usr/bin/nm","-D","--undefined-only",service},{.seconds=5,.max_output_bytes=65536});
    const auto exports=run({"/usr/bin/nm","-D","--defined-only",service},{.seconds=5,.max_output_bytes=65536});
    check(service.filename()=="part.so" && part["elf_symbol"]==symbol &&
          imports.find(" U "+symbol+"\n")!=imports.npos && symbols.find(" T "+symbol+"\n")!=symbols.npos &&
          exports.find(" T unllm_standard_file_1\n")!=exports.npos &&
          by_name.emplace(part["name"].asString(),part).second,
          "Relational materialization does not call its pinned factory");
  }
  return by_name;
}

std::pair<Path,Path> signed_relational_release(const J &registry_pin,const J &source,
                                             const std::string &package,const Path &keyring) {
  const auto registry=load(pinned_projection_input(registry_pin,manifest_limit));
  unsigned matches=0;
  for (const auto &p : registry["projects"])
    if (p["row"]["package"]==package && p["source"]==source) ++matches;
  const auto algorithm=source["archive"]["algorithm"].asString();
  check(matches==1 && source["release"]["package"]==package && source["keyring"]==pin(keyring) &&
        (algorithm=="sha512" || algorithm=="b2"),"Relational source crosses the signed release");
  const auto binary=archive_input(source["binary"]["artifact"],128*1024*1024);
  const auto archive=archive_input(source["archive"]["artifact"],512*1024*1024);
  const auto recipe=bytes(pinned_projection_input(source["recipe"]["artifact"],1024*1024));
  signed_source(source,keyring,binary);
  const auto build=corpus_archive_members(binary,{".BUILDINFO",".PKGINFO"});
  const auto version=source["release"]["version"].asString();
  const auto &pkginfo=build.at(".PKGINFO");
  const auto expected=source["archive"]["expected"].asString();
  const auto checksum=run({"/usr/bin/"+algorithm+"sum",archive},{.seconds=30,.max_output_bytes=4096});
  check(!version.empty() && pkginfo.find("pkgname = "+package+"\n")!=std::string::npos &&
        pkginfo.find("pkgver = "+version+"\n")!=std::string::npos &&
        build.at(".BUILDINFO").find("\npkgbuild_sha256sum = "+sha(recipe)+"\n")!=std::string::npos &&
        expected.size()==128 && hex(expected) && recipe.find("'"+expected+"'")!=std::string::npos &&
        checksum.starts_with(expected+" "),"Relational distribution recipe or source checksum differs");
  return {binary,archive};
}

using RelationalIndex=std::map<std::string,J>;

RelationalIndex duckdb_original(const J &pin,const J &source) {
  RelationalIndex by_member;
  if (pin.isNull()) return by_member;
  const auto report=load(pinned_projection_input(pin,manifest_limit));
  const auto &registry=report["registry"], &original=report["independent"];
  check(report["schema"]=="unllm.native-file-program-source/1" &&
        report["candidate_executions"]==0 && report["qualification_credit"]==0 &&
        report["source"]["package"]=="duckdb" && report["source"]["version"]==source["release"]["version"] &&
        report["source"]["archive"]["sha256"]==source["archive"]["artifact"]["sha256"] &&
        report["source"]["binary"]["sha256"]==source["binary"]["artifact"]["sha256"] &&
        report["source"]["signer"]==source["signer"] &&
        original["primary"]=="original_full_signed_duckdb_application_same_program_differential_reference" &&
        report["declarations"].isArray() && report["declarations"].size()<=4096,
        "DuckDB original-engine report crosses its signed release");
  for (const auto key : {"engine","plan","catalog","producer","worker"})
    (void)pinned_projection_input(original[key],64*1024*1024);
  (void)pinned_projection_input(registry["parts"],manifest_limit);
  std::set<std::string> profiles;
  for (const auto &row : report["declarations"]) {
    const auto &id=row["identity"];
    const auto key=dump(id["metadata"],false);
    check(id["metadata"].isObject() && digest_value(id["profile_id"]) &&
          profiles.insert(id["profile_id"].asString()).second,"Duplicate or incomplete DuckDB original-engine profile");
    if (!by_member.contains(key)) by_member.emplace(key,array());
    by_member.at(key).append(row);
  }
  return by_member;
}

J duckdb_contract(const J &part,const J &claim,const J &types,const J &result,const J &origin) {
  const auto &impl=part["implementation"];
  const auto name=part["name"].asString();
  const auto kind=part["metadata"]["type"].asString().starts_with("aggregate_") ? "aggregate" : "scalar";
  auto description=part["metadata"]["description"].asString();
  if (description.empty()) description="Signed DuckDB "+name+" "+kind+" function.";
  return object({{"name",name},{"family",name},{"kind",kind},{"description",description},
      {"input_types",types},{"output_type",result},{"argument_roles",claim["argument_roles"]},
      {"domain",claim["domain"]},{"notice_members",array({"LICENSE"})},{"origin",origin},
      {"definition",object({{"symbol",part["elf_symbol"]},{"member",impl["file"]},
        {"member_sha256",impl["sha256"]},{"line",impl["line"]}})}});
}

J duckdb_signed_trial(const J &source,const J &part,const J &fragment,const J &pin) {
  const auto &claim=fragment["claim"];
  if (fragment["upstream_disposition"]!="prepared_upstream_scalar_source_fragment")
    return object({{"status","duckdb_signed_signature_pending"},{"reference_disposition",fragment["upstream_disposition"]}});
  const auto &signature=fragment["identity"]["signature"];
  check(signature["arguments"]==claim["input_types"] && signature["result"]==claim["result_type"] &&
        signature["requires_bind_callback"]==false &&
        signature["at"]["member"]==part["implementation"]["file"] &&
        signature["at"]["sha256"]==part["implementation"]["sha256"],
        "DuckDB signed literal crossed its static callable signature");
  if (claim["argument_roles"].size()!=claim["input_types"].size())
    return object({{"status","relational_argument_roles_pending"},{"reference_identity",fragment["identity"]}});
  auto observations=array();
  for (const auto &test : fragment["positive_cases"]) {
    const auto ledger=load(pinned_projection_input(test["join"]));
    for (const auto &row : ledger)
      observations.append(relational_observation(row["arguments"],row["expected"],
          object({{"kind","signed_upstream_literal"},{"independent_assertion",true},{"reference",test["join"]},
            {"row",row["id"]}})));
  }
  return relational_trial(source,part,duckdb_contract(part,claim,claim["input_types"],claim["result_type"],
      object({{"reference",pin},{"identity",fragment["identity"]}})),observations);
}

J duckdb_original_trial(const J &source,const J &part,const J &profile,const J &pin,bool standard_reference,
                         RelationalMath *math) {
  const auto &id=profile["identity"], &links=profile["native_materialization_links"], &claim=profile["claim"];
  check(id["native_part_id"]==part["id"] && id["symbol"]==part["elf_symbol"] &&
        id["implementation"]==part["implementation"] && id["member"]==part["declaration"]["member"] &&
        id["member_sha256"]==part["declaration"]["sha256"] && id["line"]==part["declaration"]["line"] &&
        links["service"]["sha256"]==part["service"]["sha256"] &&
        links["runtime"]["libduckdb.so"]["sha256"]==part["runtime"]["libduckdb.so"]["sha256"] &&
        claim["registered_name"]==part["name"],"DuckDB original-engine case crosses its factory or linked runtime");
  if (profile["status"]!="prepared_original_sql_reference_needs_native_qualification")
    return object({{"status",profile["status"]},{"reference_profile",id["profile_id"]}});
  if (!claim["alias_of"].isNull())
    return object({{"status","relational_reference_overlap_hold"},{"overlap",claim["alias_of"]}});
  if (profile["measurements"]["evidence_conflicts"].asUInt()>0)
    return object({{"status","relational_reference_counterexample"},{"reference_profile",id["profile_id"]}});
  auto measured=array(), independently_checked=array(), result_types=array(), disagreements=array();
  const auto meaning=part["metadata"]["description"].asString();
  const auto &types=claim["declared_type_signature"], &result=claim["published_result_type"];
  const bool supplement=standard_reference && profile["measurements"]["independent_rules_agreed"].asUInt()==0 &&
      profile["measurements"]["separate_portable_sql_agreed"].asUInt()==0;
  const auto kind=part["metadata"]["type"].asString().starts_with("aggregate_") ? "aggregate" : "scalar";
  std::set<std::string> bound_types;
  J semantic_group;
  unsigned mpfr_rows=0;
  for (const auto &test : profile["cases"]) {
    if (test["kind"]!="positive") continue;
    const auto input=load(pinned_projection_input(test["input"]));
    const auto expected=load(pinned_projection_input(test["expected"]));
    const auto results=load(pinned_projection_input(test["join"]));
    auto observations=array();
    for (const auto &row : results) {
      if (row["status"]!="typed_and_natural_original_agree") continue;
      const auto &typed=row["typed_original"], &natural=row["natural_original"];
      check(typed["id"]==row["id"] && natural["id"]==row["id"] && typed["status"]=="value" &&
            natural["status"]=="value" && typed["result_type"].isString() &&
            natural["result_type"]==typed["result_type"] && dump(typed["value"],false)==dump(natural["value"],false),
            "DuckDB original-engine observation changed its selected type or result: "+id["profile_id"].asString());
      bound_types.insert(typed["result_type"].asString());
      observations.append(object({{"id",row["id"]},{"arguments",row["arguments"]},{"value",typed["value"]}}));
      const auto &model=row["independent_reference"], &portable=row["separate_portable_sql_reference"];
      const bool checked_model=model["agrees"]==true && dump(model["value"],false)==dump(typed["value"],false);
      const bool checked_portable=portable["agrees"]==true && dump(portable["value"],false)==dump(typed["value"],false);
      if ((model["agrees"]==true && !checked_model) || (portable["agrees"]==true && !checked_portable))
        return object({{"status","relational_reference_counterexample"},{"reference_profile",id["profile_id"]}});
      measured.append(relational_observation(row["arguments"],typed["value"],
          object({{"kind",checked_model ? "independent_specification_model" :
              checked_portable ? "separate_portable_sql" : "same_program_original_engine"},
            {"independent_assertion",checked_model || checked_portable},{"reference",test["join"]},{"row",row["id"]}})));
      if (supplement && typed["result_type"]==result) {
        const auto numeric=math && std::string_view(kind)=="scalar" ?
            math->compare(types,result,meaning,row["arguments"],typed["value"]) : J{};
        const auto proof=numeric.isNull() ? duckdb_reference_value(types,result,kind,meaning,row["arguments"]) : numeric;
        if (proof.isNull()) continue;
        if (proof.isMember("semantic_group")) {
          check(semantic_group.isNull() || semantic_group==proof["semantic_group"],
                "DuckDB reference changed its documented semantic group");
          semantic_group=proof["semantic_group"];
        }
        if (!(numeric.isNull() ? same_reference_value(proof["value"],typed["value"]) : numeric["agrees"].asBool())) {
          disagreements.append(object({{"row",row["id"]},{"arguments",row["arguments"]},{"expected",proof},
                                       {"original_value",typed["value"]},{"reference",test["join"]}}));
          continue;
        }
        auto provenance=object({
            {"kind",numeric.isNull() ? "independent_signed_meaning_rule" : "independent_mpfr_elementary"},
            {"independent_assertion",true},{"policy",relational_reference_policy},
            {"rule",proof["rule"]},{"reference",test["join"]},{"row",row["id"]}});
        if (!numeric.isNull()) provenance["independent_expected"]=numeric["value"];
        independently_checked.append(relational_observation(row["arguments"],typed["value"],provenance));
        mpfr_rows+=!numeric.isNull();
      }
    }
    check(relational_file_cases(input,expected,observations),"DuckDB original-engine values cross the file evidence");
  }
  if (bound_types.size()>1 || (!bound_types.empty() && *bound_types.begin()!=claim["published_result_type"].asString())) {
    for (const auto &type : bound_types) result_types.append(type);
    return object({{"status","duckdb_bound_result_type_review_pending"},{"reference_profile",id["profile_id"]},
                   {"declared_result_type",claim["published_result_type"]},{"observed_result_types",result_types}});
  }
  if (!disagreements.empty())
    return object({{"status","relational_standard_rule_counterexample"},{"reference_profile",id["profile_id"]},
                   {"counterexamples",disagreements}});
  auto origin=object({{"reference",pin},{"identity",id}});
  if (independently_checked.size()>=3) {
    origin["independent_rule_review"]=object({{"policy",relational_reference_policy},{"source_meaning",meaning},
        {"checked_rows",independently_checked.size()},{"unproved_rows",measured.size()-independently_checked.size()},
        {"scope","only pinned rows in the model's common domain"}});
    if (!semantic_group.isNull()) origin["independent_rule_review"]["semantic_group"]=semantic_group;
    if (mpfr_rows) origin["independent_rule_review"]["mpfr_rows"]=mpfr_rows;
    measured=std::move(independently_checked);
  }
  return relational_trial(source,part,duckdb_contract(part,claim,types,result,origin),measured);
}

J relational_source_census(const J &registration,const Path &keyring,bool enroll,bool standard_reference,
                           RelationalMath *math) {
  const auto &input=registration["manifest"], &materialization=registration["materialization"],
      &reference=registration["source_reference"];
  const auto package=registration["package"].asString();
  const auto evidence=load(pinned_projection_input(input,manifest_limit));
  const auto &projects=evidence["projects"];
  check(evidence["schema"]=="unllm.native-relational-program-census/1" &&
        evidence["candidate_executions"]==0 && evidence["catalog_additions"]==0 &&
        projects.isArray() && projects.size()==1 && projects[0]["package"]==package,
        "Invalid passive relational source census");
  const auto &project=projects[0], &source=project["source"], &declarations=project["declarations"];
  check(source["archive_root"]=="" && declarations.isArray() && !declarations.empty() && declarations.size()<=4096,
        "Relational census exceeds its archive or declaration scope");
  const auto [binary,archive]=signed_relational_release(evidence["discovery"],source,package,keyring);
  std::set<std::string> wanted{"LICENSE"};
  for (const auto &row : declarations) {
    wanted.insert(row["source"]["member"].asString());
    wanted.insert(row["declaration"]["member"].asString());
    if (!row["implementation"].isNull()) wanted.insert(row["implementation"]["file"].asString());
  }
  check(std::ranges::all_of(wanted,member_name),"Invalid relational source member name");
  const auto contents=corpus_archive_members(archive,wanted,2*1024*1024);
  const auto parts=relational_materialization(materialization,input,package,source,binary);
  const auto references=relational_reference(reference,source,archive);
  const auto original=enroll ? duckdb_original(registration["original_reference"],source) : RelationalIndex{};
  std::map<std::string,J> metadata;
  std::map<std::string,std::string> digest_by_member;
  for (const auto &[name,content] : contents) digest_by_member.emplace(name,sha(content));
  const auto exact_member=[&](const J &site,const char *member_key) -> const std::string & {
    const auto name=site[member_key].asString();
    check(site["sha256"]==digest_by_member.at(name),"Relational source member digest differs: "+name);
    return contents.at(name);
  };
  const auto exact_line=[](const std::string &content,const J &number,const std::string &expected_text) {
    check(number.isUInt() && number.asUInt()>0 && !expected_text.empty(),"Invalid relational source line");
    std::istringstream lines(content);
    std::string line;
    for (unsigned i=0;i<number.asUInt();++i)
      check(static_cast<bool>(std::getline(lines,line)),"Relational source line is outside its member");
    check(line.find(expected_text)!=std::string::npos,"Relational cited declaration or definition differs: "+expected_text);
  };
  std::set<std::string> identities;
  auto records=array(), counts=object();
  unsigned joined_parts=0, joined_references=0, joined_observations=0, linked_with_source_cases=0;
  for (const auto &row : declarations) {
    const auto &site=row["source"], &declaration=row["declaration"], &implementation=row["implementation"];
    const auto member=site["member"].asString();
    const auto &metadata_bytes=exact_member(site,"member");
    if (!metadata.contains(member)) metadata.emplace(member,parse(metadata_bytes));
    const auto &registered=metadata.at(member);
    check(registered.isArray() && site["index"].isUInt() && site["index"].asUInt()<registered.size(),
          "Relational metadata record is outside its member");
    const auto &entry=registered[site["index"].asUInt()];
    const auto name=row["name"].asString(), type=entry["type"].asString();
    const auto klass=declaration["class"].asString(), method=declaration["method"].asString();
    check(!name.empty() && entry["name"]==name && entry==row["metadata"] &&
          (type.starts_with("scalar_function") || type.starts_with("aggregate_function")) &&
          method==(type.ends_with("_set") ? "GetFunctions" : "GetFunction") &&
          (entry["struct"].isNull() || entry["struct"]==klass),"Relational source registration differs: "+name);
    exact_line(exact_member(declaration,"member"),declaration["line"],"struct "+klass+" {");
    if (!implementation.isNull()) {
      check(implementation["method"]==method,"Relational factory method differs: "+name);
      exact_line(exact_member(implementation,"file"),implementation["line"],klass+"::"+method+"(");
    }
    const auto part=parts.find(name);
    if (part!=parts.end()) {
      check(!implementation.isNull() && part->second["declaration"]==declaration &&
            part->second["implementation"]==implementation && part->second["metadata"]==entry,
            "Relational compiled part crosses its signed declaration: "+name);
      ++joined_parts;
    }
    const auto status=part!=parts.end() ?
        (type.starts_with("scalar_") ? "scalar_independent_reference_pending" :
                                      "aggregate_independent_reference_and_series_profile_pending") :
        implementation.isNull() ? "relational_implementation_unresolved" :
        type.starts_with("aggregate_") ? "aggregate_outside_scalar_profile" :
        "scalar_materialization_and_independent_reference_pending";
    const auto id=sha(dump(array({package,source["archive"]["artifact"]["sha256"],site}),false));
    check(identities.insert(id).second,"Relational metadata identity repeated");
    counts[status]=counts[status].asUInt()+1;
    auto record=object({{"source",package},{"passive_id",id},{"meaning",name},{"entry",site},
        {"declaration",declaration},{"implementation",implementation},{"status",status}});
    if (part!=parts.end())
      record["materialization"]=object({{"id",part->second["id"]},{"service",part->second["service"]},
          {"runtime",part->second["runtime"]},{"elf_symbol",part->second["elf_symbol"]}});
    if (const auto ref=references.find(dump(site,false));ref!=references.end()) {
      bool cases=false;
      for (const auto &fragment : ref->second) {
        const auto &ref_id=fragment["identity"];
        const auto observed=fragment["observations"].asUInt();
        check((fragment["claim"].isNull() ? observed==0 : fragment["claim"]["registered_name"]==name) &&
              ref_id["implementation"]==implementation &&
              ref_id["factory_class"]==klass && ref_id["factory_method"]==method &&
              ref_id["member"]==declaration["member"] && ref_id["line"]==declaration["line"] &&
              ref_id["member_sha256"]==declaration["sha256"],"Relational source reference crosses its factory: "+name);
        ++joined_references;
        joined_observations+=observed;
        cases|=observed>0;
      }
      if (cases && part!=parts.end()) {
        ++linked_with_source_cases;
        const auto next="scalar_source_cases_joined_review_pending";
        counts[status]=counts[status].asUInt()-1;
        counts[next]=counts[next].asUInt()+1;
        record["status"]=next;
      }
      record["source_references"]=ref->second;
    }
    if (enroll && part!=parts.end()) {
      auto trials=array();
      const auto slot=dump(site,false);
      if (const auto it=original.find(slot);it!=original.end())
        for (const auto &profile : it->second)
          trials.append(duckdb_original_trial(source,part->second,profile,registration["original_reference"],standard_reference,math));
      if (const auto it=references.find(slot);it!=references.end())
        for (const auto &fragment : it->second)
          trials.append(duckdb_signed_trial(source,part->second,fragment,reference));
      record["relational_trials"]=trials;
    }
    records.append(record);
  }
  check(joined_parts==parts.size(),"Relational materialization includes an unjoined part");
  unsigned expected_references=0;
  for (const auto &[slot,rows] : references) expected_references+=rows.size();
  check(joined_references==expected_references,"Relational source references include an unjoined factory");
  return object({{"report",object({{"id",package},{"manifest",input},{"registry",evidence["discovery"]},
      {"materialization",materialization},{"linked_factories",joined_parts},
      {"source_reference",reference},{"source_fragments",joined_references},{"source_observations",joined_observations},
      {"linked_with_source_cases",linked_with_source_cases},
      {"signed_binary",source["binary"]["artifact"]},{"source_archive",source["archive"]["artifact"]},
      {"notice",object({{"member","LICENSE"},{"sha256",digest_by_member.at("LICENSE")}})},
      {"verified_archive_members",static_cast<unsigned>(contents.size())},{"dispositions",counts},
      {"candidate_attempts",0},{"qualified",0}})},{"records",records}});
}

std::map<std::string,J> postgres_materialization(const J &registration,const J &source) {
  std::map<std::string,J> parts;
  if (registration["materialization"].isNull()) return parts;
  const auto materialized=load(pinned_projection_input(registration["materialization"],manifest_limit));
  check(materialized["schema"]=="unllm.native-postgres-materialization/1" &&
        materialized["candidate_executions"]==0 && materialized["qualification_credit"]==0 &&
        materialized["source"]==source && materialized["census"]==registration["manifest"] &&
        materialized["parts"].isArray() && materialized["parts"].size()<=1100,
        "PostgreSQL service manifest crosses its signed census");
  const auto plan=load(pinned_projection_input(materialized["plan"]));
  const auto seed=plan["ranking_seed"].asString();
  check(plan["schema"]=="unllm.materialize-native-postgresql/1" && plan["census"]==registration["manifest"] &&
        seed.size()<=128 && !seed.empty() && plan["budget"].isUInt() &&
        materialized["parts"].size()<=plan["budget"].asUInt(),"PostgreSQL service build exceeded scope");
  static const std::regex identifier("[A-Za-z_][A-Za-z_0-9]*");
  std::set<std::string> ids;
  for (const auto &part : materialized["parts"]) {
    const auto symbol=part["prosrc"].asString(), oid=part["oid"].asString();
    const auto id=sha(dump(array({"unllm.postgres-native-closure/1",source["archive"]["artifact"]["sha256"],
        symbol,part["args"],part["prorettype"]}),false));
    const auto service=pinned_projection_input(part["service"],32*1024*1024);
    check(std::regex_match(symbol,identifier) && !oid.empty() && part["id"]==id && part["rank"]==sha(id+seed) &&
          part["linkage"]=="signed_llvm_globaldce_strong_direct_reference" && part["runtime"]==object() &&
          ids.insert(id).second && service.filename()=="part.so" &&
          service.parent_path().filename().string()==id.substr(0,26),"PostgreSQL native binding identity differs");
    const auto exports=run({"/usr/bin/nm","-D","--defined-only",service},{.seconds=5,.max_output_bytes=65536});
    constexpr auto invoke="_Z12v5_pg_invokeP24FunctionCallInfoBaseDataPm";
    const auto disassembly=run({"/usr/bin/objdump",std::string("--disassemble=")+invoke,
        "--no-show-raw-insn",service},{.seconds=5,.max_output_bytes=65536});
    const std::regex direct_call("\\bcallq?\\s+[0-9a-f]+ <"+symbol+">");
    check(exports.find(" T unllm_standard_file_1\n")!=exports.npos &&
          std::regex_search(disassembly,direct_call) && parts.emplace(oid,part).second,
          "PostgreSQL service lacks its direct source call: "+oid);
  }
  return parts;
}

bool postgres_quote(const J &witness,const std::vector<std::string> &lines) {
  const auto &origin=witness["origin"];
  const auto first=origin["line"].asUInt()-1;
  if (first>=lines.size()) return false;
  const auto text=witness["raw_expression"].asString(), answer=witness["raw_expected"].asString();
  if (origin["member"]=="doc/src/sgml/func.sgml") {
    if (lines[first].find("<literal>")==std::string::npos) return false;
    std::string fragment;
    for (auto i=first;i<lines.size() && i<=first+12;++i) {
      fragment+=lines[i]+'\n';
      if (fragment.find("</returnvalue>")!=fragment.npos) break;
    }
    static const std::regex pair(R"(<literal>([^<>]{1,1200})</literal>\s*<returnvalue>([^<>]{1,1200})</returnvalue>)");
    const auto clean=[](const std::string &value) {
      auto result=QString::fromStdString(value);
      result.replace("&lt;","<").replace("&gt;",">").replace("&apos;","'").replace("&quot;","\"")
            .replace("&nbsp;"," ").replace("&amp;","&");
      return result.trimmed().toStdString();
    };
    std::smatch match;
    return std::regex_search(fragment,match,pair) &&
           static_cast<std::size_t>(match.position())<lines[first].size() &&
           clean(match[1])==text && clean(match[2])==answer;
  }
  auto i=first;
  std::string statement(trim_sql_line(lines[i]));
  for (;!statement.ends_with(';') && i<first+5 && i+1<lines.size() && statement.size()<1200;)
    statement+=" "+std::string(trim_sql_line(lines[++i]));
  static const std::regex query(R"(^\s*select\s+(.*?)\s*;\s*$)",std::regex::icase);
  static const std::regex alias(R"(\s+as\s+(?:"[^"]{1,80}"|[a-zA-Z_][a-zA-Z_0-9]*)$)",std::regex::icase);
  static const std::regex separator("-{1,200}");
  std::smatch match;
  return i+4<lines.size() && std::regex_match(statement,match,query) &&
    trim_sql_line(std::regex_replace(match[1].str(),alias,""))==text &&
    std::regex_match(std::string(trim_sql_line(lines[i+2])),separator) &&
    trim_sql_line(lines[i+3])==answer && trim_sql_line(lines[i+4])=="(1 row)";
}

std::map<std::string,J> postgres_witnesses(const J &registration,const J &source,const Path &archive,
                                          const std::map<std::string,J> &services) {
  std::map<std::string,J> by_oid;
  if (registration["source_witnesses"].isNull()) return by_oid;
  const auto evidence=load(pinned_projection_input(registration["source_witnesses"],manifest_limit));
  const auto plan=load(pinned_projection_input(evidence["plan"]));
  check(evidence["schema"]=="unllm.pg-signed-literal-witnesses/1" && evidence["partition"]=="public" &&
        evidence["candidate_executions"]==0 && evidence["source"]==source["archive"]["artifact"] &&
        evidence["materialization"]==registration["materialization"] && !services.empty() &&
        plan["schema"]=="unllm.pg-source-witness-plan/1" && plan["phase"]=="public" &&
        plan["materialization"]==registration["materialization"] &&
        evidence["witnesses"].isArray() && evidence["witnesses"].size()<=8192 &&
        evidence["dispositions"]["signed_literal_witness"].asUInt()==evidence["witnesses"].size(),
        "PostgreSQL signed examples cross their public scope or materialization");
  std::map<std::string,std::string> member_hashes;
  for (const auto &row : evidence["members"])
    check(member_name(row["member"].asString()) && digest_value(row["sha256"]) &&
          member_hashes.emplace(row["member"].asString(),row["sha256"].asString()).second,
          "PostgreSQL witness member is invalid or repeated");
  const auto root=source["archive_root"].asString()+"/";
  std::set<std::string> keys, wanted;
  for (const auto &w : evidence["witnesses"]) {
    const auto oid=w["oid"].asString(), name=w["origin"]["member"].asString();
    const auto source_member=member_hashes.find(name);
    const auto service=services.find(oid);
    check(service!=services.end() && w["id"]==service->second["id"] &&
          w["input_types"]==service->second["args"] && w["output_type"]==service->second["prorettype"] &&
          w["arguments"].isArray() && w["arguments"].size()==w["input_types"].size() && !w["expected"].isNull() &&
          w["origin"]["line"].isUInt() && w["origin"]["line"].asUInt()>0 &&
          (name=="doc/src/sgml/func.sgml" || (name.starts_with("src/test/regress/expected/") && name.ends_with(".out"))) &&
          source_member!=member_hashes.end() && w["origin"]["sha256"]==source_member->second &&
          keys.insert(dump(array({w["id"],w["arguments"],w["expected"]}),false)).second,
          "PostgreSQL example changed binding, signature or source: "+oid);
    if (!by_oid.contains(oid)) by_oid.emplace(oid,array());
    by_oid.at(oid).append(w);
    wanted.insert(root+name);
  }
  if (wanted.empty()) return by_oid;
  const auto contents=corpus_archive_members(archive,wanted,4*1024*1024);
  std::map<std::string,Strings> source_lines;
  for (const auto &[file,content] : contents) {
    const auto name=file.substr(root.size());
    check(sha(content)==member_hashes.at(name),"PostgreSQL witness member differs from signed bytes");
    auto [it,unused]=source_lines.emplace(name,Strings{});
    std::istringstream lines(content);
    for (std::string line;std::getline(lines,line);) it->second.push_back(line);
  }
  for (const auto &[oid,rows] : by_oid)
    for (const auto &w : rows)
      check(postgres_quote(w,source_lines.at(w["origin"]["member"].asString())),
            "PostgreSQL example expression or result differs from the signed source line: "+oid);
  return by_oid;
}

RelationalIndex postgres_original(const J &registration,const J &source,const J &parent) {
  RelationalIndex by_oid;
  const auto &pin=registration["original_reference"];
  if (pin.isNull()) return by_oid;
  const auto ledger=load(pinned_projection_input(pin,manifest_limit));
  const auto &scope=ledger["scope"];
  check(ledger["schema"]=="unllm.original-pg-cohort-ledger/1" &&
        ledger["candidate_executions"]==0 && ledger["qualification_credit"]==0 &&
        scope["source"]["sha256"]==source["archive"]["artifact"]["sha256"] &&
        scope["postgresql"]["sha256"]==source["binary"]["artifact"]["sha256"] &&
        scope["baseline"]==parent && scope["original_engine"]["network"]=="disabled" &&
        scope["original_engine"]["collation"]=="C" && scope["original_engine"]["encoding"]=="UTF8" &&
        scope["original_engine"]["timezone"]=="UTC" &&
        scope["original_engine"]["read_only"]==true &&
        ledger["rows"].isArray() && ledger["rows"].size()<=4096,
        "PostgreSQL original cohort differs from the signed release, linked services or comparison catalog");
  (void)pinned_projection_input(scope["datum_header"],128*1024);
  const auto inventory=load(pinned_projection_input(scope["inventory"],manifest_limit));
  const auto compiled=load(pinned_projection_input(scope["materialization"],manifest_limit));
  check(inventory["source"]["archive"]["artifact"]["sha256"]==scope["source"]["sha256"] &&
        compiled["source"]==inventory["source"] && compiled["census"]==scope["inventory"],
        "PostgreSQL original cohort crosses its historical service inventory");
  RelationalIndex old;
  for (const auto &part : compiled["parts"])
    check(old.emplace(part["oid"].asString(),part).second,"PostgreSQL historical service inventory repeats an OID");
  for (const auto &row : ledger["rows"]) {
    check(row["oid"].isString() && by_oid.emplace(row["oid"].asString(),row).second,
          "PostgreSQL original cohort repeats a signed OID");
    const auto &linked=row["linked_service"];
    if (!linked.isNull()) {
      const auto found=old.find(row["oid"].asString());
      check(found!=old.end() && linked["id"]==found->second["id"] && linked["service"]==found->second["service"] &&
            linked["runtime"]==found->second["runtime"] && linked["linkage"]==found->second["linkage"] &&
            row["closure"]==found->second["materialization"],"PostgreSQL cohort crosses a historical service");
    }
  }
  return by_oid;
}

RelationalIndex postgres_aligned_witnesses(const J &registration,const Path &archive,const std::string &base,
    const std::string &procedures,const std::string &operators,const std::map<std::string,J> &services) {
  RelationalIndex by_oid;
  if (registration["source_witnesses"].isNull()) return by_oid;
  const auto evidence=load(pinned_projection_input(registration["source_witnesses"],manifest_limit));
  const auto &aligned=evidence["aligned"];
  if (aligned.isNull()) return by_oid;
  check(aligned["members"].isArray() && aligned["members"].size()<=196 &&
        aligned["rows"].isArray() && aligned["rows"].size()<=8192 &&
        aligned["scanned_members"].isUInt() && aligned["scanned_members"].asUInt()<=196,
        "Invalid PostgreSQL aligned witness bounds");
  std::set<std::string> wanted;
  std::map<std::string,J> metadata;
  for (const auto &member : aligned["members"]) {
    const auto name=member["member"].asString();
    check(member_name(name) && name.starts_with("src/test/regress/expected/") && name.ends_with(".out") &&
          !pgdocuments::reserved_witness_member(name) && digest_value(member["sha256"]) &&
          wanted.insert(base+name).second && metadata.emplace(name,member).second,
          "Aligned witness crosses the public PostgreSQL member partition");
  }
  if (wanted.empty()) {
    check(aligned["rows"].empty(),"Aligned witness rows have no source members");
    return by_oid;
  }
  const auto files=corpus_archive_members(archive,wanted,4*1024*1024);
  auto parts=array(), recomputed=array();
  for (const auto &[oid,part] : services) parts.append(part);
  const pgdocuments::AlignedWitnesses index(miner::postgres::catalog_records(procedures),
                                            miner::postgres::catalog_records(operators),parts);
  for (const auto &[file,content] : files) {
    const auto name=file.substr(base.size()), hash=sha(content);
    const auto rows=pgdocuments::aligned_rows(index,QString::fromUtf8(content),name,hash);
    check(metadata.at(name)["sha256"]==hash && metadata.at(name)["rows"].asUInt()==rows.size() && !rows.empty(),
          "Aligned witness changed its signed member or row count: "+name);
    for (const auto &row : rows) {
      recomputed.append(row);
      const auto oid=row["oid"].asString();
      if (!by_oid.contains(oid)) by_oid.emplace(oid,array());
      by_oid.at(oid).append(row);
    }
  }
  check(dump(recomputed,false)==dump(aligned["rows"],false),
        "PostgreSQL aligned argument or result crosses the signed regression row");
  return by_oid;
}

J postgres_aligned_trial(const J &source,const J &part,const J &entry,const J &witnesses,
                         const J &pin,const J &catalog) {
  auto observations=array(),roles=array();
  std::set<std::string> arguments;
  auto mean=entry.get("descr","").asString(), family=entry["proname"].asString();
  const auto &first=witnesses[0u]["provider"];
  const auto &op=first["operator"];
  if (!op.isNull()) {
    family=op["oprname"].asString();
    if (mean.empty()) mean=op.get("descr","").asString();
  }
  if (mean.empty()) return object({{"status","postgres_aligned_meaning_pending"}});
  const auto &types=part["args"];
  for (Json::ArrayIndex i=0;i<types.size();++i)
    roles.append(types.size()==2 && !op.isNull() ? (i ? "right" : "left") : "argument_"+std::to_string(i+1));
  for (const auto &row : witnesses) {
    check(row["part"]==part["id"] && row["provider"]["args"]==types &&
          row["provider"]["result"]==part["prorettype"] &&
          row["provider"]["procedure_line"].asUInt()==part["line"].asUInt(),
          "Aligned witness crosses its verified service definition");
    arguments.insert(dump(row["arguments"],false));
    observations.append(relational_observation(row["arguments"],row["expected"],
      object({{"kind","signed_upstream_aligned_regression_row"},{"independent_assertion",true},
              {"envelope",pin},{"origin",row["origin"]},{"projections",row["projected_inputs"]},
              {"provider",row["provider"]}})));
  }
  if (arguments.size()<3) return object({{"status","postgres_aligned_argument_variation_pending"},
                                          {"distinct_inputs",static_cast<unsigned>(arguments.size())}});
  const auto prefix=source["archive_root"].asString()+"/";
  const auto &definition=part["materialization"];
  return relational_trial(source,part,object({{"name",entry["proname"]},{"family",family},{"kind","scalar"},
    {"description",mean},{"input_types",types},{"argument_roles",roles},{"output_type",part["prorettype"]},
    {"domain",object({{"basis","ordered_signed_scalar_signature_and_bounded_reference"},
        {"arity",types.size()},{"strict",true}})},{"notice_members",array({prefix+"COPYRIGHT"})},
    {"definition",object({{"symbol",entry["prosrc"]},{"member",prefix+definition["source_member"].asString()},
      {"member_sha256",definition["source_sha256"]},{"line",part["line"]},
      {"catalog",object({{"member",catalog["member"]},{"sha256",catalog["sha256"]},
                         {"oid",entry["oid"]},{"line",part["line"]}})}})},
    {"origin",object({{"reference",pin},{"catalog",catalog},{"oid",entry["oid"]},
                     {"signed_aligned_rows",witnesses.size()}})}}),observations);
}

J postgres_trial(const J &source,const J &part,const J &entry,const J &ledger,const J &pin,const J &witnesses,
                 const J &signed_rule,RelationalMath *math) {
  auto observations=array(), disagreements=array();
  const auto &positive=ledger["files"]["positive_files"], &independent=ledger["independent_model"];
  const auto disposition=ledger["disposition"].asString();
  const bool supplement=!signed_rule.isNull() && disposition=="original_engine_only_pending_independent_semantics" &&
      ledger["archived_gmp_overlap"].isNull() && ledger["overlap_with_oid"].isNull();
  const bool candidate_reference=supplement || disposition=="independent_model_agreement_pending_candidate" ||
                                 disposition=="independent_overlap_review";
  auto origin=object({{"reference",pin},{"oid",entry["oid"]}});
  unsigned outside_scope=0;
  unsigned mpfr_rows=0;
  J math_group;
  std::map<std::string,J> signed_values;
  std::set<std::string> signed_results;
  if (supplement) for (const auto &w : witnesses) {
    if (w["expected"].isNull()) continue;
    const auto [prior,inserted]=signed_values.emplace(dump(w["arguments"],false),w);
    if (!inserted && !same_reference_value(prior->second["expected"],w["expected"]))
      disagreements.append(object({{"kind","conflicting_signed_literal_witnesses"},{"first",prior->second},{"second",w}}));
    signed_results.insert(dump(w["expected"],false));
  }
  const auto &sqlite=ledger["independent_sqlite"];
  if (candidate_reference && sqlite["status"]=="bounded_independent_agreement") {
    check(sqlite["compared"].asUInt()>=2 && sqlite["compared"]==sqlite["matched"] &&
          sqlite["distinct_matching_results"].asUInt()>=2 && sqlite["sqlite_source_id"].isString() &&
          ledger["independent_counterexamples"].empty(),"Invalid PostgreSQL separate-engine profile review");
    origin["independent_profile_review"]=object({{"kind","separate_sqlite_common_domain_profile"},
                                                 {"measurements",sqlite}});
  }
  if (!positive.isNull() && candidate_reference) {
    check(positive.isArray() && positive.size()<=32,"PostgreSQL reference exceeds its file bound");
    std::map<std::string,J> model;
    for (const auto &row : independent["rows"])
      check(row["id"].isString() && model.emplace(row["id"].asString(),row).second,
            "PostgreSQL original cohort repeats an independent model observation");
    for (const auto &batch : positive) {
      check(batch["origin"]=="original_signed_engine_fidelity","PostgreSQL original file claims a different oracle");
      const auto input=load(pinned_projection_input(batch["input"]));
      const auto expected=load(pinned_projection_input(batch["expected"]));
      auto heard=array();
      for (const auto &row : input["rows"]) {
        const auto index=heard.size();
        check(index<expected["rows"].size() && expected["rows"][index]["values"].isArray() &&
              expected["rows"][index]["values"].size()==1,"PostgreSQL original cohort lacks the exact result slot");
        const auto &value=expected["rows"][index]["values"][0u];
        const auto alternative=model.find(row["id"].asString());
        const bool known=alternative!=model.end();
        if (known) {
          const auto &m=alternative->second;
          check(m["arguments"]==row["arguments"] && m["actual"]["status"]=="value" &&
                dump(m["actual"]["value"],false)==dump(value,false),
                "PostgreSQL independent model crossed its ordered arguments or original value");
          if (m["matched"]!=true || dump(m["expected"],false)!=dump(value,false))
            return object({{"status","relational_reference_counterexample"},{"observation",m}});
        }
        heard.append(object({{"id",row["id"]},{"arguments",row["arguments"]},{"value",value}}));
        if (supplement) {
          const auto literal=signed_values.find(dump(row["arguments"],false));
          if (literal!=signed_values.end() && !same_reference_value(literal->second["expected"],value))
            disagreements.append(object({{"kind","signed_literal_and_original_disagree"},{"witness",literal->second},
                {"original_value",value},{"reference",batch["expected"]}}));
          const auto meaning=signed_rule["meaning"].asString();
          const auto numeric=math ? math->compare(ledger["argument_types"],ledger["result"],meaning,row["arguments"],value) : J{};
          const auto proof=numeric.isNull() ?
              postgres_reference_value(ledger["argument_types"],ledger["result"],meaning,row["arguments"]) : numeric;
          if (proof.isNull()) {
            ++outside_scope;
            continue;
          }
          if (!(numeric.isNull() ? same_reference_value(proof["value"],value) : numeric["agrees"].asBool())) {
            disagreements.append(object({{"row",row["id"]},{"arguments",row["arguments"]},
                {"expected",proof},{"original_value",value},{"reference",batch["expected"]}}));
            continue;
          }
          auto provenance=object({
              {"kind",numeric.isNull() ? "independent_signed_meaning_rule" : "independent_mpfr_elementary"},
              {"independent_assertion",true},{"policy",relational_reference_policy},
              {"rule",proof["rule"]},{"reference",batch["expected"]},{"row",row["id"]}});
          if (!numeric.isNull()) provenance["independent_expected"]=numeric["value"];
          observations.append(relational_observation(row["arguments"],value,provenance));
          if (!numeric.isNull()) {
            check(math_group.isNull() || math_group==numeric["semantic_group"],"PostgreSQL math meaning changed");
            math_group=numeric["semantic_group"];
            ++mpfr_rows;
          }
          continue;
        }
        observations.append(relational_observation(row["arguments"],value,
            object({{"kind",known ? "independent_specification_model" : "same_program_original_engine"},
              {"independent_assertion",known},{"reference",pin},{"row",row["id"]}})));
      }
      check(relational_file_cases(input,expected,heard) && heard.size()==batch["observations"].asUInt(),
            "PostgreSQL original cohort crossed its neutral file rows");
    }
  }
  if (supplement) {
    for (const auto &w : witnesses) {
      const auto proof=postgres_reference_value(ledger["argument_types"],ledger["result"],
          signed_rule["meaning"].asString(),w["arguments"]);
      if (!proof.isNull() && !same_reference_value(proof["value"],w["expected"]))
        disagreements.append(object({{"arguments",w["arguments"]},{"expected",proof},
            {"signed_literal_value",w["expected"]},{"reference",w["origin"]}}));
    }
    const auto &error_pin=ledger["files"]["original_errors"];
    if (signed_results.size()>=2 && !error_pin.isNull()) {
      const auto errors=load(pinned_projection_input(error_pin));
      for (const auto &error : errors) {
        const auto literal=signed_values.find(dump(error["arguments"],false));
        if (literal!=signed_values.end())
          disagreements.append(object({{"kind","signed_literal_and_original_error_disagree"},{"witness",literal->second},
                                       {"original_error",error},{"reference",error_pin}}));
      }
    }
    if (!disagreements.empty())
      return object({{"status","relational_standard_rule_counterexample"},{"source",signed_rule},
                     {"counterexamples",disagreements}});
    if (observations.size()>=3) origin["independent_rule_review"]=object({
        {"policy",relational_reference_policy},{"source",signed_rule},{"checked_rows",observations.size()},
        {"unproved_rows",outside_scope},{"scope","only pinned rows in the model's common domain"}});
    else if (signed_results.size()>=2 && signed_values.size()>=2) {
      observations=array();
      for (const auto &[key,literal] : signed_values)
        observations.append(relational_observation(literal["arguments"],literal["expected"],object({
            {"kind","signed_upstream_literal"},{"independent_assertion",true},{"origin",literal["origin"]}})));
      origin["independent_rule_review"]=object({{"policy",relational_reference_policy},{"source",signed_rule},
          {"signed_literal_rows",observations.size()},{"scope","exact authenticated signed literals only"}});
    }
    if (mpfr_rows>=3 && observations.size()>=3) {
      origin["independent_rule_review"]["semantic_group"]=math_group;
      origin["independent_rule_review"]["mpfr_rows"]=mpfr_rows;
    }
  } else for (const auto &w : witnesses)
      observations.append(relational_observation(w["arguments"],w["expected"],
        object({{"kind","signed_upstream_literal"},{"independent_assertion",true},{"origin",w["origin"]}})));
  return relational_postgres_trial(source,part,entry,ledger,observations,origin);
}

std::map<unsigned,J> postgres_catalog_entries(const std::string &content) {
  std::map<unsigned,J> entries;
  std::istringstream lines(content);
  static const std::regex field(R"pg(\b([a-z_][a-z_0-9]*)\s*=>\s*'((?:[^'\\]|\\.)*)')pg");
  unsigned n=0, start=0;
  std::string text;
  for (std::string line;std::getline(lines,line);) {
    ++n;
    if (line.starts_with('{')) {
      start=n;
      text.clear();
    }
    if (start==0) continue;
    text+=line+'\n';
    if (!trim_sql_line(line).ends_with("},") && !trim_sql_line(line).ends_with("}")) continue;
    auto row=object();
    for (std::sregex_iterator i(text.begin(),text.end(),field),end;i!=end;++i)
      row[(*i)[1]]=(*i)[2].str();
    if (row.isMember("oid")) entries.emplace(start,row);
    start=0;
  }
  return entries;
}

J postgres_signed_rule(const J &ledger,const J &entry,const J &proc_pin,
                       const std::map<unsigned,J> &operators,const J &operator_pin) {
  if (ledger["disposition"]!="original_engine_only_pending_independent_semantics") return {};
  const auto meaning=ledger["signed_meaning"].asString();
  if (!meaning.empty()) {
    check(entry["descr"].asString()==meaning,"PostgreSQL reference changed signed procedure meaning: "+entry["oid"].asString());
    return object({{"catalog",proc_pin},{"oid",entry["oid"]},{"meaning",meaning}});
  }
  auto found=array();
  for (const auto &op : ledger["operators"]) {
    const auto line=operators.find(op["line"].asUInt());
    check(line!=operators.end(),"PostgreSQL reference operator has no signed source row");
    const auto &source=line->second;
    check(source["oid"]==op["oid"] && source["oprname"]==op["symbol"] &&
          source.get("oprleft","0")==op["left"] && source.get("oprright","0")==op["right"] &&
          source["oprresult"]==ledger["result"] && source["oprcode"]==entry["proname"] &&
          source.get("descr","")==op["meaning"],
          "PostgreSQL reference changed signed operator meaning: "+entry["oid"].asString());
    if (!op["meaning"].asString().starts_with("deprecated") && !op["meaning"].asString().empty())
      found.append(op);
  }
  if (found.size()!=1) return {};
  return object({{"catalog",operator_pin},{"operator",found[0u]},{"meaning",found[0u]["meaning"]}});
}

J postgres_source_census(const J &registration,const Path &keyring,bool enroll,const J &parent,
                         bool standard_reference,RelationalMath *math) {
  const auto evidence=load(pinned_projection_input(registration["manifest"],manifest_limit));
  const auto &source=evidence["source"], &declarations=evidence["declarations"];
  check(evidence["schema"]=="unllm.pg-native-parts/1" && evidence["package"]=="postgresql" &&
        evidence["candidate_executions"]==0 && declarations.isArray() && declarations.size()<=4096,
        "PostgreSQL census is outside passive source scope");
  const auto [binary,archive]=signed_relational_release(registration["registry"],source,"postgresql",keyring);
  const auto services=postgres_materialization(registration,source);
  const auto witnesses=postgres_witnesses(registration,source,archive,services);
  const auto original_index=enroll ? postgres_original(registration,source,parent) : RelationalIndex{};
  const auto base=source["archive_root"].asString()+"/";
  const auto catalog=base+"src/include/catalog/pg_proc.dat", notice=base+"COPYRIGHT",
      types=base+"src/include/catalog/pg_type.dat", operator_catalog=base+"src/include/catalog/pg_operator.dat";
  std::set<std::string> wanted{catalog,notice,base+"src/include/catalog/pg_proc.h"}, modules;
  if (enroll) wanted.insert(types);
  if (standard_reference) wanted.insert(operator_catalog);
  for (const auto &row : declarations) {
    const auto &part=row["materialization"];
    if (row["disposition"]=="extracted_native_closure") {
      wanted.insert(base+part["source_member"].asString());
      modules.insert(part["module"].asString());
    }
  }
  check(base.starts_with("postgresql-") && std::ranges::all_of(wanted,member_name) &&
        std::ranges::all_of(modules,member_name) && !modules.empty(),"PostgreSQL source member is invalid");
  const auto files=corpus_archive_members(archive,wanted,2*1024*1024);
  const auto bitcode=corpus_archive_members_bounded(binary,modules,8*1024*1024,64*1024*1024);
  std::map<std::string,std::string> hashes, module_hashes;
  for (const auto &[file,content] : files) hashes[file]=sha(content);
  for (const auto &[file,content] : bitcode) module_hashes[file]=sha(content);
  const auto &defaults=files.at(base+"src/include/catalog/pg_proc.h");
  check(evidence["source_catalog_sha256"]==hashes.at(catalog) &&
        defaults.find("provolatile BKI_DEFAULT(i)")!=defaults.npos &&
        defaults.find("proisstrict BKI_DEFAULT(t)")!=defaults.npos,
        "PostgreSQL catalog defaults or pivot differs from signed source");
  const auto entries=postgres_catalog_entries(files.at(catalog));
  const auto operators=standard_reference ? postgres_catalog_entries(files.at(operator_catalog)) : std::map<unsigned,J>{};
  const auto proc_pin=object({{"member",catalog},{"sha256",hashes.at(catalog)}});
  const auto operator_pin=standard_reference ?
      object({{"member",operator_catalog},{"sha256",hashes.at(operator_catalog)}}) : J{};
  const auto aligned=standard_reference ? postgres_aligned_witnesses(registration,archive,base,
      files.at(catalog),files.at(operator_catalog),services) : RelationalIndex{};
  std::map<std::string,unsigned> type_oids;
  if (enroll) for (const auto &[line,type] : postgres_catalog_entries(files.at(types))) {
    const auto name=type["typname"].asString();
    check(!name.empty() && type_oids.emplace(name,std::stoul(type["oid"].asString())).second,
          "PostgreSQL signed type table repeats or omits a type");
    if (type.isMember("array_type_oid"))
      check(type_oids.emplace("_"+name,std::stoul(type["array_type_oid"].asString())).second,
            "PostgreSQL signed type table repeats an array type");
  }
  auto records=array(), counts=object(), original_counts=object();
  unsigned linked=0, observations=0;
  std::set<std::string> identities;
  std::set<std::pair<std::string,std::string>> verified_parts;
  for (const auto &row : declarations) {
    const auto source_entry=entries.find(row["line"].asUInt());
    const auto oid=row["oid"].asString(), name=row["proname"].asString();
    check(source_entry!=entries.end() && row["line"].isUInt() && identities.insert(oid).second,
          "PostgreSQL census repeats or loses a signed OID");
    const auto &entry=source_entry->second;
    for (const auto *field : {"oid","proname","prosrc","proargtypes","prorettype"})
      check(entry[field]==row[field],"PostgreSQL census changed its signed field: "+oid+" "+field);
    const auto original=row["disposition"].asString();
    auto state=original;
    if (original=="extracted_native_closure") {
      const auto &part=row["materialization"];
      const auto member=base+part["source_member"].asString(), module=part["module"].asString();
      check(part["source_sha256"]==hashes.at(member) && part["module_sha256"]==module_hashes.at(module) &&
            entry.get("provolatile","i")=="i" && entry.get("proisstrict","t")=="t" &&
            entry.get("prolang","internal")=="internal" && entry.get("proretset","f")=="f" &&
            entry.get("prokind","f")=="f","PostgreSQL extracted closure differs from a strict, immutable signed definition: "+oid);
      const auto &asset=part["part"];
      if (verified_parts.emplace(asset["path"].asString(),asset["sha256"].asString()).second)
        (void)pinned_projection_input(asset,8*1024*1024);
      state="postgres_native_service_and_reference_pending";
    }
    const auto service=services.find(oid);
    if (service!=services.end()) {
      auto part=service->second;
      for (const auto *field : {"id","rank","service","driver","runtime","linkage"}) part.removeMember(field);
      check(part==row && original=="extracted_native_closure",
            "PostgreSQL service crosses its signed overload or extracted bitcode");
      ++linked;
      state=witnesses.contains(oid) ? "postgres_source_cases_joined_review_pending" :
                                     "postgres_independent_reference_pending";
    }
    original_counts[original]=original_counts[original].asUInt()+1;
    counts[state]=counts[state].asUInt()+1;
    auto record=object({{"source","postgresql"},{"meaning",name},{"status",state},
        {"passive_id",sha(dump(array({"postgresql",source["archive"]["artifact"]["sha256"],oid}),false))},
        {"entry",object({{"oid",oid},{"line",row["line"]},{"member",catalog},{"sha256",evidence["source_catalog_sha256"]}})},
        {"declaration",row}});
    if (service!=services.end())
      record["materialization"]=object({{"id",service->second["id"]},{"service",service->second["service"]},
          {"runtime",service->second["runtime"]}});
    if (const auto cases=witnesses.find(oid);cases!=witnesses.end()) {
      record["source_witnesses"]=cases->second;
      observations+=cases->second.size();
    }
    if (enroll && service!=services.end()) {
      auto trials=array();
      if (const auto ref=original_index.find(oid);ref!=original_index.end() && !ref->second["linked_service"].isNull()) {
        const auto &identity=ref->second["catalog"];
        const auto &part=service->second;
        auto parameter_oids=array();
        for (const auto &argument : part["args"]) parameter_oids.append(type_oids.at(argument.asString()));
        check(dump(identity["parameter_oids"],false)==dump(parameter_oids,false) &&
              identity["result_oid"].asUInt()==type_oids.at(row["prorettype"].asString()),
              "PostgreSQL original observation crossed the signed type OIDs: "+oid);
        const auto rule=standard_reference ? postgres_signed_rule(ref->second,entry,proc_pin,operators,operator_pin) : J{};
        trials.append(postgres_trial(source,service->second,row,ref->second,registration["original_reference"],
                                     record["source_witnesses"],rule,math));
      } else if (const auto ref=aligned.find(oid);ref!=aligned.end()) {
        trials.append(postgres_aligned_trial(source,service->second,entry,ref->second,
                                             registration["source_witnesses"],proc_pin));
      } else
        trials.append(object({{"status","postgres_original_reference_pending"}}));
      record["relational_trials"]=trials;
    }
    records.append(record);
  }
  check(records.size()==entries.size() && dump(original_counts)==dump(evidence["counts"]) && linked==services.size(),
        "PostgreSQL census does not account for the complete signed catalog");
  return object({{"report",object({{"id","postgresql"},{"manifest",registration["manifest"]},
      {"registry",registration["registry"]},{"dispositions",counts},
      {"materialization",registration["materialization"]},{"linked_services",linked},
      {"source_witnesses",registration["source_witnesses"]},
      {"linked_with_aligned_regression_cases",static_cast<unsigned>(aligned.size())},
      {"linked_with_source_cases",static_cast<unsigned>(witnesses.size())},{"source_observations",observations},
      {"signed_binary",source["binary"]["artifact"]},{"source_archive",source["archive"]["artifact"]},
      {"notice",object({{"member",notice},{"sha256",hashes.at(notice)}})},
      {"signed_modules",static_cast<unsigned>(modules.size())},{"native_closures",static_cast<unsigned>(verified_parts.size())},
      {"candidate_attempts",0},{"qualified",0}})},{"records",records}});
}
Files corpus_archive_members_bounded(const Path &path,const std::set<std::string> &wanted,std::size_t max_member,
                                     std::size_t max_total) {
  check(!wanted.empty() && wanted.size()<=8192 && max_member<=max_total && max_total<=64*1024*1024,
        "Expected bounded program archive members");
  using Reader=std::unique_ptr<archive,decltype(&archive_read_free)>;
  Reader reader(archive_read_new(),archive_read_free);
  check(reader && archive_read_support_filter_gzip(reader.get())==ARCHIVE_OK &&
        archive_read_support_filter_bzip2(reader.get())==ARCHIVE_OK &&
        archive_read_support_filter_xz(reader.get())==ARCHIVE_OK &&
        archive_read_support_filter_zstd(reader.get())==ARCHIVE_OK &&
        archive_read_support_format_tar(reader.get())==ARCHIVE_OK &&
        archive_read_open_filename(reader.get(),path.c_str(),65536)==ARCHIVE_OK,
        "Cannot open signed program source archive");
  Files entries;
  archive_entry *entry=nullptr;
  int status;
  std::uintmax_t read_total=0;
  while ((status=archive_read_next_header(reader.get(),&entry))==ARCHIVE_OK) {
    std::string name=archive_entry_pathname(entry);
    if (name.starts_with("./")) name.erase(0,2);
    if (!wanted.contains(name)) continue;
    const auto length=archive_entry_size(entry);
    check(member_name(name) && archive_entry_filetype(entry)==AE_IFREG && !archive_entry_hardlink(entry) &&
          length>=0 && static_cast<std::uint64_t>(length)<=max_member && !entries.contains(name),
          "Program evidence archive member is not a bounded regular file");
    std::string content;
    std::array<char,8192> chunk{};
    for (auto n=archive_read_data(reader.get(),chunk.data(),chunk.size()); n!=0;
         n=archive_read_data(reader.get(),chunk.data(),chunk.size())) {
      check(n>0 && content.size()+n<=static_cast<std::size_t>(length) &&
            read_total+n<=max_total,"Program source archive closure exceeds bound");
      content.append(chunk.data(),static_cast<std::size_t>(n));
      read_total+=n;
    }
    check(content.size()==static_cast<std::size_t>(length),"Program evidence archive member length differs");
    entries[name]=std::move(content);
  }
  check(status==ARCHIVE_EOF && entries.size()==wanted.size(),"Program source archive closure is incomplete");
  return entries;
}
} // namespace

Files corpus_archive_members(const Path &path,const std::set<std::string> &wanted,std::size_t max_member) {
  return corpus_archive_members_bounded(path,wanted,max_member,32*1024*1024);
}

std::string corpus_program_header(const J &candidate) {
  const auto symbol=candidate["declaration"]["symbol"].asString(), wrapper=candidate["wrapper"].asString();
  const auto content=candidate["materialized"]["text"].asString(), hash=candidate["materialized"]["sha256"].asString();
  check(candidate["profile"]["id"]==corpus_program_profile && candidate["profile"]["abi"]==abi &&
        wrapper.starts_with("invoke_mined_program_") && std::regex_match(wrapper,std::regex("[a-z0-9_]+")) &&
        std::regex_match(symbol,std::regex("([A-Za-z_][A-Za-z0-9_]*::)*[A-Za-z_][A-Za-z0-9_]*")) &&
        hash==sha(content),"Program wrapper crossed its verified materialization");
  const auto &domain=candidate["input_domain"];
  const auto kind=domain["kind"].asString();
  check(kind=="octets" || kind=="ascii" || kind=="finite","Unreviewed program domain");
  const auto allowed=kind=="finite" ? domain["values"] : array();
  const auto guard="BRICK_MINER_PROGRAM_"+hash.substr(0,24);
  return bytes(v5_root()/transport)+
      "\n#ifndef BRICK_MINER_CORPUS_PROGRAM_FILE\n#define BRICK_MINER_CORPUS_PROGRAM_FILE\n"+
      bytes(v5_root()/adapter)+"\n#endif\n#ifndef "+guard+"\n#define "+guard+"\n"+
      content+"\n#endif\nnamespace brick_miner {\n"
      "inline void "+wrapper+"(const char *input,const char *output) {\n"
      "  constexpr auto function=static_cast<std::string (*)(std::string_view)>(&::"+symbol+");\n"
      "  corpus_program::file(input,output,function,corpus_program::Domain::"+kind+", "+
      std::to_string(domain["maximum_bytes"].asUInt())+", "+literal(dump(allowed,false))+");\n}\n}\n";
}

J corpus_discovery_preflight(const Path &file,const std::string &plan_pin) {
  const auto plan_ref=ref(file,plan_pin);
  const auto plan=load(pinned_projection_input(plan_ref,manifest_limit));
  const auto &limits=plan["limits"], &targets=plan["sources"], &acceptance=plan["acceptance"];
  const auto minimum=acceptance["minimum_distinct"].asUInt(), cap=limits["max_attempted_candidates"].asUInt();
  check(plan["schema"]==corpus_plan_schema && acceptance["production_activation"]==false &&
        minimum>0 && minimum<=cap && cap<=2500 && targets.isArray() && targets.size()<=64 &&
        plan["reserved_evidence"].isArray() && plan["reserved_evidence"].size()<=32 &&
        plan["compiler"]==pin(compiler),"Program corpus plan crosses the supported worker scope");

  std::set<std::string> covered,fresh,source_ids;
  const auto compared=comparisons(plan,covered);
  cohort::History history;
  for (const auto &r : plan["reserved_evidence"]) reserve_known(r,covered,history,plan);
  auto history_decisions=array();
  auto runtime=object({{"cpp17-source",pin(v5_root()/adapter)}});
  if (plan.isMember("native_file_header_stage")) {
    (void)native_file_header_stage(plan["native_file_header_stage"]);
    runtime["native-file-header-stage"]=plan["native_file_header_stage"];
  }
  auto jobs=object(), all=array(), source_receipts=array(), counts=object();
  const bool sql=plan.isMember("relational_enrollment");
  check(!sql || plan["relational_enrollment"]==relational_enrollment,
        "Unsupported relational enrollment policy");
  const bool standard_reference=plan.isMember("relational_reference_policy");
  check(!standard_reference || (sql && plan["relational_reference_policy"]==relational_reference_policy),
        "Unsupported relational reference policy");
  std::optional<RelationalMath> math;
  J math_evidence;
  if (plan.isMember("relational_independent_math")) {
    check(standard_reference,"Independent math requires signed relational enrollment");
    math_evidence=certify_relational_math(plan["relational_independent_math"],runtime);
    math.emplace(runtime["relational-reference-libmpfr.so.6"]["path"].asString());
    if (history.enabled()) math_evidence["reviewed_catalog_groups"]=reviewed_math_contracts(compared);
  }
  std::set<std::string> relational_families, relational_traces, documented_families;
  auto relational_counts=object();
  std::map<std::string,J> held_standard;
  if (plan.isMember("standard_novelty_review")) {
    const auto review=load(pinned_projection_input(plan["standard_novelty_review"]));
    check(review["schema"]=="unllm.main-standard-preflight-scorecard/1" &&
          review["parent"]==plan["qualification_baseline"] && review["qualification_credit"]==0 &&
          review["target_executions"]==0 && review["rows"].isArray() && review["rows"].size()<=4096,
          "Standard novelty review crossed the catalog or passive evaluation scope");
    for (const auto &row : review["rows"])
      if (row["novelty"]=="held_overlap_review")
        check(row["job"].isString() && held_standard.emplace(row["job"].asString(),row).second,
              "Standard novelty review repeated a held job");
  }
  unsigned scanned=0;
  std::uintmax_t scheduled_bytes=0;
  const auto keyring=pinned_projection_input(plan["source_keyring"],8*1024*1024);
  const auto enroll=[&](const std::string &job,const J &candidate,const J &row,const char *duplicate) {
    const auto name=normalized(candidate["operation"].asString());
    const auto member=normalized(candidate["declaration"]["symbol"].asString());
    const auto group=normalized(candidate["semantics"]["operation"].asString());
    const auto semantic_group=normalized(candidate["source_claim"]["origin"]["independent_rule_review"]["semantic_group"].asString());
    const auto documented_family=semantic_group.starts_with("bounded_real_") ? semantic_group :
        standard_reference ? relational_documented_family(candidate) : std::string{};
    const auto family=candidate["semantics"]["relational_family"].asString();
    const auto observed=candidate["semantics"]["relational_behavior"].asString();
    const auto bytes=static_cast<std::uintmax_t>(dump(candidate,false).size());
    if (history.enabled() && candidate["source_claim"]["signature"]["schema"]=="unllm.relational-sql-signature/1") {
      const auto qualified=history.qualified_contracts.find(cohort::standard_key(candidate["standard_program"]));
      if (qualified!=history.qualified_contracts.end()) {
        history_decisions.append(object({{"job",job},{"disposition","reviewed_catalog_contract"},{"prior",qualified->second}}));
        return "reviewed_catalog_contract";
      }
      const auto prior=history.exact.find(cohort::contract_key(candidate));
      if (prior!=history.exact.end()) {
        const auto result=prior->second["attempted"].asBool() ? "previously_attempted_contract" : "prior_enrolled_contract";
        history_decisions.append(object({{"job",job},{"disposition",result},{"prior",prior->second}}));
        return result;
      }
      const auto &math_groups=static_cast<const J &>(math_evidence)["reviewed_catalog_groups"];
      if (!semantic_group.empty() && math_groups.isMember(semantic_group)) {
        history_decisions.append(object({{"job",job},{"disposition","reviewed_catalog_math_family"},
            {"semantic_group",semantic_group},{"prior",math_groups[semantic_group]}}));
        return "reviewed_catalog_math_family";
      }
      const auto &signature=candidate["source_claim"]["signature"];
      const auto wire=cohort::wire_key(signature);
      const auto factory=history.factories.find(cohort::factory_key(candidate["source"],candidate["declaration"]));
      if (factory!=history.factories.end())
        for (const auto &peer : factory->second)
          if (cohort::wire_key(peer["signature"])==wire) {
            history_decisions.append(object({{"job",job},{"disposition","prior_factory_same_wire_scope_review"},
                                             {"prior",peer}}));
            return "prior_factory_same_wire_scope_review";
          }
      const auto peers=history.families.find(family);
      if (peers!=history.families.end()) {
        for (const auto &peer : peers->second) {
          if (cohort::wire_key(peer["signature"])!=wire) continue;
          history_decisions.append(object({{"job",job},{"disposition","possible_alias_needs_independent_discrimination"},
                                           {"prior",peer}}));
          return "possible_alias_needs_independent_discrimination";
        }
        history_decisions.append(object({{"job",job},{"disposition","different_ordered_contract_same_family"},
                                         {"prior",peers->second}}));
      }
    }
    const auto review=held_standard.find(job);
    if (review!=held_standard.end()) {
      check(candidate["profile"]["id"]==native_file_profile && review->second["name"]==row["meaning"] &&
            review->second["record_id"]=="standard/"+candidate["semantics"]["operation"].asString()+"/"+
                candidate["declaration"]["symbol"].asString(),"Standard novelty review crossed the source identity");
      return "independent_standard_overlap_review_pending";
    }
    if (candidate["profile"]["id"]==native_file_profile && !runtime.isMember("native-file-header-stage"))
      return "ordinary_native_header_staging_pending";
    if (covered.contains(name) || fresh.contains(name) || covered.contains(member) || covered.contains(group) ||
        (!semantic_group.empty() && covered.contains(semantic_group)))
      return duplicate;
    if (!family.empty() && relational_families.contains(family)) return "relational_duplicate_signature_family";
    if (!observed.empty() && relational_traces.contains(observed)) return "relational_identical_evidence_grid";
    if (!documented_family.empty() && documented_families.contains(documented_family))
      return "relational_duplicate_documented_behavior";
    if (jobs.size()>=cap) return "cohort_attempt_cap";
    if (scheduled_bytes+bytes>12*1024*1024) return "cohort_materialization_byte_cap";
    check(!jobs.isMember(job),"Native program qualification job identity repeated");
    jobs[job]=candidate;
    fresh.insert(name);
    if (!family.empty()) relational_families.insert(family);
    if (!observed.empty()) relational_traces.insert(observed);
    if (!documented_family.empty()) documented_families.insert(documented_family);
    scheduled_bytes+=bytes;
    return "enrolled";
  };
  const auto enroll_program_files=[&](const J &census,const char *runtime_id,const char *duplicate) {
    source_receipts.append(census["report"]);
    if (!census["runtime"].isNull())
      runtime[runtime_id]=census["runtime"];
    for (auto row : census["records"]) {
      auto state=row["status"].asString();
      if (row.isMember("job")) {
        const auto job=row["job"].asString();
        state=enroll(job,census["jobs"][job],row,duplicate);
        row["status"]=state;
        if (state!="enrolled") row.removeMember("job");
      }
      if (row.isMember("relational_trials")) {
        for (auto &trial : row["relational_trials"]) {
          J candidate;
          trial.removeMember("candidate",&candidate);
          if (candidate.isObject()) {
            const auto job=trial["job"].asString();
            trial["status"]=enroll(job,candidate,row,duplicate);
            if (trial["status"]=="enrolled") {
              state="enrolled";
              trial["operation"]=candidate["operation"];
              trial["candidate_sha256"]=sha(dump(candidate));
            } else trial.removeMember("job");
          }
          const auto disposition=trial["status"].asString();
          relational_counts[disposition]=relational_counts[disposition].asUInt()+1;
        }
        row["status"]=state;
      }
      all.append(row);
      counts[state]=counts[state].asUInt()+1;
    }
    scanned+=census["records"].size();
  };

  for (const auto &source : targets) {
    const auto package=source["package"].asString();
    if (source["kind"]=="native_postgres_parts") {
      check(package=="postgresql" && source_ids.insert(package).second,
            "Unsupported or repeated PostgreSQL source");
      enroll_program_files(postgres_source_census(source,keyring,sql,plan["qualification_baseline"],standard_reference,
                         math ? &*math : nullptr),"postgresql",
                           "existing_or_equivalent_relational_behavior");
      continue;
    }
    if (source["kind"]=="native_relational_census") {
      check(package=="duckdb" && source_ids.insert(package).second,
            "Unsupported or repeated relational source");
      enroll_program_files(relational_source_census(source,keyring,sql,standard_reference,math ? &*math : nullptr),
                           "duckdb","existing_or_equivalent_relational_behavior");
      continue;
    }
    if (source["kind"]=="native_file_programs") {
      static const std::regex package_name("[a-z0-9][a-z0-9_.+-]{0,80}");
      const auto &verifier=source["verifier"];
      check(std::regex_match(package,package_name) && source_ids.insert(package).second &&
            verifier.isString() && !verifier.asString().empty() && verifier.asString().size()<=80,
            "Native file source has no distinct package or verifier");
      const auto evidence=load(pinned_projection_input(source["manifest"],manifest_limit));
      const auto &declarations=evidence["declarations"];
      check(evidence["schema"]=="unllm.native-file-program-source/1" &&
            evidence["source"]["package"]==package && evidence["independent"].isObject() &&
            declarations.isArray() && declarations.size()<=4096,
            "Native file source evidence crossed the package or manifest schema");
      auto upstream_counts=object();
      std::set<std::string> identities;
      for (const auto &row : declarations) {
        const auto &identity=row["identity"];
        const auto id=sha(dump(array({package,identity}),false));
        check(identity.isObject() && !identity.empty() && identities.insert(id).second,
              "Native file source repeated or omitted a declaration identity");
        const auto upstream=row["disposition"].asString();
        check(upstream.size()<=100,"Invalid native source disposition");
        const auto state=upstream=="prepared_source_fragment_pending_materialization" ?
            "native_materialization_missing" : "native_file_family_evidence_verifier_pending";
        if (!upstream.empty()) upstream_counts[upstream]=upstream_counts[upstream].asUInt()+1;
        counts[state]=counts[state].asUInt()+1;
        all.append(object({{"source",package},{"passive_id",id},{"entry",identity},
                           {"upstream_disposition",upstream},{"status",state}}));
      }
      scanned+=declarations.size();
      source_receipts.append(object({{"id",package},{"manifest",source["manifest"]},{"verifier",verifier},
          {"upstream_dispositions",upstream_counts},{"declared",declarations.size()},
          {"qualified",0},{"candidate_attempts",0}}));
      continue;
    }
    if (source["kind"]=="standard_program_reference") {
      check(package=="ecl" && source_ids.insert(package).second,"Repeated standard program source");
      enroll_program_files(standard_program_reference_census(source,keyring),"ecl-standard-runtime",
                           "existing_or_equivalent_standard_behavior");
      continue;
    }
    if (source["kind"]=="jq_program_parts") {
      check(package=="jq" && source_ids.insert(package).second,"Repeated JSON program source");
      enroll_program_files(json_program_census(source,keyring),"jq-program","existing_or_equivalent_json_behavior");
      continue;
    }
    if (source["kind"]=="gnumeric_boxed_source" || source["kind"]=="program_source_census") {
      const bool boxed=source["kind"]=="gnumeric_boxed_source";
      if (boxed)
        check(package=="gnumeric" && source_ids.insert(package).second,"Repeated boxed program source");
      const auto census=boxed ? glean_gnumeric(source,keyring,covered) :
                                 program_source_census(source["discovery"],source_ids);
      source_receipts.append(census["report"]);
      J capsule, declarations;
      std::map<std::string,J> reviewed;
      if (boxed && source.isMember("runtime")) {
        const auto directory=boxed_runtime_directory(source["runtime"]);
        capsule=load(directory/"runtime.json");
        const auto &report=census["report"];
        // A cold source resolver stores the verified package under its digest.
        // Check the retained package too, so relocation cannot conceal changed bytes.
        (void)pinned_projection_input(capsule["source_archive"],64*1024*1024);
        check(capsule["source_archive"]["sha256"]==report["signed_binary"]["sha256"] &&
              report["host_package_matches"].asUInt()==report["host_dependencies"].size() &&
              report["host_unavailable_needed"].empty(),"Boxed runtime lease crosses the signed source or host");
        for (const auto &name : report["signed_dependency_members"].getMemberNames())
          if (name.starts_with("lib"))
            check(capsule["files"][name]==report["signed_dependency_members"][name]["elf"]["sha256"],
                  "Boxed runtime capsule changes a signed dependency");
        declarations=load(pinned_projection_input(source["reference_handoff"],manifest_limit));
        for (const auto &decl : declarations["declarations"])
          reviewed.emplace(decl["candidate_id"].asString(),decl);
        runtime["boxed-gnumeric"]=source["runtime"];
      }
      for (auto row : census["records"]) {
        auto state=row["status"].asString();
        if (capsule.isObject() && row["distinguishing_cases"].isArray()) {
          try {
            const auto key=row["reference_candidate_id"].asString();
            check(reviewed.contains(key),"Missing boxed reference identity");
            const auto &report=census["report"];
            auto source_row=object({{"package","gnumeric"},{"version","1.12.62"},{"archive",report["source_archive"]},
                {"licenses",array({"GPL-2.0-or-later"})},{"notice_members",array({report["notice_member"]})}});
            auto candidate=boxed_candidate(row,reviewed.at(key),source_row);
            const auto name=candidate["operation"].asString();
            const auto &scope=candidate["boxed"];
            check(scope["module_sha256"]==capsule["files"][scope["module"].asString()],
                  "Boxed runtime capsule is missing the exact module");
            check(!covered.contains(name) && !fresh.contains(name),"Existing or equivalent boxed behavior");
            check(jobs.size()<cap,"cohort_attempt_cap");
            const auto job="family-bulk-"+key.substr(0,24);
            check(!jobs.isMember(job),"Boxed qualification job identity repeated");
            const auto bytes=static_cast<std::uintmax_t>(dump(candidate,false).size());
            check(scheduled_bytes+bytes<=12*1024*1024,"cohort_materialization_byte_cap");
            jobs[job]=candidate;
            row["job"]=job;
            scheduled_bytes+=bytes;
            fresh.insert(name);
            state="enrolled";
          } catch (const std::exception &error) {
            state=error.what();
          }
          row["status"]=state;
        }
        all.append(row);
        counts[state]=counts[state].asUInt()+1;
      }
      scanned+=census["records"].size();
      continue;
    }
    check(std::regex_match(package,std::regex("[a-z0-9][a-z0-9_.+-]{0,80}")) && source_ids.insert(package).second &&
          source["version"].isString() && source["licenses"].isArray() && !source["licenses"].empty() &&
          source["notice_members"].isArray() && !source["notice_members"].empty(),
          "Program source lacks a distinct reviewed identity or notice");
    const auto archive=archive_input(source["archive"],512*1024*1024);
    signed_source(source,keyring,archive);
    const auto provenance=load(pinned_projection_input(source["discovery"],manifest_limit));
    const auto &declarations=provenance["declarations"];
    check(provenance["schema"]=="unllm.program-source-discovery/1" &&
          provenance["source_archive_sha256"]==source["archive"]["sha256"] && declarations.isArray() &&
          declarations.size()<=10000 && provenance["sites_scanned"].isUInt() &&
          provenance["sites_scanned"].asUInt()>=declarations.size(),"Program declaration census crossed its signed source");
    scanned+=provenance["sites_scanned"].asUInt();
    std::set<std::string> wanted;
    for (const auto &entry : source["notice_members"]) {
      check(entry.isString() && member_name(entry.asString()),"Invalid source notice member");
      wanted.insert(entry.asString());
    }
    for (const auto &decl : declarations) {
      if (decl["abi"]!=abi || decl["pending_reason"].isString()) continue;
      for (const auto *field : {"closure","semantic_evidence"})
        if (decl[field].isArray())
          for (const auto &entry : decl[field]) {
            const auto name=entry["member"].asString();
            if (member_name(name)) wanted.insert(name);
          }
      const auto domain_member=decl["input_domain"]["source"]["member"].asString();
      if (member_name(domain_member)) wanted.insert(domain_member);
    }
    const auto archived=corpus_archive_members(archive,wanted);
    auto notice_digests=object();
    for (const auto &notice : source["notice_members"])
      notice_digests[notice.asString()]=sha(archived.at(notice.asString()));

    auto source_counts=object();
    for (const auto &decl : declarations) {
      const auto &entry=decl["entry"], &semantics=decl["semantics"];
      const auto name=semantics["operation"].asString(), meaning=normalized(name),
                 symbol=entry["symbol"].asString(), member=entry["member"].asString();
      const auto id=sha(dump(array({"unllm.program-declaration/1",source["archive"]["sha256"],entry,decl["abi"]}),false));
      auto disposition=object({{"source",package},{"passive_id",id},{"entry",entry},{"meaning",name}});
      std::string state="enrolled";
      try {
        check(decl["abi"]==abi,"program_unsupported_abi");
        check(!decl["pending_reason"].isString(),"program_pending_independent_evidence");
        check(member_name(member) && entry["line"].isUInt() && entry["line"].asUInt()>0 &&
              std::regex_match(symbol,std::regex("([A-Za-z_][A-Za-z0-9_]*::)*[A-Za-z_][A-Za-z0-9_]*")),
              "program_missing_exact_declaration");
        check(std::regex_match(name,std::regex("[a-z][a-z0-9._-]{1,83}")) &&
              std::regex_match(semantics["input_mime"].asString(),std::regex("[a-z0-9._+-]+/[a-z0-9._+-]+")) &&
              !semantics["input_role"].asString().empty() && semantics["input_role"].asString().size()<=128 &&
              !semantics["output_role"].asString().empty() && semantics["output_role"].asString().size()<=128,
              "program_missing_source_semantics");
        const std::string operation="mined_program_"+meaning;
        check(!covered.contains(meaning) && !covered.contains(operation) && !covered.contains(normalized(symbol)),
              "existing_or_prepared_behavior_overlap");
        check(!fresh.contains(meaning),"equivalent_prospective_behavior");
        check(jobs.size()<cap,"cohort_attempt_cap");
        Files closure;
        const auto &parts=decl["closure"], &proof=decl["semantic_evidence"];
        check(parts.isArray() && !parts.empty() && parts.size()<=24 && proof.isArray() && !proof.empty() && proof.size()<=16,
              "program_missing_source_closure_or_semantic_evidence");
        for (const auto *rows : {&parts,&proof})
          for (const auto &bit : *rows) {
            const auto path=bit["member"].asString();
            check(archived.contains(path) && digest_value(bit["sha256"]) && bit["sha256"]==sha(archived.at(path)),
                  "program_source_member_digest_differs");
            if (rows==&parts)
              check(closure.emplace(path,archived.at(path)).second,"program_duplicate_closure_member");
            else
              check(bit["line"].isUInt() && bit["line"].asUInt()>0 &&
                    bit["line"].asUInt()<=1+std::ranges::count(archived.at(path),'\n'),
                    "program_semantic_source_line_outside_member");
          }
        check(closure.contains(member) &&
              entry["line"].asUInt()<=1+std::ranges::count(closure.at(member),'\n'),"program_source_declaration_line_outside_member");
        Closure materializer(closure);
        const auto text=materializer.expand(member);
        check(materializer.complete(),"program_closure_contains_unreachable_member");
        const auto material=sha(text);
        const auto domain=checked_domain(decl["input_domain"],archived);
        auto cases=witness_cases(decl["reference"],source["archive"],name);
        for (const auto &test : cases)
          check(within_domain(domain,test["bytes_hex"].asString()),"program_witness_outside_reviewed_domain");
        cases.append(refusal_case(domain));
        check(scheduled_bytes+text.size()+dump(cases).size()<=12*1024*1024,"cohort_materialization_byte_cap");
        const auto measured=sha(dump(array({"unllm.program-candidate/1",id,semantics,material,decl["reference"]["source"]}),false));
        const auto job="family-bulk-"+measured.substr(0,24);
        check(!jobs.isMember(job),"program_duplicate_measured_identity");
        auto candidate=object({{"family",package},{"source",source},{"runtime_id","cpp17-source"},
            {"operation",operation},{"wrapper","invoke_"+operation+"_"+id.substr(0,10)},
            {"description","Extracted C++ program operation "+name+" within its source-supported input domain"},
            {"profile",object({{"id",corpus_program_profile},{"method","program_source"},{"abi",abi},{"meaning",name},
                {"from",semantics["input_mime"]},{"scope","Input domain "+domain["kind"].asString()+" with at most "+
                  std::to_string(domain["maximum_bytes"].asUInt())+" octets. The output is a JSON string of lowercase output octets."}})},
            {"declaration",object({{"candidate_id",measured},{"passive_candidate_id",id},{"symbol",symbol},
                {"member",member},{"line",entry["line"]},{"archive_sha256",source["archive"]["sha256"]}})},
            {"materialized",object({{"text",text},{"sha256",material},{"original_members",parts},
                {"semantic_evidence",proof},{"reference_origin",decl["reference"]["origin"]},{"reference",decl["reference"]["source"]}})},
            {"semantics",semantics},{"input_domain",domain},{"cases",cases},{"program_notices",notice_digests}});
        candidate["adapter_sha256"]=sha(corpus_program_header(candidate));
        jobs[job]=candidate;
        fresh.insert(meaning);
        scheduled_bytes+=text.size()+dump(cases).size();
        disposition["job"]=job;
      } catch (const std::exception &error) {
        state=error.what();
        if (decl["pending_reason"].isString()) disposition["detail"]=decl["pending_reason"];
      }
      disposition["status"]=state;
      counts[state]=counts[state].asUInt()+1;
      source_counts[state]=source_counts[state].asUInt()+1;
      all.append(disposition);
    }
    source_receipts.append(object({{"id",package},{"source_archive",source["archive"]},{"importer_evidence",source["discovery"]},
        {"dispositions",source_counts},{"notice_sha256s",notice_digests},{"sites_scanned",provenance["sites_scanned"]}}));
  }
  const auto census=object({{"sources",targets.size()},{"sites_scanned",scanned},{"declarations",all.size()},
      {"eligible",jobs.size()},{"minimum_distinct",minimum},{"dispositions",counts}});
  auto source_scope=object({{"plan",plan_ref},{"comparison_catalogs",compared},{"reserved_evidence",plan["reserved_evidence"]},
      {"source_receipts",source_receipts},{"dispositions",all},{"counts",census}});
  if (sql) source_scope["relational_trial_counts"]=relational_counts;
  if (history.enabled())
    source_scope["cohort_history"]=object({{"inputs",history.summary()},{"decisions",history_decisions}});
  if (standard_reference) source_scope["relational_reference_policy"]=relational_reference_policy;
  if (math) source_scope["relational_independent_math"]=math_evidence;
  if (plan.isMember("standard_novelty_review"))
    source_scope["standard_novelty_review"]=plan["standard_novelty_review"];
  return object({{"schema","unllm.bulk-qualification-preflight/1"},{"approval",plan_ref},{"discovery",plan_ref},
      {"parent",plan["qualification_baseline"]},{"compiler",plan["compiler"]},{"limits",limits},{"adapter",pin(v5_root()/adapter)},
      {"probe",pin(v5_root()/transport)},{"runtime",runtime},{"numeric_scope",object({{"program_sources",source_scope}})},
      {"discovery_counts",census},{"candidates",jobs},{"counts",census},{"production_activation",false}});
}

J corpus_preflight_envelope(const Path &file,const std::string &plan_pin) {
  const auto report=corpus_discovery_preflight(file,plan_pin);
  const auto &counts=report["counts"];
  const auto &scope=report["numeric_scope"]["program_sources"];
  const auto worker=pin("/proc/self/exe");
  const auto preflight_pin=sha(dump(report));
  const auto registry=family_launch_registry();
  const auto &grant=registry["approvals"][plan_pin];
  bool approved=false;
  if (!grant.isNull()) {
    const auto decision=load(pinned_projection_input(ref(file.parent_path()/"launch-decision.txt",
          grant["decision_sha256"].asString())));
    check(grant["kind"]=="scored-corpus-batch" && decision["kind"]==grant["kind"] &&
          decision["decision"]=="approved" && decision["proposal"]==report["approval"] &&
          decision["worker_sha256"]==worker["sha256"] &&
          decision["preflight_sha256"]==preflight_pin,"Corpus preflight crossed its exact decision");
    approved=true;
  }
  const bool enough=counts["eligible"].asUInt()>=counts["minimum_distinct"].asUInt();
  auto envelope=object({{"schema","unllm.corpus-mining-preflight/1"},{"plan",report["approval"]},{"parent",report["parent"]},
      {"worker_sha256",worker["sha256"]},{"preflight_sha256",preflight_pin},{"counts",counts},{"source_scope",scope},
      {"eligible_to_launch",enough && approved},{"authority_present",approved},
      {"first_blocker",enough ? (approved ? "" : "missing_exact_launch_decision") : "insufficient_independently_supported_source_programs"},
      {"candidate_attempts",0},{"production_activation",false}});
  if (scope.isMember("relational_trial_counts"))
    envelope["jobs"]=report["candidates"];
  return envelope;
}
} // namespace v5
