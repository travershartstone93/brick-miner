#include "boxed_qualification.hpp"
#include "sqlite_projection.hpp"
#include "bulk_qualification.hpp"
#include <algorithm>
#include <QTemporaryDir>
#include <QLockFile>
#include <cmath>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
std::string json_literal(const J &part) { return dump(part,false,true); }
J pin(const Path &file) { return object({{"path",file.string()},{"sha256",digest(file)}}); }
constexpr auto development_grant="850bba0a7b0667278c7381b059ec9a07c88ffda60a88761e880ca6f3b0ca0c2d";

std::string scalar_kind(const std::string &type) {
  static const std::map<std::string,std::string> kinds{
      {"Number","number"},{"Integer","number"},{"Currency","number"},{"Percentage","number"},
      {"Date","number"},{"Time","number"},{"ByteLength","number"},{"Complex","text"},
      {"Text","text"},{"Logical","logical"},{"Any","scalar"},{"Scalar","scalar"}};
  const auto found=kinds.find(type);
  return found==kinds.end() ? std::string{} : found->second;
}

bool compatible(const J &value,const std::string &kind) {
  const auto scalar=[](const J &item,const std::string &t) {
    return (item.isNumeric() && (t=="number" || t=="scalar")) ||
           (item.isBool() && (t=="logical" || t=="scalar")) ||
           (item.isString() && item.asString().size()<=4096 && item.asString().find('\0')==std::string::npos &&
            (t=="text" || t=="scalar"));
  };
  if (!kind.ends_with("_range")) return scalar(value,kind);
  if (!value.isArray() || value.empty() || value.size()>128) return false;
  const auto element=kind.substr(0,kind.size()-6);
  if (!value[0u].isArray()) return std::ranges::all_of(value,[&](const auto &cell) { return scalar(cell,element); });
  const auto width=value[0u].size();
  return width>0 && width<=128 && std::ranges::all_of(value,[&](const auto &row) {
    return row.isArray() && row.size()==width && std::ranges::all_of(row,[&](const auto &cell) { return scalar(cell,element); });
  });
}
} // namespace

Path boxed_runtime_directory(const J &runtime) {
  const auto file=pinned_projection_input(object({{"path",runtime["path"]},{"sha256",runtime["sha256"]}}));
  const auto data=load(file);
  const auto dir=file.parent_path();
  check(data["schema"]=="unllm.boxed-runtime/1" && data["files"].isObject() &&
        data["files"].isMember("libv5-boxed-gnumeric.so") && data["files"].size()<=32,
        "Invalid frozen Gnumeric runtime");
  for (const auto &member : data["files"].getMemberNames()) {
    const auto path=project_file(dir,member);
    check(data["files"][member]==digest(path),"Frozen boxed runtime member differs: "+member);
  }
  for (const auto &entry : fs::recursive_directory_iterator(dir)) {
    const auto member=entry.path().lexically_relative(dir).generic_string();
    check(!entry.is_symlink() &&
          (entry.is_directory() || (entry.is_regular_file() &&
           (member=="runtime.json" || data["files"].isMember(member)))),
          "Unlisted payload in the frozen boxed runtime");
  }
  return dir;
}

