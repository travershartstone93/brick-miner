#include "bulk_qualification.hpp"
#include "bundle.hpp"
#include "sqlite_projection.hpp"
#include "upstream_documentation.hpp"
#include <QTemporaryDir>
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <regex>
#include <sstream>

namespace v5 {
namespace {
constexpr auto file_adapter = "native/bulk_native_file.hpp";
constexpr auto complex_adapter = "native/bulk_native_complex.hpp";
constexpr auto complex_control = "native/bulk_native_complex_control.hpp";
constexpr auto native_profile = "native-abi-batch";
constexpr auto compiler = "/usr/bin/g++-15";

J file_ref(const Path &path,const std::string &pin) {
  return object({{"path",path.string()},{"sha256",pin}});
}

Path signed_archive(const J &source,const Path &keyring) {
  const auto locate = [](const J &ref) {
    const auto path = fs::canonical(ref["path"].asString());
    check(path.parent_path() == "/var/cache/pacman/pkg" && fs::is_regular_file(path) &&
          fs::file_size(path) <= 512*1024*1024 && ref["sha256"] == digest(path),"Native source cache identity changed");
    return path;
  };
  const auto archive = locate(source["archive"]), signature = locate(source["signature"]);
  const auto status = run({"/usr/bin/gpgv","--homedir",keyring.parent_path(),"--keyring",keyring,
       "--status-fd","1",signature,archive},{.seconds=25,.max_output_bytes=65536});
  check(status.find("[GNUPG:] VALIDSIG "+source["signer"].asString()+" ") != status.npos,
        "Native family archive signer differs");
  return archive;
}

std::set<std::string> exports_of(const Path &file) {
  const auto output = run({"/usr/bin/readelf","--dyn-syms","--wide",file},{.seconds=15,.max_output_bytes=1024*1024});
  std::set<std::string> result;
  std::istringstream lines(output);
  for (std::string line; std::getline(lines,line);) {
    std::istringstream row(line);
    std::string number,address,size,type,binding,visible,section,name;
    if (row>>number>>address>>size>>type>>binding>>visible>>section>>name &&
        (type=="FUNC" || type=="IFUNC") && (binding=="GLOBAL" || binding=="WEAK") &&
        visible=="DEFAULT" && section!="UND")
      result.insert(name.substr(0,name.find('@')));
  }
  return result;
}

Strings abi_arguments(const J &row) {
  auto args = strings(row["args"]);
  for (auto &arg : args)
    if (arg.ends_with("*restrict"))
      arg.resize(arg.size()-std::string_view("restrict").size());
  return args;
}

bool supported_prototype(const J &row,const std::string &method) {
  const auto args = abi_arguments(row);
  const auto r = row["result"].asString();
  const auto arguments = "("+join(args,", ")+")";
  const auto suffix = r.ends_with('*') ? "" : " ";
  if (!row["args"].isArray() || row["variadic"].asBool() || row["signature"] != r+suffix+arguments)
    return false;
  if (method=="ascii")
    return r=="int" && args==Strings{"int"};
  if (method=="bits") {
    const std::set<std::string> words{"unsigned char","unsigned short","unsigned int","unsigned long","unsigned long long"};
    return args.size()==1 && words.contains(args[0]) && (r=="bool" || words.contains(r));
  }
  if (method=="math")
    return r=="double" && (args==Strings{"double"} || args==Strings{"double","double"} ||
                           args==Strings{"int","double"});
  if (method=="complex")
    return (args==Strings{"_Complex double"} && (r=="double" || r=="_Complex double")) ||
           (args==Strings{"_Complex double","_Complex double"} && r=="_Complex double");
  if (method=="byte")
    return r=="int" && (args==Strings{"const char *","const char *"} ||
         args==Strings{"const char *","const char *","unsigned long"} ||
         args==Strings{"const void *","const void *","unsigned long"});
  if (method=="decimal") {
    const std::set<std::string> words{"long","unsigned long","long long","unsigned long long"};
    return words.contains(r) && args==Strings{"const char *","char **","int"};
  }
  if (method=="memory")
    return r=="void *" && (args==Strings{"void *","const void *","unsigned long"} ||
                          args==Strings{"void *","int","unsigned long"});
  return method=="search" &&
      ((r=="void *" && (args==Strings{"const void *","int","unsigned long"} ||
                       args==Strings{"const void *","unsigned long","const void *","unsigned long"})) ||
       (r=="char *" && (args==Strings{"const char *","int"} || args==Strings{"const char *","const char *"})) ||
       (r=="unsigned long" && args==Strings{"const char *","const char *"}));
}

int generality(const J &row,const std::string &method,bool policy) {
  const auto args = strings(row["args"]);
  if (method=="bits") {
    if (args[0]=="unsigned char") return 8;
    if (args[0]=="unsigned short") return 16;
    if (args[0]=="unsigned int") return 32;
    return 64;
  }
  if (method=="memory")
    return policy ? 2 : 1;
  if (method=="byte" || method=="search")
    return args[0]=="const void *" ? 2 : 1;
  return int(args.size());
}

bool policy_for(const J &profile) {
  const auto method = profile["method"].asString(), op = profile["operation"].asString();
  if (method=="ascii")
    return std::none_of(profile["cases"].begin(),profile["cases"].end(),
                        [](const J &row){return row["expected"].asInt()>1;});
  if (method=="memory")
    return profile["cases"][0u]["args"].isMember("source_offset");
  return (method=="byte" || method=="search") && op.find("ascii_folded")!=op.npos;
}

double binary64(const J &value) {
  const auto text = value.asString();
  std::uint64_t bits{};
  const auto [end,error] = std::from_chars(text.data(),text.data()+text.size(),bits,16);
  check(text.size()==16 && error==std::errc{} && end==text.data()+text.size(),"Invalid binary64 case comparator input");
  return std::bit_cast<double>(bits);
}

double epsilon_of(const J &compare) {
  check(compare["relative_to"]=="observed" && compare["strict"]==true,"Unsupported frozen native comparator");
  const auto tolerance_text = compare["epsilon_decimal"].asString();
  double epsilon{};
  const auto [end,error] = std::from_chars(tolerance_text.data(),tolerance_text.data()+tolerance_text.size(),epsilon);
  check(error==std::errc{} && end==tolerance_text.data()+tolerance_text.size() && epsilon>0 && epsilon<=1e-6,
        "Frozen tolerance lies outside the reviewed comparator");
  return epsilon;
}

bool complex_agrees(const J &compare,const J &expected,const J &observed) {
  const auto epsilon=epsilon_of(compare);
  if (compare["mode"]=="signed_donor_absolute_relative") {
    if (!observed.isString() || !expected.isString())
      return false;
    const auto a=binary64(expected), b=binary64(observed);
    return std::isfinite(a) && std::isfinite(b) && std::abs(a-b)<epsilon*(b==0 ? 1.0 : std::abs(b));
  }
  const auto valid_pair=[](const J &z) {
    return z.isObject() && z.size()==2 && z["real"].isString() && z["imag"].isString();
  };
  if (!valid_pair(expected) || !valid_pair(observed))
    return false;
  const auto x=binary64(expected["real"]), y=binary64(expected["imag"]);
  const auto u=binary64(observed["real"]), v=binary64(observed["imag"]);
  if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(u) || !std::isfinite(v))
    return false;
  const auto scale=(u==0 && v==0) ? 1.0 : std::hypot(u,v);
  return std::hypot(x-u,y-v)<epsilon*scale;
}

bool agrees(const J &compare,const J &expected,const J &observed) {
  if (compare.isNull() || compare["mode"]=="equal_binary64")
    return dump(expected)==dump(observed);
  if (compare["mode"]=="signed_donor_absolute_relative" || compare["mode"]=="signed_donor_euclidean_relative")
    return complex_agrees(compare,expected,observed);
  if (!observed.isString() || !expected.isString())
    return false;
  const auto planned = binary64(expected), actual = binary64(observed);
  if (compare["mode"]=="gsl_absolute_plus_relative") {
    const auto absolute=compare["absolute"].asDouble(), relative=compare["relative"].asDouble();
    check(absolute>=0 && absolute<=1e-6 && relative>0 && relative<=1e-6,"GSL tolerance crossed its freeze");
    if (!std::isfinite(planned) || !std::isfinite(actual) ||
        std::abs(static_cast<long double>(actual)-planned)>absolute+relative*std::abs(planned))
      return false;
    if (!compare.isMember("source_expected")) return true;
    const auto donor=binary64(compare["source_expected"]), tolerance=compare["source_relative"].asDouble();
    check(std::isfinite(donor) && tolerance>0 && tolerance<=1e-6,"GSL donor tolerance crossed its freeze");
    return std::abs(static_cast<long double>(actual)-donor)<=tolerance*(donor==0 ? 1.0 : std::abs(donor));
  }
  if (planned==actual)
    return true;
  if (compare["mode"]=="equal_numeric")
    return false;
  check(compare["mode"]=="go_tolerance","Unsupported frozen native comparator");
  const auto epsilon=epsilon_of(compare);
  return std::isfinite(actual) && std::isfinite(planned) &&
         std::abs(planned-actual)<epsilon*(actual==0.0 ? 1.0 : std::abs(actual));
}

std::string complex_domain(const J &meaning) {
  if (meaning["kind"]=="power")
    return "power";
  if (meaning["kind"]=="trigonometric") {
    if (meaning["inverse"]==true)
      return "inverse_trig";
    if (meaning["primitive"]=="tangent")
      return meaning["hyperbolic"]==true ? "hyperbolic_tangent" : "tangent";
  }
  return "interior";
}

void check_complex_profile(const J &row,const J &profile,const J &group) {
  const auto &meaning=profile["meaning"];
  const bool scalar=row["result"]=="double";
  const auto mode=scalar ? "signed_donor_absolute_relative" : "signed_donor_euclidean_relative";
  check(meaning==group["meaning"] && meaning==profile["rule"]["meaning"] &&
        meaning["projection"]==(scalar ? "real_scalar" : "complex_pair") &&
        meaning["roles"]==(row["args"].size()==2 ? array({"base","exponent"}) : array({"operand"})) &&
        (meaning["kind"]=="power")==(row["args"].size()==2),"Complex projection or operand order crossed its signed profile");
  for (const auto &test : profile["cases"])
    check(test["args"].isArray() && test["args"].size()==row["args"].size() && test["compare"]["mode"]==mode,
          "Complex test crossed its declared arity or comparator");
}

J abi_headers(const Path &work,const Path &archive) {
  save(work/"complex-includes.cpp","#include </usr/include/complex.h>\n");
  const auto deps=run({compiler,"-std=c++17","-M",work/"complex-includes.cpp"},
                      {.seconds=15,.max_output_bytes=65536});
  std::istringstream paths(deps);
  std::set<std::string> members;
  for (std::string path; paths>>path;)
    if (path.starts_with("/usr/include/"))
      members.insert(path.substr(1));
  check(members.contains("usr/include/complex.h") && members.contains("usr/include/bits/cmathcalls.h"),
        "Complex declaration closure did not resolve the signed C headers");
  auto pins=object();
  for (const auto &[member,content] : packaged_evidence_members(archive,members)) {
    const auto installed=Path("/")/member;
    check(digest(installed)==sha(content),"Installed complex declaration dependency crossed signed bytes");
    pins[member]=file_ref(installed,sha(content));
  }
  return pins;
}

J case_batch(const J &cases) {
  check(cases.isArray() && !cases.empty() && cases.size()<=256,"Native profile case batch size exceeds the approved wrapper");
  auto args = array(), expected = array(), comparisons = array();
  for (const auto &row : cases) {
    check(row.isMember("expected") && (row["args"].isArray() || row["args"].isObject()) && row["proof"].isObject(),
          "Incomplete independent native case");
    check(agrees(row["compare"],row["expected"],row["expected"]),"Invalid independent native case");
    args.append(row["args"]);
    expected.append(row["expected"]);
    comparisons.append(row["compare"]);
  }
  return object({{"bytes",dump(args,false)},{"expected",expected},{"native_comparators",comparisons},
                 {"independent_cases_sha256",sha(dump(cases))}});
}

J comparison_catalogs(const J &grant,std::set<std::string> &covered) {
  auto comparisons = grant["comparison_catalogs"], report = array();
  comparisons.append(grant["qualification_baseline"]);
  for (const auto &ref : comparisons) {
    const Path package = ref["path"].asString();
    check_corpus(package);
    const auto manifest = load(package/"manifest.json");
    const auto path = package/"bundle/providers/contracts.json";
    check(ref["sha256"] == digest(package/"manifest.json") &&
          manifest["files"]["bundle/providers/contracts.json"] == digest(path),"Native overlap baseline differs");
    const auto raw = load(path);
    for (const auto &row : raw["providers"]) {
      covered.insert(row["id"].asString());
      const auto call = row["call"].asString();
      const auto ns = call.rfind("::");
      covered.insert(ns==call.npos ? call : call.substr(ns+2));
    }
    report.append(object({{"catalog",ref},{"registered_bindings",raw["providers"].size()}}));
  }
  return report;
}

J validate_inputs(const Path &work,const J &candidates,const J &runtimes,bool derived) {
  const auto inputs = work/"samples";
  std::string source, entries;
  for (const auto &id : candidates.getMemberNames()) {
    const auto &candidate = candidates[id];
    const auto wrapper = candidate["wrapper"].asString();
    const auto runtime = runtimes[candidate["runtime_id"].asString()];
    save(work / (wrapper+".hpp"),native_candidate_header(candidate,runtime,true));
    save(inputs/id,candidate["cases"][0u]["bytes"].asString());
    source += "#include \""+wrapper+".hpp\"\n";
    entries += "  {\""+id+"\",brick_miner::check_"+wrapper+"},\n";
  }
  if (derived)
    source+=bytes(v5_root()/complex_control)+"\n";
  source += "#include <iostream>\n#include <utility>\n"
            "using Check=void(*)(const char*);\nstatic constexpr std::pair<const char*,Check> checks[]{\n"
            +entries+"};\nint main() {\n";
  if (derived)
    source+="  verify_complex_adapter();\n";
  source += "  for (const auto &[id,check] : checks) {\n"
            "    std::cout << id << '\\t';\n"
            "    try { check((std::string(\"/case/\")+id).c_str()); std::cout << \"ok\\n\"; }\n"
            "    catch (const std::exception &e) { std::cout << e.what() << '\\n'; }\n"
            "  }\n}\n";
  save(work/"validate.cpp",source);
  const auto exe = work/"validate";
  Strings command{compiler,"-std=c++17","-pedantic-errors","-fPIC","-O0",work/"validate.cpp","-o",exe};
  append(command,flags({"Qt6Core"}));
  run(command,{.seconds=90,.max_output_bytes=262144});
  const auto output = run(sandbox(exe,inputs),{.seconds=15,.max_output_bytes=131072});
  auto result = object();
  std::istringstream lines(output);
  for (std::string line; std::getline(lines,line);) {
    const auto split = line.find('\t');
    check(split==64 && candidates.isMember(line.substr(0,split)) && !result.isMember(line.substr(0,split)),
          "Native validation response crossed a declared candidate");
    result[line.substr(0,split)] = line.substr(split+1);
  }
  check(result.size()==candidates.size(),"Native validate-only pass omitted cases");
  return result;
}
} // namespace

