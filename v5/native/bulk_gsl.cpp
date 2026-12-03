#include "bulk_qualification.hpp"
#include "bundle.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QTemporaryDir>
#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <limits>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr auto compiler="/usr/bin/g++-15";
constexpr auto adapter="native/bulk_gsl_file.hpp";
constexpr auto common_adapter="native/bulk_native_file.hpp";
constexpr auto transport="fixtures/bulk-api-adapter.hpp";
constexpr auto result_member="usr/include/gsl/gsl_sf_result.h";

J file_ref(const Path &path,const std::string &pin) {
  return object({{"path",path.string()},{"sha256",pin}});
}
J pin(const Path &path) { return file_ref(path,digest(path)); }

Path archive_path(const J &ref) {
  const Path path=ref["path"].asString();
  if (path.parent_path()!="/var/cache/pacman/pkg")
    return pinned_projection_input(ref,32*1024*1024);
  check(fs::canonical(path)==path && fs::is_regular_file(path) && fs::file_size(path)<=512*1024*1024 &&
        ref==pin(path),"GSL dependency archive input changed");
  return path;
}

void verify_signature(const Path &archive,const Path &signature,const Path &keys,const Path &scratch,const J &signer) {
  const auto status=run({"/usr/bin/gpgv","--homedir",scratch,"--keyring",keys,"--status-fd","1",signature,archive},
                        {.seconds=25,.max_output_bytes=65536});
  check(status.find("[GNUPG:] VALIDSIG "+signer.asString()+" ")!=status.npos,"GSL signed archive provenance changed");
}

J replay_reference(const J &grant,const Path &work) {
  const auto exe=pinned_projection_input(grant["independent_oracle"],16*1024*1024);
  const auto inputs=pinned_projection_input(grant["reference_inputs"]);
  const auto partition=pinned_projection_input(grant["reference_partition"]);
  const auto manifest=pinned_projection_input(grant["reference_manifest"],16*1024*1024);
  const auto corpus=runs.parent_path().parent_path();
  const auto compiled=root.parent_path()/"brick-miner-v5-gsl-reference/src/host/common.cpp";
  return parse(run({"bwrap","--unshare-all","--uid","1000","--gid","1000","--die-with-parent","--new-session","--clearenv",
      "--setenv","PATH","/usr/bin","--setenv","HOME","/tmp","--setenv","LC_ALL","C",
      "--ro-bind","/usr","/usr","--ro-bind","/etc","/etc","--symlink","usr/lib","/lib",
      "--symlink","usr/lib","/lib64","--dev","/dev","--proc","/proc","--tmpfs","/tmp",
      "--ro-bind",corpus,corpus,"--ro-bind",compiled,compiled,"--bind",work,"/work","--chdir","/work",
      exe,"verify",inputs,grant["reference_inputs"]["sha256"].asString(),"/work",partition,
      grant["reference_partition"]["sha256"].asString(),manifest,grant["reference_manifest"]["sha256"].asString()},
      {.seconds=140,.max_output_bytes=131072}));
}

std::string member_sha(const Path &archive,const std::string &member) {
  const auto answer=run({"/usr/bin/bash","-c","set -o pipefail; bsdtar -xOf \"$1\" \"$2\" | sha256sum",
      "gsl",archive,member},{.seconds=30,.max_output_bytes=256});
  return answer.substr(0,64);
}