J boxed_candidate(const J &passive,const J &declaration,const J &source) {
  const auto &plugin=passive["plugin_entry"], &standard=declaration["standard"];
  const auto raw=declaration["argument_abi"].asString(), name=declaration["registered_name"].asString();
  const auto module="plugins/"+declaration["plugin"].asString()+"/"+Path(plugin["elf_member"].asString()).filename().string();
  const auto operation=standard["operation"].asString();
  check(std::regex_match(raw,std::regex("[fbSsAE]+(\\|[fbSsAE]+)?|\\|[fbSsAE]+")) &&
        std::regex_match(name,std::regex("[a-z][a-z0-9_.]*")) && plugin["elf_sha256"].isString() &&
        plugin["descriptor"]==declaration["descriptor_symbol"] && passive["reference_candidate_id"]==declaration["candidate_id"] &&
        passive["argument_signature"]==raw && !operation.empty(),"boxed ABI or source identity is outside the profile");
  const auto optional=raw.find('|'), required=optional==raw.npos ? raw.size() : optional;
  const auto result=scalar_kind(standard["result"].asString());
  check(!result.empty(),"boxed result type is outside the scalar profile");
  const auto &tokens=passive["normative_declaration"]["parameter_type_tokens"];
  auto kinds=array();
  for (const char code : raw) {
    if (code=='|') continue;
    const auto term=kinds.size()<tokens.size() ? tokens[kinds.size()].asString() : std::string{};
    const auto scalar=scalar_kind(term);
    switch (code) {
    case 'f': kinds.append("number"); break;
    case 'b': kinds.append("logical"); break;
    case 's': kinds.append("text"); break;
    case 'S': kinds.append(scalar.empty() ? "scalar" : scalar); break;
    case 'E': kinds.append(scalar.empty() ? "scalar" : scalar); break;
    case 'A': kinds.append(term.find("Number")!=term.npos ? "number_range" : "scalar_range"); break;
    default: throw std::invalid_argument("unsupported boxed parameter");
    }
  }
  check(kinds.size()<=16,"boxed signature exceeds its argument bound");
  auto inputs=array(), outputs=array();
  std::set<std::string> positive_results;
  for (const auto &row : declaration["cases"]) {
    const auto &args=row["arguments"], &expected=row["expected"];
    check(args.isArray() && args.size()>=required && args.size()<=kinds.size(),"boxed reference arity differs from native declaration");
    for (Json::ArrayIndex i=0;i<args.size();++i)
      check(compatible(args[i],kinds[i].asString()),"boxed reference value differs from its typed domain");
    check(compatible(expected,result) || (expected.isObject() && expected.size()==1 && expected["error"].isString()),
          "boxed result witness is outside its scalar domain");
    if (!expected.isObject()) positive_results.insert(dump(expected,false));
    inputs.append(object({{"id",row["id"]},{"arguments",args}}));
    outputs.append(object({{"id",row["id"]},{"value",expected}}));
  }
  check(inputs.size()>=2 && inputs.size()<=64 && positive_results.size()>=2,"boxed witnesses lack distinct scalar results");
  auto id="mined_formula_"+name;
  std::replace(id.begin(),id.end(),'.','_');
  const auto signature=object({{"parameters",kinds},{"required",static_cast<unsigned>(required)},{"result",result}});
  const auto shaped=object({{"operation",operation},{"signature",signature},{"standard_anchor",standard["section"]},
      {"standard_sha256",standard["sha256"]},{"registered_name",name},{"argument_abi",raw},
      {"discovery_candidate_id",declaration["candidate_id"]},
      {"module",module},{"descriptor",plugin["descriptor"]},{"module_sha256",plugin["elf_sha256"]}});
  const auto input=object({{"schema","unllm.boxed-formula-input/1"},{"rows",inputs}});
  const auto output=object({{"schema","unllm.boxed-formula-output/1"},{"rows",outputs}});
  const auto refusal=object({{"schema","unllm.boxed-formula-input/1"},{"rows",array({
      object({{"id","invalid argument type"},{"arguments",array({J()})}})})}});
  auto candidate=object({{"family","gnumeric"},{"runtime_id","boxed-gnumeric"},{"operation",id},{"wrapper","invoke_"+id},
      {"source",source},{"boxed",shaped},{"description","Evaluate "+operation+" for a bounded typed input report"},
      {"profile",object({{"id",boxed_profile},{"method","program_source"},{"from","application/json"},
          {"scope","Typed ordered formula arguments, bounded literal arrays and scalar or spreadsheet-error results."}})},
      {"declaration",object({{"candidate_id",declaration["candidate_id"]},{"symbol",declaration["callback"]},
          {"member",passive["entry"]["member"]},{"line",passive["callback_line"]},{"provenance",passive},
          {"independent_reference",declaration}})},
      {"cases",array({object({{"bytes",dump(input)},{"expected",output},{"boxed_comparator",true}}),
          object({{"bytes",dump(refusal)},{"refuse",true},{"refusal_reason",required>1 || kinds.size()==0 ?
                         "Formula argument count differs" :
                         kinds[0u].asString().ends_with("_range") ? "Invalid formula range length" :
                         "Formula cell violates its declared scalar type or total budget"}})})}});
  candidate["adapter_sha256"]=sha(boxed_candidate_header(candidate));
  return candidate;
}