J native_mismatches(const J &test,const J &observed) {
  auto failures = array();
  const auto &expected = test["expected"], &comparators = test["native_comparators"];
  if (!observed.isArray() || observed.size()!=expected.size() || comparators.size()!=expected.size())
    return array({"output_count_or_shape"});
  for (Json::ArrayIndex i=0;i<observed.size();++i)
    if (!agrees(comparators[i],expected[i],observed[i]))
      failures.append(i);
  return failures;
}

std::string native_candidate_header(const J &candidate,const J &runtime,bool validation) {
  const auto &row = candidate["declaration"], &profile = candidate["profile"];
  const auto wrapper = candidate["wrapper"].asString(), symbol = row["symbol"].asString(),
             method = profile["method"].asString();
  check(profile["id"]==native_profile && wrapper.starts_with("invoke_native_") &&
        std::regex_match(wrapper,std::regex("[a-z0-9_]+")) &&
        std::regex_match(symbol,std::regex("[A-Za-z_][A-Za-z0-9_]*")) && supported_prototype(row,method),
        "Invalid verified native wrapper identity");
  const bool is_complex=method=="complex";
  const auto native_type=[](const std::string &name) {
    return name=="_Complex double" ? std::string("bulk_native::Complex64") : name;
  };
  auto types=abi_arguments(row);
  if (is_complex)
    std::ranges::transform(types,types.begin(),native_type);
  const auto fn=(is_complex ? native_type(row["result"].asString()) : row["result"].asString())+
      " (*)("+join(types,", ")+")";
  const auto quote = [](const J &v){ return dump(v,false); };
  const std::string invoke = is_complex ?
      "[](auto fn,const QJsonValue &value,bool) { return bulk_native::invoke_complex(fn,value,bulk_native::ComplexDomain::"+
          complex_domain(profile["complex_meaning"])+"); }" :
      "[](auto fn,const QJsonValue &value,bool policy) { return bulk_native::"+method+"(fn,value,policy); }";
  const auto run = [&](const std::string &output,bool validate) {
    const std::string environment = is_complex ? "  const bulk_native::Environment validation_environment;\n" : "";
    return environment+"  bulk_native::file<"+fn+">(input,"+output+","+quote(runtime["path"])+","+quote(runtime["sha256"])+","+
         quote(symbol)+","+invoke+","+(profile["policy"].asBool() ? "true" : "false")+","+
         (validate ? "true" : "false")+");\n}\n";
  };
  auto code = bytes(v5_root()/"fixtures/bulk-api-adapter.hpp")+
      "\n#ifndef BRICK_MINER_NATIVE_FILE_ADAPTER\n#define BRICK_MINER_NATIVE_FILE_ADAPTER\n"+
      bytes(v5_root()/file_adapter)+"\n#endif\n";
  if (is_complex)
    code+="\n#ifndef BRICK_MINER_NATIVE_COMPLEX_ADAPTER\n#define BRICK_MINER_NATIVE_COMPLEX_ADAPTER\n"+
      bytes(v5_root()/complex_adapter)+"\n#endif\n";
  code+="namespace brick_miner {\n";
  if (is_complex)
    code+="static_assert(std::is_convertible_v<decltype(&::"+symbol+"),"+fn+">, \"signed complex declaration changed\");\n";
  code += "inline void "+wrapper+"(const char *input,const char *output) {\n"+run("output",false);
  if (validation)
    code += "inline void check_"+wrapper+"(const char *input) {\n"+run("nullptr",true);
  return code+"}\n";
}