J verify_runtimes(const J &grant,const Path &work,const std::map<std::string,Path> &archives) {
  const std::map<std::string,std::string> packages{{"libgsl.so.28","gsl"},{"libcblas.so.3","cblas"},
      {"libblas.so.3","blas"},{"libgfortran.so.5","libgfortran"},{"libstdc++.so.6","libstdc++"},
      {"libgcc_s.so.1","libgcc"},{"libm.so.6","glibc"},{"libc.so.6","glibc"},{"ld-linux-x86-64.so.2","glibc"}};
  auto verified=object();
  for (const auto &row : grant["runtimes"]) {
    const Path path=row["path"].asString();
    const auto file=path.filename().string();
    const auto name=row.get("soname",file.starts_with("libstdc++.so.6.") ? "libstdc++.so.6" : file).asString();
    check(packages.contains(name) && !verified.isMember(name) && fs::canonical(path)==path &&
          row["signed_member"]=="usr/lib/"+file && row["sha256"]==digest(path) &&
          row["sha256"]==member_sha(archives.at(packages.at(name)),row["signed_member"].asString()),
          "GSL approved runtime crossed its signed archive member");
    const auto elf=run({"/usr/bin/readelf","--dynamic","--wide",path},{.seconds=10,.max_output_bytes=32768});
    check(elf.find("Library soname: ["+name+"]")!=elf.npos,"Signed GSL runtime SONAME differs");
    verified[name]=file_ref(path,row["sha256"].asString());
  }
  check(verified.size()==packages.size(),"Incomplete GSL signed runtime closure");
  const auto &loader=verified["ld-linux-x86-64.so.2"];
  const auto path=verified["libgsl.so.28"]["path"].asString();
  std::istringstream resolution(run({loader["path"].asString(),"--list",path},
      {.cwd=work,.seconds=10,.max_output_bytes=65536}));
  std::set<std::string> seen;
  for (std::string line;std::getline(resolution,line);) {
    std::istringstream fields(line);
    std::string name,arrow,resolved;
    if (!(fields>>name>>arrow>>resolved) || arrow!="=>") continue;
    check(verified.isMember(name) && fs::canonical(resolved)==Path(verified[name]["path"].asString()),
          "GSL BLAS or Fortran dependency resolves outside approved closure");
    seen.insert(name);
  }
  const std::set<std::string> expected{"libcblas.so.3","libblas.so.3","libgfortran.so.5","libgcc_s.so.1","libm.so.6","libc.so.6"};
  check(seen==expected,"GSL ELF did not resolve the complete reviewed dependency chain");
  return verified;
}

J saved_notices(const J &sources,const std::map<std::string,Path> &archives) {
  auto result=object();
  for (const auto &source : sources)
    for (const auto &notice : source["notice_members"]) {
      const auto name=notice.asString(), package=source["package"].asString();
      auto notice_archive=archives.at(package);
      auto member=name;
      auto locator=J();
      if (package=="gcc15") {
        const auto listed=run({"/usr/bin/bsdtar","-tvf",notice_archive,name},
                              {.seconds=10,.max_output_bytes=8192});
        check(listed.starts_with("l") &&
              listed.ends_with(name+" -> /usr/share/licenses/gcc-libs/RUNTIME.LIBRARY.EXCEPTION\n"),
              "Signed GCC runtime exception locator changed");
        locator=object({{"archive",source["archive"]},{"member",name},
                        {"target","/usr/share/licenses/gcc-libs/RUNTIME.LIBRARY.EXCEPTION"}});
        notice_archive=archives.at("libgcc");
        member="usr/share/licenses/libgcc/RUNTIME.LIBRARY.EXCEPTION";
      }
      const auto data=packaged_evidence_members(notice_archive,{member}).at(member);
      check(!data.empty() && !result.isMember(package),"Invalid or repeated GSL dependency notice");
      result[package]=object({{"sha256",sha(data)},{"archive",pin(notice_archive)},{"member",member},{"text",data}});
      if (!locator.isNull()) result[package]["locator"]=locator;
    }
  return result;
}

J profile_layout(const J &decl) {
  const auto &parameters=decl["parameters"];
  const auto result=decl["return_type"].asString();
  const bool status=result=="int";
  if ((!status && result!="double") || parameters.empty() || parameters.size()>(status ? 5u : 4u))
    return {};
  auto roles=array();
  for (unsigned i=0;i<parameters.size();++i) {
    const auto &p=parameters[i];
    auto type=p["type"].asString();
    if (type.starts_with("const ")) type.erase(0,6);
    if (status && i+1==parameters.size()) {
      if (type!="gsl_sf_result *") return {};
    } else {
      const std::map<std::string,std::string> types{{"double","binary64"},{"int","int32"},
          {"unsigned int","uint32"},{"gsl_mode_t","mode"}};
      if (!types.contains(type) || p["name"].asString().empty()) return {};
      roles.append(object({{"name",p["name"]},{"type",types.at(type)}}));
    }
  }
  if (roles.empty()) return {};
  return object({{"roles",roles},{"result",status ? "gsl_sf_result.val" : "return"}});
}