std::string boxed_candidate_header(const J &candidate) {
  const auto &boxed=candidate["boxed"], &signature=boxed["signature"];
  const auto wrapper=candidate["wrapper"].asString();
  check(candidate["profile"]["id"]==boxed_profile && std::regex_match(wrapper,std::regex("[a-z0-9_]+")) &&
        std::regex_match(boxed["module"].asString(),std::regex("plugins/fn-[a-z0-9-]+/[A-Za-z0-9_-]+\\.so")),
        "Invalid boxed program materialization");
  const auto transport=bytes(root/"v5/fixtures/boxed-formula-transport.h");
  check(sha(transport)=="d484116ab1b8714842f753cc907a3bbc4b25b8733252e0ce3dcf30a880a563ad",
        "Main boxed transport pin differs");
  return "#ifndef BRICK_MINER_BOXED_FILE_TRANSPORT\n#define BRICK_MINER_BOXED_FILE_TRANSPORT\n"+
      std::string("#if __has_include(\"boxed_formula_transport.h\")\n#include \"boxed_formula_transport.h\"\n#else\n")+
      replace(transport,"#pragma once\n","")+"\n#endif\n"+replace(bytes(root/"v5/native/boxed_formula_bridge.hpp"),"#pragma once\n","")+
      "\n#endif\nnamespace brick_miner {\ninline QJsonValue "+wrapper+"_callback(const QJsonArray &arguments) {\n"
      "  boxed_formula::GnumericBridge bridge;\n  return bridge.invoke("+
      json_literal(J(std::string(boxed_mount)+"/"+boxed["module"].asString()))+","+
      json_literal(boxed["descriptor"])+","+json_literal(boxed["registered_name"])+","+json_literal(boxed["argument_abi"])+",arguments);\n"
      "}\ninline void "+wrapper+"(const char *input,const char *output) {\n"
      "  const auto signature=unllm::boxed_formula::parse_signature(QJsonDocument::fromJson("+
      json_literal(J(dump(signature,false)))+").object());\n"
      "  unllm::boxed_formula::file(input,output,signature,"+wrapper+"_callback);\n}\n}\n";
}

J boxed_mismatches(const J &expected,const J &actual) {
  auto diffs=array();
  if (!actual.isObject() || expected["schema"]!=actual["schema"] || !actual["rows"].isArray() ||
      expected["rows"].size()!=actual["rows"].size())
    return array({object({{"reason","boxed output schema, rows or cardinality differ"}})});
  for (Json::ArrayIndex i=0;i<expected["rows"].size();++i) {
    const auto &a=expected["rows"][i], &b=actual["rows"][i];
    const auto &x=a["value"], &y=b["value"];
    bool equal=x.isNumeric() && y.isNumeric() ?
        std::abs(x.asDouble()-y.asDouble())<=1e-12*std::max({1.0,std::abs(x.asDouble()),std::abs(y.asDouble())}) :
        x==y;
    if (!equal || a["id"]!=b["id"])
      diffs.append(object({{"index",i},{"expected",a},{"actual",b}}));
  }
  return diffs;
}