J native_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin) {
  const auto &grant = authority["spec"], &ref = grant["reference_manifest"], &limits = grant["limits"];
  const auto pin_of = [](const Path &path){return file_ref(path,digest(path));};
  check(grant["source_inventory"] == file_ref(inventory,inventory_pin) && grant["source_inventory"] == ref &&
        grant["compiler"] == pin_of(compiler),"Native cohort reference or compiler differs from the grant");
  const auto document = load(pinned_projection_input(ref,16*1024*1024));
  const auto &counts = document["counts"];
  const auto handoff = load(pinned_projection_input(grant["reference_handoff"]));
  const auto reference_inputs = load(pinned_projection_input(grant["reference_inputs"]));
  (void)pinned_projection_input(grant["reference_seal"]);
  (void)pinned_projection_input(grant["independent_oracle"],16*1024*1024);
  const bool derived=grant["profile_families"]==array({"complex"});
  check(document["schema"]=="unllm.native-reference-coverage/1" &&
        document["input_sha256"]==grant["reference_inputs"]["sha256"] && counts["candidate_executions"]==0,
        "Native independent reference crossed its approval");
  if (derived) {
    const auto mapping=load(pinned_projection_input(grant["reference_mapping"]));
    const auto partition=load(pinned_projection_input(grant["reference_partition"]));
    (void)pinned_projection_input(grant["prior_generator"],16*1024*1024);
    (void)pinned_projection_input(handoff["program"],16*1024*1024);
    check(document["mode"]=="source_derived_complex" && handoff["native_manifest"]==ref &&
          handoff["native_loader"]==grant["independent_oracle"] && handoff["mapper"]==grant["prior_generator"] &&
          handoff["partition"]==grant["reference_partition"] && dump(mapping["partition"])==dump(partition) &&
          dump(document["partition"])==dump(partition) && document["mapping_sha256"]==grant["reference_mapping"]["sha256"] &&
          handoff["revised_replay"]==grant["reference_mapping"] &&
          mapping["schema"]=="unllm.native-source-derived-mapping/1" && mapping["input_sha256"]==document["input_sha256"] &&
          handoff["cases_checked"]==handoff["cases_matching_mpc_256bit"] && handoff["mismatches"].empty() &&
          counts["qualification_credit"]==0 && counts["stage_changes"]==0 &&
          handoff["additional_reference_groups"]==grant["acceptance"]["cohort_size"] &&
          handoff["additional_reference_groups"]==limits["max_attempted_candidates"],
          "Source-derived complex evidence crossed its approval");
  } else {
    (void)pinned_projection_input(grant["reference_rules"]);
    check(document["mode"]=="full" && handoff["full_manifest"]==ref && handoff["generator"]==grant["independent_oracle"] &&
          document["rules_sha256"]==grant["reference_rules"]["sha256"] && counts["qualifications"]==0 &&
          counts["additional_reference_ceiling"]==grant["acceptance"]["cohort_size"] &&
          counts["additional_reference_ceiling"]==limits["max_attempted_candidates"],"Native rules crossed their approval");
  }
  const auto keyring = pinned_projection_input(grant["source_keyring"],8*1024*1024);
  const auto &source = grant["sources"][0u], &donor=grant["test_evidence_only"];
  const auto &raw_packages = reference_inputs["packages"];
  check(grant["sources"].size()==1 && source["package"]=="glibc" && donor==raw_packages["donor"] &&
        source["archive"]==raw_packages["target"]["archive"] && source["signature"]==raw_packages["target"]["signature"] &&
        reference_inputs["keyring"]==grant["source_keyring"],"Native source or separate test donor identity differs");
  const auto archive = signed_archive(source,keyring);
  (void)signed_archive(donor,keyring);
  auto runtimes = object();
  std::map<std::string,std::set<std::string>> exports;
  for (const auto &r : grant["runtimes"]) {
    const Path path = r["path"].asString();
    const auto name = path.filename().string();
    check(path.parent_path()=="/usr/lib" && r["signed_member"]=="usr/lib/"+name && !runtimes.isMember(name),
          "Unexpected native provider runtime");
    const auto member = run({"/usr/bin/bsdtar","-xOf",archive,r["signed_member"].asString()},
                            {.seconds=20,.max_output_bytes=8*1024*1024});
    check(r["sha256"]==digest(path) && r["sha256"]==sha(member),"Native provider runtime differs from its signed member");
    runtimes[name]=file_ref(path,r["sha256"].asString());
    exports.emplace(name,exports_of(path));
  }
  check(runtimes.isMember("libc.so.6") && runtimes.isMember("libm.so.6"),"Native cohort requires libc and libm");
  const auto &passive = document["candidates"], &profiles = document["profiles"], &operations = document["operations"];
  auto headers = document["inventory"]["headers"];
  if (derived) {
    headers=object();
    for (const auto &row : passive) {
      auto &pin=headers[row["member"].asString()];
      check(pin.isNull() || pin==row["header_sha256"],"Two complex sites disagree on declaration bytes");
      pin=row["header_sha256"];
    }
    const auto pattern=runs/"v5-complex-abi-XXXXXX";
    check_corpus(pattern);
    QTemporaryDir work(QString::fromStdString(pattern.string()));
    check(work.isValid(),"Cannot reserve complex header-validation scratch");
    const auto dependencies=abi_headers(work.path().toStdString(),archive);
    for (const auto &member : dependencies.getMemberNames())
      runtimes[member]=dependencies[member];
    runtimes["native_adapter_base"]=pin_of(v5_root()/file_adapter);
    runtimes["native_abi_control"]=pin_of(v5_root()/complex_control);
  }
  const auto names = headers.getMemberNames();
  const auto signed_headers = packaged_evidence_members(archive,{names.begin(),names.end()});
  for (const auto &[member,content] : signed_headers) {
    const auto installed = Path("/")/member;
    check(headers[member]==sha(content) && headers[member]==digest(installed),
          "Native declaration header differs from the signed source: "+member);
    runtimes[member] = pin_of(installed);
  }
  auto crosswalk=object(), shortlisted=object(), families=object(), dispositions=object();
  std::set<std::string> covered;
  const auto compared=comparison_catalogs(grant,covered);
  const auto allowed = strings(grant["profile_families"]);
  unsigned bounded=0, reference_cases=0, known_overlap=0;
  for (const auto &id : passive.getMemberNames()) {
    const auto &row=passive[id], &header=row["header_sha256"];
    const auto member=row["member"].asString();
    const auto identity = array({"unllm.native-passive-profile-candidate/1",source["archive"]["sha256"],
        row["member"],header,row["line"],row["column"],row["symbol"],row["signature"]});
    check(row["candidate_id"]==id && headers[member]==header && sha(dump(identity,false))==id,
          "Native passive candidate crossed its exact signed declaration");
    auto &link = crosswalk[id];
    link=object({{"declaration_sha256",sha(dump(identity,false))},{"status",row["disposition"]}});
    if (row["disposition"]!="bounded_reference")
      continue;
    ++bounded;
    const auto profile_key=row["profile"].asString();
    const auto &profile=profiles[profile_key];
    const auto op=profile["operation"].asString(), symbol=row["symbol"].asString();
    const auto method=derived ? std::string("complex") : profile["method"].asString();
    const auto operation_pattern=derived ? "[a-z][a-z0-9_]*(\\.[a-z0-9_]+)+" : "[a-z][a-z0-9_]*";
    auto slug=op;
    std::replace(slug.begin(),slug.end(),'.','_');
    auto &family=families[method];
    family["bounded_declarations"]=family["bounded_declarations"].asUInt()+1;
    const auto ids=strings(profile["candidate_ids"]);
    check(std::regex_match(op,std::regex(operation_pattern)) &&
          std::ranges::find(allowed,method)!=allowed.end() && profile["symbol"]==symbol &&
          std::ranges::find(ids,id)!=ids.end() && operations.isMember(op),"Invalid native bounded profile join");
    if (derived) {
      check(profile["method"]=="signed_complex_family" && profile["rule"]["mapping_sha256"]==document["mapping_sha256"],
            "Unexpected source-derived complex rule");
      check_complex_profile(row,profile,operations[op]);
      reference_cases+=profile["cases"].size();
    }
    link["family"]=method;
    link["behavior"]=op;
    if (derived && profile["meaning"]["kind"]=="magnitude") {
      check(covered.contains("native_hypot") && profile["meaning"]["projection"]=="real_scalar",
            "The projected complex magnitude overlap needs its exact parent operation");
      link["status"]="prior_reference_overlap";
      link["duplicate_of"]="native_hypot";
      ++known_overlap;
      continue;
    }
    if (!operations[op]["prior_overlap"].empty()) {
      link["status"]="prior_reference_overlap";
      continue;
    }
    if (covered.contains(symbol) || covered.contains("native_"+slug)) {
      link["status"]="current_catalog_overlap";
      continue;
    }
    if (!supported_prototype(row,method)) {
      link["status"]="unsupported_calling_shape";
      continue;
    }
    const std::string runtime_id = (method=="math" || derived) && exports.at("libm.so.6").contains(symbol) ? "libm.so.6" : "libc.so.6";
    if (!exports.at(runtime_id).contains(symbol)) {
      link["status"]="no_verified_runtime_export";
      continue;
    }
    const auto measured_id = sha(dump(array({"unllm.native-bulk-candidate/1",id,row["signature"],
        runtimes[runtime_id]["sha256"],profile_key}),false));
    auto declaration=row;
    declaration["passive_candidate_id"]=row["candidate_id"];
    declaration["candidate_id"]=measured_id;
    declaration["archive_sha256"]=source["archive"]["sha256"];
    const auto policy=policy_for(profile);
    auto candidate=object({{"family","glibc"},{"runtime_id",runtime_id},{"profile",object({{"id",native_profile},
         {"from","application/json"},{"method",method},{"meaning",op},{"policy",policy},{"scope",profile["scope"]},
         {"breadth",generality(row,method,policy)}})},{"operation","native_"+slug},
         {"wrapper","invoke_native_"+slug+"_"+id.substr(0,12)},{"description",derived ? profile["donor"]["clause"] : profile["rule"]["anchor"]},
         {"source",source},{"declaration",declaration},{"manual",profile["manual"]},{"profile_id",profile_key},
         {"cases",array({case_batch(profile["cases"])})},{"native_cases",profile["cases"]}});
    if (derived)
      candidate["profile"]["complex_meaning"]=profile["meaning"];
    candidate["adapter_sha256"]=sha(native_candidate_header(candidate,runtimes[runtime_id]));
    shortlisted[id]=candidate;
    link["implementation_sha256"]=runtimes[runtime_id]["sha256"];
    link["measured_candidate_id"]=measured_id;
    link["status"]="runtime_verified";
  }
  if (derived)
    check(reference_cases==handoff["cases_checked"].asUInt() && known_overlap==1 &&
          bounded==counts["candidate_dispositions"]["bounded_reference"].asUInt() && bounded==profiles.size() &&
          bounded==limits["max_attempted_candidates"].asUInt()+known_overlap,"Complex reference census differs from the grant");
  check(passive.size()==counts["candidate_ids"].asUInt() && (derived || bounded==163) && profiles.size()==counts["profiles"].asUInt() &&
        operations.size()==counts["distinct_behavior_groups"].asUInt() && !shortlisted.empty(),
        "The native crosswalk did not reconcile the frozen passive and bounded inventories");
  const auto pattern=runs/"v5-native-validate-XXXXXX";
  check_corpus(pattern);
  QTemporaryDir scratch(QString::fromStdString(pattern.string()));
  check(scratch.isValid(),"Cannot reserve native validation scratch");
  const auto validated=validate_inputs(scratch.path().toStdString(),shortlisted,runtimes,derived);
  std::map<std::string,Strings> group;
  for (const auto &id : shortlisted.getMemberNames()) {
    if (validated[id]=="ok") {
      crosswalk[id]["status"]="verified_profile_variant";
      group[shortlisted[id]["profile"]["meaning"].asString()].push_back(id);
    } else {
      crosswalk[id]["status"]="input_validation_refused";
      crosswalk[id]["reason"]=validated[id];
    }
  }
  auto jobs=object(), cohort=object();
  for (const auto &[op,ids] : group) {
    const auto rank=[&](const std::string &id) {
      const auto &variant=shortlisted[id];
      return std::make_pair(variant["profile"]["breadth"].asInt(),variant["native_cases"].size());
    };
    const auto &chosen=*std::ranges::max_element(ids,{},rank);
    const auto &candidate=shortlisted[chosen];
    const auto job="family-bulk-"+candidate["declaration"]["candidate_id"].asString().substr(0,24);
    check(!jobs.isMember(job),"Native measured candidate key collision");
    jobs[job]=candidate;
    crosswalk[chosen]["status"]="enrolled";
    crosswalk[chosen]["job"]=job;
    cohort[op]=chosen;
  }
  for (const auto &row : crosswalk) {
    const auto status=row["status"].asString(), family=row["family"].asString();
    dispositions[status]=dispositions[status].asUInt()+1;
    if (!family.empty())
      families[family]["dispositions"][status]=families[family]["dispositions"][status].asUInt()+1;
  }
  check(!jobs.empty() && jobs.size()<=limits["max_attempted_candidates"].asUInt(),
        "No safe native group or approved native cap exceeded");
  const auto &refs = grant["reference_seal"];
  auto scope=object({{"reference_manifest",ref},
      {"reference_seal",refs},{"reference_handoff",grant["reference_handoff"]},{"donor",donor},{"catalog_comparison",compared},
      {"crosswalk_sha256",sha(dump(crosswalk))},{"scope_validation_sha256",sha(dump(validated))},
      {"stable_preselection","Greatest verified calling domain, then more frozen cases, then lowest passive ID"}});
  if (derived) {
    scope["reference_partition"]=grant["reference_partition"];
    scope["reference_mapping"]=grant["reference_mapping"];
    scope["abi_control"]=object({{"two_operand_lane_order",true},{"scalar_projection",true},
        {"rne_observed_and_restored",true},{"refused_inputs",8},{"target_calls",0}});
    scope["reference_census"]=object({{"first_blind",handoff["original_new_operation_hits"]},
        {"revised",handoff["revised_hits"]},{"withheld_roots",handoff["whole_operations_withheld"]},
        {"complete_cases",reference_cases},{"prior_overlap",known_overlap}});
  } else {
    scope["reference_rules"]=grant["reference_rules"];
  }
  return object({{"schema","unllm.bulk-qualification-preflight/1"},{"approval",authority["proposal"]},{"decision",authority["decision"]},
      {"discovery",grant["source_inventory"]},{"parent",grant["qualification_baseline"]},{"limits",limits},{"runtime",runtimes},
      {"discovery_counts",counts},{"counts",object({{"passive_ids",passive.size()},{"bounded_ids",bounded},
          {"profiles",profiles.size()},{"behavior_groups",operations.size()},{"eligible",jobs.size()},{"families",families},
          {"dispositions",dispositions}})},{"candidates",jobs},{"passive_crosswalk",crosswalk},{"selected_groups",cohort},
      {"adapter",pin_of(v5_root()/(derived ? complex_adapter : file_adapter))},{"probe",pin_of(v5_root()/"fixtures/bulk-api-adapter.hpp")},
      {"compiler",grant["compiler"]},{"native_scope",scope},{"production_activation",false}});
}
} // namespace v5