Strings parameter_types(const J &layout) {
  const std::map<std::string,std::string> types{{"binary64","double"},{"int32","int"},{"uint32","unsigned int"},{"mode","unsigned int"}};
  Strings result;
  for (const auto &role : layout["roles"])
    result.push_back(types.at(role["type"].asString()));
  if (layout["result"]=="gsl_sf_result.val") result.push_back("gsl_sf_result *");
  return result;
}

std::string function_type(const J &layout) {
  return std::string(layout["result"]=="gsl_sf_result.val" ? "int" : "double")+" (*)("+join(parameter_types(layout),", ")+")";
}

std::string bits_of(double value) {
  std::ostringstream text;
  text << std::hex << std::bit_cast<std::uint64_t>(value);
  auto bits=text.str();
  return std::string(16-bits.size(),'0')+bits;
}

J encode_tuple(const J &roles,const J &row) {
  const auto &values=row["inputs"];
  if (values.size()!=roles.size()) return {};
  auto wire=array();
  for (unsigned i=0;i<values.size();++i) {
    const auto &value=values[i], &role=roles[i];
    const auto kind=role["type"].asString();
    const auto number=value["value"].asDouble();
    const auto declared=value["type"].asString();
    if (value["name"]!=role["name"] || value["position"].asUInt()!=i || !std::isfinite(number)) return {};
    if (kind=="binary64") {
      if (declared!="binary64" || std::abs(number)>1e6 || value["binary64_hex"]!=bits_of(number)) return {};
      wire.append(value["binary64_hex"]);
    } else {
      const double least=kind=="int32" ? std::numeric_limits<int>::min() : 0;
      const double greatest=kind=="int32" ? static_cast<double>(std::numeric_limits<int>::max()) :
          kind=="mode" ? 0 : std::numeric_limits<unsigned>::max();
      if ((kind=="mode" ? declared!="gsl_mode_double" && declared!="uint32" : declared!=kind) ||
          std::trunc(number)!=number || number<least || number>greatest) return {};
      wire.append(static_cast<Json::Int64>(number));
    }
  }
  return wire;
}

J comparator(const J &row) {
  const auto &expected=row["expected"], &proof=row["proof"];
  const auto abs=expected["absolute_tolerance"].asDouble(), rel=expected["relative_tolerance"].asDouble();
  check(expected["type"]=="binary64" && expected["comparison"]=="absolute_plus_relative" &&
        expected["binary64_hex"]==bits_of(expected["value"].asDouble()) && std::isfinite(expected["value"].asDouble()) &&
        abs>=0 && abs<=1e-6 && rel>0 && rel<=1e-6 && proof["precisions_bits"]==array({256,384}),
        "GSL independent tolerance or rounding evidence changed");
  auto compare=object({{"mode","gsl_absolute_plus_relative"},{"absolute",abs},{"relative",rel}});
  if (proof["source_expected"].isNumeric()) {
    const auto tol=proof["source_tolerance"].asDouble();
    check(proof["source_tolerance_kind"]=="relative" && tol>0 && tol<=1e-6 &&
          std::isfinite(proof["source_expected"].asDouble()),"GSL signed comparison escaped bounded source tolerance");
    compare["source_expected"]=bits_of(proof["source_expected"].asDouble());
    compare["source_relative"]=tol;
  }
  return compare;
}

J pack_cases(const J &rows) {
  auto arguments=array(), results=array(), comparisons=array();
  for (const auto &row : rows) {
    arguments.append(row["args"]);
    results.append(row["expected"]["binary64_hex"]);
    comparisons.append(comparator(row));
  }
  return object({{"bytes",dump(arguments,false)},{"expected",results},{"native_comparators",comparisons},
                 {"independent_cases_sha256",sha(dump(rows))}});
}