namespace {
struct BoxedInputs {
  J plan, passive, snapshot, source, reference;
};

BoxedInputs approved_boxed_development(const Path &file,const std::string &hash) {
  check(hash==development_grant && hash==digest(file),"No exact boxed engineering authority");
  const auto grant=load(pinned_projection_input(pin(file)));
  check(grant["schema"]=="unllm.operator.boxed-development-decision/1" &&
        grant["decision"]=="approved" && grant["production_activation"]==false &&
        grant["limits"]["network_bytes"]==0,"Boxed engineering grant changed");
  BoxedInputs data;
  data.plan=load(pinned_projection_input(grant["source_plan"]));
  data.passive=load(pinned_projection_input(grant["passive_preflight"],16*1024*1024));
  (void)pinned_projection_input(grant["closure"]);
  check(data.passive["plan"]==grant["source_plan"] && data.passive["preflight_sha256"]==grant["preflight_sha256"] &&
        data.passive["candidate_attempts"]==0,"Boxed grant crossed passive evidence");
  data.snapshot=data.passive["source_scope"]["source_receipts"][0u];
  check(data.snapshot["id"]=="gnumeric" && data.snapshot["host_package_matches"].asUInt()==data.snapshot["host_dependencies"].size() &&
        data.snapshot["host_unavailable_needed"].empty(),"Incomplete signed boxed runtime closure");
  for (const auto &library : data.snapshot["host_dependencies"])
    check(library["elf"]["sha256"]==digest(library["path"].asString()),"Boxed host runtime changed");
  data.reference=load(pinned_projection_input(data.snapshot["formula_references"]["handoff"],16*1024*1024));
  data.source=object({{"package","gnumeric"},{"version","1.12.62"},{"archive",data.snapshot["source_archive"]},
      {"licenses",array({"GPL-2.0-or-later"})},{"notice_members",array({"gnumeric-1.12.62/COPYING"})}});
  return data;
}

J materialize_boxed_runtime(const BoxedInputs &inputs,const Path &work) {
  const auto runtime=work/"runtime";
  fs::create_directory(runtime);
  auto hashes=object();
  const auto keep=[&](const J &archive,const std::string &member,const std::string &path,const J &hash) {
    const auto bytes=run({"/usr/bin/bsdtar","-xOf",archive["path"].asString(),member},
                         {.seconds=15,.max_output_bytes=32*1024*1024});
    check(hash==sha(bytes),"Signed boxed archive member changed");
    save(runtime/path,bytes);
    hashes[path]=hash;
  };
  const auto snapshot=inputs.snapshot;
  for (const auto &name : snapshot["signed_dependency_members"].getMemberNames()) {
    if (!name.starts_with("lib")) continue;
    const auto &lib=snapshot["signed_dependency_members"][name];
    (void)pinned_projection_input(lib["archive"],64*1024*1024);
    keep(lib["archive"],lib["member"].asString(),name,lib["elf"]["sha256"]);
  }
  const auto &binary=snapshot["signed_binary"];
  (void)pinned_projection_input(binary,64*1024*1024);
  for (const auto &name : snapshot["elf_members"].getMemberNames()) {
    const auto pos=name.find("/plugins/");
    if (pos==name.npos) continue;
    keep(binary,name,name.substr(pos+1),snapshot["elf_members"][name]["sha256"]);
  }
  QTemporaryDir temporary(QString::fromStdString((work/"boxed-headers-XXXXXX").string()));
  check(temporary.isValid(),"Cannot allocate disposable boxed headers");
  const Path headers=temporary.path().toStdString();
  for (const auto &archive : {binary,snapshot["signed_dependency_members"]["libgoffice-0.10.so.10"]["archive"]}) {
    std::istringstream entries(run({"/usr/bin/bsdtar","-tf",archive["path"].asString()},
                                   {.seconds=15,.max_output_bytes=2*1024*1024}));
    std::set<std::string> wanted;
    for (std::string member;std::getline(entries,member);)
      if (std::regex_match(member,std::regex("usr/include/(libspreadsheet-1\\.12|libgoffice-0\\.10)/[a-zA-Z0-9_.+/-]+\\.h")) &&
          member.find("..")==member.npos) wanted.insert(member);
    for (const auto &[path,original] : corpus_archive_members(archive["path"].asString(),wanted))
      save(headers/path,original);
  }
  const auto bridge="libv5-boxed-gnumeric.so";
  const auto source=root/"v5/native/boxed_gnumeric_bridge.cpp";
  const auto include=headers/"usr/include";
  Strings command{"/usr/bin/g++-15","-std=c++17","-DQT_NO_KEYWORDS","-shared","-fPIC","-O2",
      "-I",include/"libspreadsheet-1.12/spreadsheet","-I",include/"libspreadsheet-1.12",
      "-I",include/"libgoffice-0.10",source,
      "-L",runtime,"-Wl,--disable-new-dtags,-rpath,$ORIGIN","-Wl,-rpath-link,"+runtime.string(),
      "-Wl,-z,defs","-l:libspreadsheet-1.12.62.so","-o",runtime/bridge};
  append(command,flags({"Qt6Core","gtk+-3.0","libgsf-1","libxml-2.0","gobject-2.0"}));
  write(work/"build-argv.json",string_array(command));
  const auto built=execute(command,{.seconds=28,.max_output_bytes=65536});
  save(work/"bridge-build.stderr",built.err);
  check(!built.status,"Boxed runtime bridge failed to build");
  hashes[bridge]=digest(runtime/bridge);
  const auto elf=run({"/usr/bin/readelf","-dW",runtime/bridge},{.seconds=5,.max_output_bytes=16384});
  check(elf.find("[libspreadsheet-1.12.62.so]")!=elf.npos && elf.find("[$ORIGIN]")!=elf.npos,
        "Boxed bridge lost its signed loader route");
  write(runtime/"runtime.json",object({{"schema","unllm.boxed-runtime/1"},{"files",hashes},
      {"bridge_source",pin(source)},{"native_adapter",pin(root/"v5/native/boxed_gnumeric.hpp")},
      {"preflight_sha256",inputs.passive["preflight_sha256"]},{"source_archive",binary}}));
  return pin(runtime/"runtime.json");
}
} // namespace