J profile_cases(const J &profile,const J &layout,const J &sites,const J &files) {
  auto rows=object();
  for (const auto &entry : profile["cases"]) {
    const auto &proof=entry["proof"], &expected=entry["expected"];
    const auto id=entry["case_id"].asString(), site=proof["source_case_id"].asString();
    const auto identity=array({"unllm.gsl-case/1",profile["candidate_id"],entry["inputs"]});
    const auto &witness=sites[site];
    check(witness.isObject() &&
          (witness["disposition"]=="independently_crosschecked_exact_inputs" ||
           witness["disposition"]=="independent_from_signed_input_grid") &&
          witness["symbol"]==profile["symbol"] && witness["case_id"]==id && witness["member"]==proof["member"] &&
          witness["line"]==proof["line"] && files[proof["member"].asString()]==proof["member_sha256"] &&
          !proof["independent_oracle"].asString().empty() && !rows.isMember(id) &&
          sha(dump(identity,false))==id,"GSL independent case crossed signed source evidence");
    const auto args=encode_tuple(layout["roles"],entry);
    if (args.isNull() || expected["path"]!=layout["result"] ||
        (layout["result"]=="gsl_sf_result.val" && expected["status"]!=object({{"name","GSL_SUCCESS"},{"value",0}})))
      continue;
    auto row=entry;
    row["args"]=args;
    rows[id]=row;
  }
  return rows;
}

J compare_catalogs(const J &grant,std::set<std::string> &covered) {
  auto catalogs=grant["comparison_catalogs"], result=array();
  catalogs.append(grant["qualification_baseline"]);
  for (const auto &catalog : catalogs) {
    const Path dir=catalog["path"].asString(), raw=dir/"bundle/providers/contracts.json";
    check_corpus(dir);
    const auto manifest=load(dir/"manifest.json");
    check(catalog["sha256"]==digest(dir/"manifest.json") &&
          manifest["files"]["bundle/providers/contracts.json"]==digest(raw),"GSL comparison catalog pin differs");
    const auto rows=load(raw)["providers"];
    for (const auto &row : rows)
      for (const auto *key : {"id","effect","call"})
        if (row[key].isString()) covered.insert(row[key].asString());
    result.append(object({{"catalog",catalog},{"raw_rows",rows.size()}}));
  }
  return result;
}

J contrast(const J &picked,const std::map<std::string,std::pair<J,J>> &views) {
  auto evidence=array();
  for (const auto &row : picked["native_cases"]) {
    const auto candidate=picked["operation"].asString();
    const auto &args=row["args"];
    const auto expected=row["expected"]["value"].asDouble();
    const double margin=row["expected"]["absolute_tolerance"].asDouble()+
                        row["expected"]["relative_tolerance"].asDouble()*std::abs(expected);
    for (const auto &[operation,view] : views) {
      if (operation==candidate || parameter_types(view.first)!=parameter_types(picked["profile"]["layout"])) continue;
      for (const auto &other : view.second) {
        if (dump(other["args"],false)!=dump(args,false)) continue;
        const auto rival=other["expected"]["value"].asDouble();
        const auto tolerance=other["expected"]["absolute_tolerance"].asDouble()+
                             other["expected"]["relative_tolerance"].asDouble()*std::abs(rival);
        if (std::abs(expected-rival)>margin+tolerance) {
          evidence.append(object({{"role","same_shape_different_meaning"},{"case",row["case_id"]},
              {"other_operation",operation},{"other_case",other["case_id"]},{"other_expected",other["expected"]["binary64_hex"]}}));
          break;
        }
      }
      if (!evidence.empty()) break;
    }
    if (!evidence.empty()) break;
  }
  return evidence;
}
} // namespace