J boxed_development(const Path &decision,const std::string &hash) {
  const auto inputs=approved_boxed_development(decision,hash);
  const auto work=fresh_run("v5-boxed-ordinary");
  write(work/"grant.json",pin(decision));
  const auto runtime=materialize_boxed_runtime(inputs,work);
  const auto reservations=runs/("v5-boxed-development-grant-"+hash);
  fs::create_directories(reservations);
  QLockFile lock(QString::fromStdString((reservations/"budget.lock").string()));
  check(lock.tryLock(),"Another boxed development panel owns the execution budget");
  unsigned used=4;
  constexpr std::array panel{"degrees","lower","not","columns"};
  for (const auto &entry : fs::directory_iterator(reservations)) {
    if (!entry.is_directory()) continue;
    const auto saved=load(entry.path()/"reservation.json");
    const Path prior=saved["work"].asString();
    check_corpus(prior);
    if (!fs::is_regular_file(prior/"receipt.json")) {
      used+=16;
      continue;
    }
    for (const auto *name : panel)
      for (const auto *arm : {"case-data","direct-cases"})
        for (const auto *test : {"0","1"})
          used+=fs::is_regular_file(prior/name/arm/test/"input");
  }
  check(used+16<=36,"Boxed engineering grant exhausted");
  const auto entry=reservations/work.filename();
  check(fs::create_directory(entry),"Boxed development reservation already exists");
  write(entry/"reservation.json",object({{"grant",pin(decision)},{"work",work.string()},
      {"prior_processes",used},{"panel_process_cap",16},{"total_process_cap",36}}));
  run({"/usr/bin/sync","-f",entry});
  auto results=array();
  unsigned qualified=0;
  for (const auto *name : panel) {
    const auto &source=inputs.reference["declarations"];
    const auto entry=std::find_if(source.begin(),source.end(),[&](const auto &row) { return row["registered_name"]==name; });
    const auto &rows=inputs.passive["source_scope"]["dispositions"];
    const auto row=std::find_if(rows.begin(),rows.end(),[&](const auto &record) {
      return record["source"]=="gnumeric" && record["meaning"]==name && record["reference_candidate_id"].isString();
    });
    const auto out=work/name;
    fs::create_directory(out);
    auto result=object({{"operation",name}});
    try {
      check(entry!=source.end() && row!=rows.end(),"Frozen development control is absent");
      const auto candidate=boxed_candidate(*row,*entry,inputs.source);
      write(out/"candidate.json",candidate);
      const auto passed=exercise_boxed_development(candidate,runtime,inputs.plan["qualification_baseline"]["path"].asString(),out);
      check(passed["ordinary_qualified"]==true,"Boxed development member did not qualify through ordinary emission");
      result["standalone"]=pin(out/"standalone.json");
      result["integration"]=pin(out/"integration.json");
      result["status"]="verified";
      ++qualified;
    } catch (const std::exception &error) {
      result["status"]="held";
      result["reason"]=error.what();
    }
    write(out/"verdict.json",result);
    results.append(result);
  }
  auto receipt=object({{"schema","unllm.boxed-ordinary-development/1"},{"work",work.string()},
      {"grant",pin(decision)},{"worker",pin("/proc/self/exe")},{"runtime",runtime},
      {"results",results},{"verified",qualified},{"development_controls",4},{"qualification_credit",0}});
  write(work/"receipt.json",receipt);
  return receipt;
}
} // namespace v5