std::string gsl_candidate_header(const J &candidate,const J &runtime) {
  const auto symbol=candidate["declaration"]["symbol"].asString(), wrapper=candidate["wrapper"].asString();
  const auto &layout=candidate["profile"]["layout"], &result_header=candidate["result_header"];
  check(candidate["profile"]["id"]==gsl_bulk_profile && wrapper.starts_with("invoke_native_gsl_") &&
        std::regex_match(wrapper,std::regex("[a-z0-9_]+")) &&
        std::regex_match(symbol,std::regex("gsl_(sf|cdf)_[A-Za-z0-9_]+")) &&
        sha(result_header["text"].asString())==result_header["sha256"].asString(),"Invalid GSL adapter scope");
  std::string code=bytes(v5_root()/transport)+
      "\n#ifndef BRICK_MINER_NATIVE_FILE_ADAPTER\n#define BRICK_MINER_NATIVE_FILE_ADAPTER\n"+
      bytes(v5_root()/common_adapter)+"\n#endif\n"+result_header["text"].asString()+
      "\n#ifndef BRICK_MINER_GSL_FILE_ADAPTER\n#define BRICK_MINER_GSL_FILE_ADAPTER\n"+
      bytes(v5_root()/adapter)+"\n#endif\nnamespace brick_miner {\n";
  Strings args, pins;
  for (const auto &name : runtime.getMemberNames()) {
    if (name.find(".so.")==name.npos) continue;
    const auto &entry=runtime[name];
    pins.push_back("{"+dump(entry["path"],false)+","+dump(entry["sha256"],false)+"}");
  }
  check(pins.size()==9,"Unexpected GSL wrapper runtime pins");
  const auto &gsl=runtime["libgsl.so.28"];
  const auto types=parameter_types(layout);
  for (unsigned i=0;i<layout["roles"].size();++i) {
    const auto index="row["+std::to_string(i)+"]";
    args.push_back(types[i]=="double" ? "bulk_gsl::finite_double("+index+")" :
        "bulk_gsl::integer<"+types[i]+">("+index+")");
  }
  return code+"inline void "+wrapper+"(const char *input,const char *output) {\n"
      "  const std::array<bulk_gsl::LibraryPin,9> libraries{{"+join(pins,",")+"}};\n"
      "  bulk_gsl::file<"+function_type(layout)+">(input,output,"+dump(J(symbol),false)+",{"+
      dump(gsl["path"],false)+","+dump(gsl["sha256"],false)+"},libraries,"+
      dump(J(dump(candidate["admitted_domain"],false)),false)+",\n"
      "    [](const QJsonArray &row) { return std::tuple{"+join(args,",")+"}; });\n}\n}\n";
}

J gsl_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin) {
  const auto &grant=authority["spec"], &target=grant["sources"][0u], &manifest=grant["reference_manifest"];
  const auto input=file_ref(inventory,inventory_pin);
  check(input==grant["source_inventory"] && input==grant["selection_manifest"] && grant["compiler"]==pin(compiler),
        "GSL selection or compiler differs from grant");
  const auto selection=load(pinned_projection_input(input));
  const auto references=load(pinned_projection_input(manifest,16*1024*1024));
  const auto partition=load(pinned_projection_input(grant["reference_partition"]));
  const auto sources=load(pinned_projection_input(grant["reference_inputs"]));
  const auto handoff=load(pinned_projection_input(grant["reference_handoff"]));
  const auto audit=load(pinned_projection_input(grant["reference_audit"]));
  const auto inherited=load(pinned_projection_input(grant["parent_return"],8*1024*1024));
  (void)pinned_projection_input(grant["parent_check"]);
  (void)pinned_projection_input(grant["reference_seal"]);
  (void)pinned_projection_input(grant["source_provenance"]);
  const auto &groups=selection["proposed_worker_batch"], &counts=references["counts"];
  const auto target_signature=references["source_origins"]["signature_status"][1u].asString();
  check(grant["source_provenance"]["sha256"]==grant["reference_inputs"]["sha256"] &&
        references["schema"]=="unllm.gsl-reference/1" && references["mode"]=="full" &&
        references["partition_sha256"]==sha(dump(partition,false)) && references["source_origins"]["pins"]==sources &&
        counts["qualification_credit"]==0 && counts["target_executions"]==0 &&
        handoff["pins"]["full_manifest"]==manifest["sha256"] &&
        handoff["pins"]["producer"]==grant["independent_oracle"]["sha256"] &&
        audit["violations"].empty() && audit["groups"].asUInt()==groups.size() &&
        groups.size()==grant["acceptance"]["cohort_size"].asUInt() &&
        groups.size()==grant["limits"]["max_attempted_candidates"].asUInt() &&
        inherited["catalog"]==grant["qualification_baseline"] &&
        target["package"]=="gsl" && target["archive"]==sources["target"] && target["signature"]==sources["target_signature"] &&
        target_signature.starts_with("[GNUPG:] VALIDSIG "+target["signer"].asString()+" ") &&
        target_signature.ends_with(" "+sources["target_signer"].asString()) &&
        grant["source_keyring"]==sources["target_keyring"] &&
        grant["upstream_source"]==sources["source"] && grant["upstream_signature"]==sources["source_signature"] &&
        grant["upstream_notice"]==sources["license"] && target["licenses"]==sources["license"]["package"],
        "GSL references, baseline or rights crossed the bound batch");
  const auto pattern=runs/"v5-gsl-preflight-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir temporary(QString::fromStdString(pattern.string()));
  check(temporary.isValid(),"Cannot allocate GSL verification scratch");
  const Path work=temporary.path().toStdString();
  const auto replay=replay_reference(grant,work);
  check(replay["status"]=="verified" && replay["sha256"]==manifest["sha256"] && dump(replay["counts"])==dump(counts),
        "Signed independent GSL data failed reproduction");
  const auto keys=pinned_projection_input(grant["source_keyring"],8*1024*1024);
  std::map<std::string,Path> archives;
  for (const auto &source : grant["sources"]) {
    const auto archive=archive_path(source["archive"]);
    verify_signature(archive,archive_path(source["signature"]),keys,work,source["signer"]);
    check(archives.emplace(source["package"].asString(),archive).second,"Duplicate GSL source identity");
  }
  const auto upstream=archive_path(grant["upstream_source"]);
  const auto &notice=grant["upstream_notice"];
  const auto notice_text=run({"/usr/bin/bsdtar","-xOf",upstream,notice["source_member"].asString()},
                             {.seconds=15,.max_output_bytes=1024*1024});
  check(sha(notice_text)==notice["sha256"].asString(),"GSL upstream COPYING differs");
  auto runtime=verify_runtimes(grant,work,archives);
  check(runtime["libgsl.so.28"]["sha256"]==references["source_origins"]["target_elf_sha256"],
        "GSL qualified runtime differs from declaration oracle");
  const auto driver=fs::canonical(compiler);
  auto frontend=run({compiler,"-print-prog-name=cc1plus"},{.seconds=10,.max_output_bytes=8192});
  frontend.erase(frontend.find_last_not_of("\r\n")+1);
  const auto backend=fs::canonical(frontend);
  check(member_sha(archives.at("gcc15"),"usr/bin/c++-15")==digest(driver) &&
        member_sha(archives.at("gcc15"),backend.lexically_relative("/").generic_string())==digest(backend),
        "GSL compiler or frontend crossed signed bits");
  runtime["compiler_frontend"]=pin(backend);
  runtime["native_adapter_base"]=pin(v5_root()/common_adapter);
  const auto closure=sha(dump(runtime));

  const auto archive=archives.at("gsl");
  const auto includes=work/"include-pack";
  fs::create_directory(includes);
  run({"/usr/bin/bsdtar","--no-same-owner","-xf",archive,"usr/include/gsl"},
      {.cwd=includes,.seconds=25,.max_output_bytes=65536});
  const auto result_text=bytes(includes/result_member);
  const auto result_header=object({{"text",result_text},{"sha256",sha(result_text)},{"member",result_member}});
  auto files=object(), sites=object();
  unsigned disputes=0;
  for (const auto &entry : references["files"])
    files[entry["member"].asString()]=entry["sha256"];
  for (const auto &site : references["sites"]) {
    const auto id=site["source_case_id"].asString();
    if (!id.empty()) sites[id]=site;
    disputes+=site["disposition"]=="independent_and_signed_expected_disagree";
  }
  check(disputes==counts["dispositions"]["independent_and_signed_expected_disagree"].asUInt(),
        "GSL disputed input census differs");

  const auto &declarations=partition["declarations"];
  auto crosswalk=object();
  for (const auto &symbol : declarations.getMemberNames()) {
    const auto &decl=declarations[symbol], &link=references["candidate_reconciliation"][symbol];
    const auto id=decl["candidate_id"].asString();
    check(decl["symbol"]==symbol && link["candidate_id"]==id && !crosswalk.isMember(id),
          "GSL passive declaration is unjoined");
    crosswalk[id]=object({{"declaration_sha256",id},{"status","outside_approved_selection"},{"reference_disposition",link["disposition"]}});
  }
  check(crosswalk.size()==counts["signed_declarations"].asUInt(),"GSL signed declaration census does not match its source");
  std::set<std::string> covered, approved_groups, selected_ids;
  const auto comparisons=compare_catalogs(grant,covered);
  const auto listed=strings(grant["allowed_groups"]);
  const std::set<std::string> expected_groups(listed.begin(),listed.end());
  auto jobs=object(), group_dispositions=object(), disposition_totals=object();
  std::map<std::string,std::pair<J,J>> contrast_views;
  unsigned selected_cases=0, enrolled_cases=0;
  std::string abi="#include <gsl/gsl_sf.h>\n#include <gsl/gsl_cdf.h>\n#include <gsl/gsl_errno.h>\n#include <type_traits>\n"
     "static_assert(std::is_same_v<decltype(&gsl_set_error_handler),gsl_error_handler_t*(*)(gsl_error_handler_t*)>);\n"
     "static_assert(std::is_same_v<decltype(&gsl_set_error_handler_off),gsl_error_handler_t*(*)()>);\n"
     "static_assert(GSL_SUCCESS==0 && sizeof(gsl_sf_result)==2*sizeof(double));\n";
  for (const auto &selected : groups) {
    const auto group=selected["group"].asString(), symbol=selected["symbol"].asString(), id=selected["candidate_id"].asString();
    const auto &decl=declarations[symbol], &profile=references["profiles"][id], &chosen=selected["selected_case_ids"];
    const auto header=decl["header"].asString();
    check(expected_groups.contains(group) && approved_groups.insert(group).second && selected_ids.insert(id).second &&
          decl["candidate_id"]==id && decl["defined_elf_function"]==true &&
          std::regex_match(symbol,std::regex("gsl_(sf|cdf)_[A-Za-z0-9_]+")) &&
          profile["candidate_id"]==id && selected["family"]==profile["family"] && profile["symbol"]==symbol &&
          profile["group"]==group && profile["discriminators"]["ready"]==true &&
          chosen.isArray() && chosen.size()>=2 && chosen.size()<=64 &&
          selected["all_reference_cases"].asUInt()==profile["cases"].size() &&
          sha(dump(array({"unllm.gsl-candidate/1",target["archive"]["sha256"],header,decl["header_sha256"],
                         decl["line"],decl["column"],symbol,decl["canonical"]}),false))==id &&
          header.starts_with("usr/include/gsl/") && Path(header).lexically_normal()==Path(header) &&
          decl["header_sha256"]==digest(includes/header),"GSL selection crossed signed declaration or reference identity");
    auto &decision=group_dispositions[group];
    auto &link=crosswalk[id];
    decision=object({{"passive_id",id},{"reference_rows",chosen.size()}});
    selected_cases+=chosen.size();

    auto operation=group;
    std::ranges::transform(operation,operation.begin(),[](char c) {
      return c=='.' ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    });
    operation="native_gsl_"+operation;
    const auto layout=profile_layout(decl);
    std::string disposition;
    if (covered.contains(operation) || covered.contains(symbol) || covered.contains(group))
      disposition="current_catalog_overlap";
    else if (layout.isNull())
      disposition="unsupported_scalar_abi";

    if (disposition.empty()) {
      const auto rows=profile_cases(profile,layout,sites,files);
      auto frozen=array(), extra=array(), allowed=array();
      std::set<std::string> chosen_ids, tuple_keys;
      for (const auto &key : chosen) {
        const auto cid=key.asString();
        check(chosen_ids.insert(cid).second,"Duplicate GSL selected witness");
        if (rows.isMember(cid)) frozen.append(rows[cid]);
      }
      for (const auto &item : profile["cases"]) {
        const auto cid=item["case_id"].asString();
        if (!rows.isMember(cid)) continue;
        const auto &row=rows[cid];
        if (tuple_keys.insert(dump(row["args"],false)).second) allowed.append(row["args"]);
        if (!chosen_ids.contains(cid) && extra.size()<3) extra.append(row);
      }
      if (frozen.size()!=chosen.size()) {
        disposition="unsupported_or_unverified_frozen_projection";
      } else {
        const auto measured=sha(dump(array({"unllm.gsl-bulk-candidate/1",id,decl["canonical"],closure,group}),false));
        const auto job="family-bulk-"+measured.substr(0,24);
        auto declaration=decl;
        declaration["passive_candidate_id"]=id;
        declaration["candidate_id"]=measured;
        declaration["member"]=header;
        declaration["archive_sha256"]=target["archive"]["sha256"];
        const auto scope="Exact ordered argument tuples from the signed and independently reproduced "+group+
           " profile. Bulk JSON input uses binary64 bit strings, exact integers and fixed precision modes. "+
           (layout["result"]=="return" ? "Finite binary64 return." : "Success status and initialized finite gsl_sf_result.val.");
        auto candidate=object({{"family","gsl"},{"runtime_id","libgsl.so.28"},{"declaration",declaration},
            {"source",target},{"profile",object({{"id",gsl_bulk_profile},{"from","application/json"},{"method","gsl_scalar"},
                {"meaning",group},{"layout",layout},{"scope",scope}})},
            {"operation",operation},{"description","GSL "+symbol+" for "+group+" on a reviewed finite argument grid"},
            {"wrapper","invoke_"+operation+"_"+id.substr(0,10)},{"profile_id",group},{"implementation_sha256",closure},
            {"native_cases",frozen},{"cases",array({pack_cases(frozen)})},{"admitted_domain",allowed},{"result_header",result_header}});
        if (!extra.empty()) candidate["transfer_cases"]=array({pack_cases(extra)});
        candidate["adapter_sha256"]=sha(gsl_candidate_header(candidate,runtime));
        abi+="static_assert(std::is_same_v<decltype(&::"+symbol+"),"+function_type(layout)+">);\n";
        check(!jobs.isMember(job) && std::regex_match(operation,std::regex("[a-z0-9_]+")),"Repeated or unsafe GSL operation identity");
        contrast_views.emplace(operation,std::make_pair(layout,rows));
        jobs[job]=candidate;
        link["measured_candidate_id"]=measured;
        link["implementation_sha256"]=closure;
        link["family"]="gsl_scalar";
        link["behavior"]=group;
        link["job"]=job;
        decision["job"]=job;
        enrolled_cases+=frozen.size();
        disposition="enrolled";
      }
    }
    decision["status"]=disposition;
    link["status"]=disposition;
    disposition_totals[disposition]=disposition_totals[disposition].asUInt()+1;
  }
  check(approved_groups==expected_groups && selected_cases==selection["proposed_worker_cases"].asUInt() &&
        !jobs.empty(),"GSL approved selection did not account for every witness");
  unsigned contrasted=0;
  for (auto &candidate : jobs) {
    const auto disagreements=contrast(candidate,contrast_views);
    candidate["nearby_contrasts"]=disagreements;
    contrasted+=!disagreements.empty();
  }
  save(work/"declarations.cpp",abi);
  run({compiler,"-std=c++17","-pedantic-errors","-fsyntax-only","-I",includes/"usr/include",work/"declarations.cpp"},
      {.seconds=30,.max_output_bytes=262144});

  const auto census=object({{"signed_declarations",declarations.size()},{"reference_cases",counts["cases"]},
      {"prospective_groups",groups.size()},{"selected_witnesses",selected_cases},{"excluded_disagreements",disputes},
      {"eligible",jobs.size()},{"enrolled_cases",enrolled_cases},{"same_tuple_nearby_contrasts",contrasted},
      {"dispositions",disposition_totals}});
  const auto scope=object({{"native_type","gsl_scalar"},{"reference_manifest",manifest},
      {"reference_partition",grant["reference_partition"]},{"reference_handoff",grant["reference_handoff"]},
      {"verified_reference",replay},{"catalog_comparison",comparisons},{"crosswalk_sha256",sha(dump(crosswalk))},
      {"implementation_sha256",closure},{"group_dispositions",group_dispositions},
      {"runtime_exception_notices",saved_notices(grant["sources"],archives)},
      {"donor_license",object({{"sha256",notice["sha256"]},{"text",notice_text},{"member",notice["source_member"]}})}});
  return object({{"schema","unllm.bulk-qualification-preflight/1"},{"approval",authority["proposal"]},
      {"decision",authority["decision"]},{"discovery",input},{"parent",grant["qualification_baseline"]},
      {"compiler",grant["compiler"]},{"limits",grant["limits"]},{"adapter",pin(v5_root()/adapter)},{"probe",pin(v5_root()/transport)},
      {"runtime",runtime},{"native_scope",scope},{"discovery_counts",counts},{"candidates",jobs},
      {"passive_crosswalk",crosswalk},{"counts",census},{"production_activation",false}});
}
} // namespace v5
