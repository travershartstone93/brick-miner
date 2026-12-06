#include "standard_program_reference.hpp"
#include "sqlite_projection.hpp"
#include "bulk_qualification.hpp"
#include "native_file_program.hpp"
#include <algorithm>
#include <cmath>
#include <regex>
#include <sstream>

#include <QList>
#include <QString>

namespace v5 {
namespace {
bool hash(const J &value) {
  if (!value.isString()) return false;
  const auto text=value.asString();
  return text.size()==64 && text.find_first_not_of("0123456789abcdef")==text.npos;
}

bool located(const J &proof) {
  if (!proof.isObject() || !proof["member"].isString() || !proof["line"].isUInt() ||
      proof["line"].asUInt()==0 || !hash(proof["sha256"])) return false;
  const Path member=proof["member"].asString();
  return !member.empty() && !member.is_absolute() && member.lexically_normal()==member &&
         std::ranges::none_of(member,[](const auto &component) { return component=="." || component==".."; });
}

bool scalar_text(const J &value,std::size_t cap) {
  return value.isString() && value.asString().size()<=cap &&
         value.asString().find('\0')==std::string::npos;
}

unsigned verify_references(const J &value,unsigned depth=0) {
  check(depth<=8,"standard_provenance_nesting_exceeds_bound");
  if (value.isObject() && value.isMember("path") && value.isMember("sha256")) {
    const auto ref=object({{"path",value["path"]},{"sha256",value["sha256"]}});
    (void)pinned_projection_input(ref,128*1024*1024);
    return 1;
  }
  unsigned n=0;
  if (value.isObject() || value.isArray())
    for (const auto &child : value) n+=verify_references(child,depth+1);
  return n;
}

struct ValueBudget {
  bool input;
  unsigned nodes=0;

  bool check(const J &value,unsigned depth=0) {
    if (++nodes>512 || depth>14) return false;
    if (value.isNull()) return true;
    if (value.isBool()) return value.asBool();
    if (value.isNumeric()) {
      const auto number=value.asDouble();
      return std::isfinite(number) && (input ? std::abs(number)<=4096 :
             value.type()==Json::realValue || std::abs(number)<=9007199254740991.0);
    }
    if (value.isString()) {
      const auto text=value.asString();
      const auto decoded=QString::fromUtf8(text);
      return decoded.toUtf8().toStdString()==text &&
             (input ? text.size()<=1024 : decoded.toUcs4().size()<=4096);
    }
    if (!value.isObject() || value.size()!=1) return false;
    const auto tag=value.getMemberNames().front();
    const auto &body=value[tag];
    if (tag=="char") {
      if (!body.isUInt()) return false;
      const auto point=body.asUInt();
      return point<=0x10ffff && (point<0xd800 || point>0xdfff);
    }
    if (tag=="bits") {
      if (!scalar_text(body,128)) return false;
      return body.asString().find_first_not_of("01")==std::string::npos;
    }
    static const std::regex name("[A-Z0-9_-]{1,48}");
    static const std::regex integer("0|-?[1-9][0-9]{0,4095}");
    if (tag=="symbol" || tag=="keyword")
      return body.isString() && (input ? std::regex_match(body.asString(),name) : scalar_text(body,1024));
    if (tag=="integer") return !input && scalar_text(body,4096) && std::regex_match(body.asString(),integer);
    const bool pair=tag=="pair" || tag=="ratio" || tag=="complex";
    if (!body.isArray() || body.size()>128 || (pair && body.size()!=2) || (tag=="list" && body.empty()) ||
        (!pair && tag!="list" && tag!="vector")) return false;
    if (tag=="complex" && input && (!body[0u].isNumeric() || !body[1u].isNumeric())) return false;
    if (tag=="ratio") {
      const auto valid=[&](const J &v) {
        return v.isInt64() || (!input && v.isObject() && v.size()==1 && scalar_text(v["integer"],4096) &&
                              std::regex_match(v["integer"].asString(),integer));
      };
      if (!valid(body[0u]) || !valid(body[1u])) return false;
      const auto &denom=body[1u];
      if (denom.isInt64() ? denom.asInt64()<=0 :
          denom["integer"].asString().starts_with('-') || denom["integer"].asString()=="0") return false;
    }
    return std::ranges::all_of(body,[&](const auto &element) { return check(element,depth+1); });
  }
};

J checked_reference(const J &declaration) {
  const auto &domain=declaration["domain"], &cases=declaration["cases"], &arity=domain["arity"];
  const auto &group=declaration["operation_group"];
  static const std::regex group_id("[a-z][a-z0-9_.-]{2,119}");
  check(group.isString() && std::regex_match(group.asString(),group_id) &&
        declaration["meaning"].isObject() && declaration["effects"].isArray() &&
        domain.isObject() && domain["kind"].isString() && arity["minimum"].isUInt() &&
        arity["maximum"].isUInt() && arity["maximum"].asUInt()<=12 &&
        arity["minimum"].asUInt()<=arity["maximum"].asUInt() &&
        cases.isArray() && cases.size()>=2 && cases.size()<=256,
        "standard_reference_missing_domain_or_bounded_cases");

  std::set<std::string> ids, distinct_arguments, results;
  auto inputs=array(), outputs=array();
  for (const auto &trial : cases) {
    const auto &arguments=trial["arguments"], &values=trial["values"], &origin=trial["origin"];
    check(scalar_text(trial["id"],96) && !trial["id"].asString().empty() && ids.insert(trial["id"].asString()).second &&
          arguments.isArray() && arguments.size()>=arity["minimum"].asUInt() &&
          arguments.size()<=arity["maximum"].asUInt() && values.isArray() && values.size()<=128 &&
          (origin=="ansi_literal_checked_in_sbcl" || origin=="ansi_projection_checked_in_sbcl" ||
           origin=="sbcl_variation") && located(trial["source"]),"standard_reference_crossed_case_identity_or_arity");
    ValueBudget given{true}, observed{false};
    check(std::ranges::all_of(arguments,[&](const auto &v){return given.check(v);}) &&
          std::ranges::all_of(values,[&](const auto &v){return observed.check(v);}),
          "standard_reference_value_outside_bounded_algebra");
    distinct_arguments.insert(dump(arguments,false));
    results.insert(dump(values,false));
    inputs.append(object({{"id",trial["id"]},{"arguments",arguments}}));
    outputs.append(object({{"id",trial["id"]},{"values",values}}));
  }
  check(distinct_arguments.size()>=2 && results.size()>=2,"standard_reference_does_not_distinguish_behavior");
  const auto input=object({{"schema","unllm.standard-arguments/1"},{"rows",inputs}});
  const auto output=object({{"schema","unllm.standard-results/1"},{"rows",outputs}});
  check(dump(input,false).size()<=262144 && dump(output,false).size()<=1048576,"standard_reference_file_outside_bound");
  return object({{"input",input},{"expected",output},{"case_count",cases.size()},
      {"distinct_arguments",static_cast<unsigned>(distinct_arguments.size())},
      {"distinct_values",static_cast<unsigned>(results.size())}});
}

struct TrustedParts {
  J manifest;
  std::vector<std::string> registrations;
};

struct ReferenceObservations {
  std::map<std::string,J> requests, responses;
  Files suite;
};

ReferenceObservations verify_observations(const J &reference,const Path &keyring) {
  if (!reference.isMember("oracle_batches") && !reference.isMember("requests")) return {};
  const auto requests=load(pinned_projection_input(reference["requests"],16*1024*1024));
  const auto &batches=reference["oracle_batches"];
  const auto &origin=reference["provider"]["archive"]["artifact"]["sha256"];
  const auto &oracle=reference["oracle"]["implementation"];
  const auto domain=reference.isMember("source_inference") ? "unllm.standard-source-derived-case/1" :
                                                           "unllm.standard-program-case/1";
  check(requests.isArray() && requests.size()<=4500 &&
        reference["counts"]["oracle_attempts"].asUInt()==requests.size() &&
        batches.isArray() && batches.size()<=25 && hash(origin) &&
        oracle["binary"]["artifact"]["sha256"]!=reference["provider"]["binary"]["artifact"]["sha256"],
        "standard_independent_observation_scope_differs");
  const auto oracle_package=pinned_projection_input(oracle["binary"]["artifact"],96*1024*1024);
  const auto signature=pinned_projection_input(oracle["signature"]);
  check(digest(keyring)==oracle["keyring"]["sha256"].asString(),"standard_oracle_keyring_differs");
  const auto signer=run({"/usr/bin/gpgv","--keyring",keyring,"--status-fd","1",signature,oracle_package},
                        {.seconds=12,.max_output_bytes=32768});
  check(signer.find("[GNUPG:] VALIDSIG ")!=signer.npos,"standard_independent_oracle_signer_missing");

  const auto &suite=reference["suite"];
  const auto tail=Path(suite["upstream"].asString()).filename();
  const auto revision=suite["revision"].asString();
  static const std::regex project("[A-Za-z0-9_-]+"), commit("[a-f0-9]{40}");
  check(tail.extension()==".git" && std::regex_match(tail.stem().string(),project) &&
        std::regex_match(revision,commit) && suite["read_as_data"]==true,"standard_suite_provenance_differs");
  const std::string prefix=tail.stem().string()+"-"+revision+"/";
  std::set<std::string> wanted{prefix+suite["license"]["member"].asString()};
  ReferenceObservations result;
  for (const auto &request : requests) {
    const auto id=request["id"].asString();
    const auto &source=request["source"];
    check(request["name"].isString() && request["arguments"].isArray() && located(source) &&
          id==sha(dump(array({domain,origin,request["name"],request["arguments"]}),false)) &&
          result.requests.emplace(id,request).second,"standard_independent_request_crossed_or_repeated");
    wanted.insert(prefix+source["member"].asString());
  }
  const auto archive=pinned_projection_input(suite["archive"]["artifact"],16*1024*1024);
  auto members=corpus_archive_members(archive,wanted);
  for (auto &[name,data] : members)
    result.suite.emplace(name.substr(prefix.size()),std::move(data));
  check(located(suite["license"]) &&
        sha(result.suite.at(suite["license"]["member"].asString()))==suite["license"]["sha256"].asString(),
        "standard_suite_license_differs");
  for (const auto &[id,request] : result.requests) {
    const auto &site=request["source"];
    const auto &data=result.suite.at(site["member"].asString());
    check(sha(data)==site["sha256"].asString() && site["line"].asUInt()<=1+std::ranges::count(data,'\n'),
          "standard_independent_suite_site_differs");
  }
  for (const auto &batch : batches) {
    (void)pinned_projection_input(batch["program"]);
    const auto file=pinned_projection_input(batch["responses"],3*1024*1024);
    std::istringstream lines(bytes(file));
    unsigned read=0;
    for (std::string line; std::getline(lines,line); ++read) {
      const auto row=parse(line);
      const auto id=row["id"].asString();
      check(result.requests.contains(id) && row["status"].isString() &&
            result.responses.emplace(id,row).second,"standard_independent_response_crossed_or_repeated");
    }
    check(read==batch["attempts"].asUInt() && read<=180,"standard_independent_response_count_differs");
  }
  check(result.responses.size()==result.requests.size(),"standard_independent_response_is_missing");
  return result;
}

void verify_observed_case(const J &declaration,const J &trial,const ReferenceObservations &ledger) {
  const auto id=trial["id"].asString();
  const auto request=ledger.requests.find(id), response=ledger.responses.find(id);
  check(request!=ledger.requests.end() && response!=ledger.responses.end() &&
        request->second["name"]==declaration["name"] && request->second["source"]==trial["source"] &&
        request->second["origin"]==trial["origin"] && request->second["derivation"]==trial["derivation"] &&
        dump(request->second["arguments"],false)==dump(trial["arguments"],false) &&
        response->second["status"]=="observed" && dump(response->second["values"],false)==dump(trial["values"],false),
        "standard_case_crosses_pinned_independent_observation");
  if (trial["origin"]!="sbcl_variation") {
    const auto &values=trial["values"];
    const auto comparison=request->second["projection"].asBool() && !values.empty() ? array({values[0u]}) : values;
    check(dump(comparison,false)==dump(request->second["expected"],false),"standard_case_crosses_original_suite_assertion");
  }
}

TrustedParts verify_native_parts(const J &source,const Path &keyring) {
  if (!source.isMember("parts")) return {};
  const auto parts=load(pinned_projection_input(source["parts"],16*1024*1024));
  const auto build=load(pinned_projection_input(source["native_build"]));
  check(parts["schema"]=="unllm.standard-native-parts/1" &&
        parts["plan_sha256"]==source["native_build"]["sha256"] &&
        parts["reference"]==source["reference"] && build["reference"]==source["reference"] &&
        build["schema"]=="unllm.standard-native-build/1" &&
        parts["package"]==build["package"] && parts["source"]==build["source"] &&
        parts["candidate_executions"].isUInt() && parts["candidate_executions"].asUInt()==0 &&
        parts["declarations"].isArray() && parts["declarations"].size()<=4096,
        "standard_native_parts_crossed_reference_or_build");
  const auto package=pinned_projection_input(parts["package"],64*1024*1024);
  const auto signature=pinned_projection_input(build["signature"]);
  check(digest(keyring)==build["keyring"]["sha256"].asString(),"standard_native_provider_keyring_differs");
  const auto signing=run({"/usr/bin/gpgv","--keyring",keyring,"--status-fd","1",signature,package},
                         {.seconds=12,.max_output_bytes=32768});
  check(signing.find("[GNUPG:] VALIDSIG ")!=signing.npos,"standard_native_provider_signer_missing");
  const auto recipe=bytes(pinned_projection_input(build["recipe"]));
  const auto archive=pinned_projection_input(parts["source"],96*1024*1024);
  const auto build_info=corpus_archive_members(package,{".BUILDINFO"}).at(".BUILDINFO");
  const auto sum=run({"/usr/bin/b2sum",archive},{.seconds=10,.max_output_bytes=2048}).substr(0,128);
  check(build_info.find("\npkgbuild_sha256sum = "+sha(recipe)+"\n")!=build_info.npos &&
        recipe.find("'"+sum+"'")!=recipe.npos,"standard_source_crossed_signed_recipe");
  const auto runtime=pinned_projection_input(parts["runtime"],16*1024*1024);
  const auto member="usr/lib/"+runtime.filename().string();
  check(parts["runtime"]["sha256"]==sha(corpus_archive_members(package,{member},16*1024*1024).at(member)),
        "standard_runtime_crossed_signed_archive");
  static const std::regex soname("libecl\\.so\\.[0-9.]+");
  const auto abi=run({"/usr/bin/readelf","-dW",runtime},{.seconds=6,.max_output_bytes=65536});
  const auto name=parts["soname"].asString();
  check(std::regex_match(name,soname) && abi.find("Library soname: ["+name+"]")!=abi.npos,
        "standard_runtime_soname_is_unsupported");
  const auto registry=parts["registry_member"].asString();
  const auto original=corpus_archive_members(archive,{registry});
  check(registry.ends_with("/src/c/symbols_list.h") && parts["registry_sha256"]==sha(original.at(registry)),
        "standard_registry_digest_differs");
  std::vector<std::string> lines;
  std::istringstream file(original.at(registry));
  for (std::string line; std::getline(file,line);)
    lines.push_back(std::move(line));
  return {parts,std::move(lines)};
}

J verify_link(const J &part,const J &reference,const TrustedParts &trusted) {
  const auto &pieces=trusted.manifest;
  const auto &registry=reference["registration"];
  const auto line=registry["line"].asUInt();
  const auto member=registry["member"].asString();
  check(part["reference_group"]==reference["operation_group"] &&
        part["reference_sha256"]==sha(dump(reference,false)) &&
        part["symbol"]==registry["symbol"] && part["line"].asUInt()==line &&
        (member==pieces["registry_member"].asString() || member=="src/c/symbols_list.h") &&
        registry["sha256"]==pieces["registry_sha256"] &&
        part["library"]["sha256"]==pieces["runtime"]["sha256"] &&
        part["arity"].isInt() && part["arity"].asInt()>=-13 && part["arity"].asInt()<=12 &&
        line>0 && line<=trusted.registrations.size(),
        "standard_native_service_crossed_binding");
  static const std::regex registration(
      R"re(^\{"([^"]+)" ECL_FUN\("(cl_[A-Za-z0-9_]+)", (?:ECL_NAME\()?([A-Za-z0-9_]+)\)?, (-?[0-9]+)\) ECL_VAR\(CL_ORDINARY,)re");
  std::smatch found;
  const auto &declaration=trusted.registrations[line-1];
  check(std::regex_search(declaration,found,registration) && found[1].str()==reference["name"].asString() &&
        found[2].str()==part["symbol"].asString() && found[3].str()==found[2].str() &&
        std::stoi(found[4].str())==part["arity"].asInt(),"standard_signed_registration_does_not_match");
  const auto service=pinned_projection_input(part["service"],8*1024*1024);
  const auto library=pinned_projection_input(part["library"],16*1024*1024);
  check(service.parent_path()==library.parent_path() && service.filename()=="part.so" &&
        library.filename()==pieces["soname"].asString(),"standard_service_runtime_layout_differs");
  const auto dynamic=run({"/usr/bin/readelf","-dW",service},{.seconds=6,.max_output_bytes=65536});
  const auto imports=run({"/usr/bin/nm","-D","--undefined-only",service},{.seconds=6,.max_output_bytes=65536});
  const auto exports=run({"/usr/bin/nm","-D","--defined-only",service},{.seconds=6,.max_output_bytes=65536});
  check(dynamic.find("["+pieces["soname"].asString()+"]")!=dynamic.npos &&
        dynamic.find("[$ORIGIN]")!=dynamic.npos && imports.find(" "+part["symbol"].asString()+"\n")!=imports.npos &&
        exports.find(" unllm_standard_file_1\n")!=exports.npos,"standard_service_lost_native_callable_or_abi");
  return object({{"service",part["service"]},{"library",part["library"]},{"arity",part["arity"]},
      {"soname",pieces["soname"]},{"signature_symbol",part["symbol"]}});
}

class SourceValueProfile {
  const J &reference_;
  std::string prefix_;
  Files signed_source_;

  std::string located_line(const J &proof) const {
    const auto found=signed_source_.find(prefix_+proof["member"].asString());
    check(located(proof) && found!=signed_source_.end() && sha(found->second)==proof["sha256"].asString(),
          "standard_source_claim_crossed_archive_member");
    std::size_t offset=0;
    for (unsigned line=1;line<proof["line"].asUInt();++line) {
      offset=found->second.find('\n',offset);
      check(offset!=std::string::npos,"standard_source_claim_crossed_source_line");
      ++offset;
    }
    return found->second.substr(offset,std::min<std::size_t>(4096,found->second.size()-offset));
  }

  std::pair<J,J> value_domain(const J &node,const J &abi,const std::string &parameter,
                              const std::string &body) const {
    // Match source-level ABI shapes, without naming any selected operations.
    // These two direct reads have checked representation guards.
    const auto field=node["value_fields"].size()==1 ? node["value_fields"][0u].asString() : "";
    const auto p=parameter;
    const std::string wrong_type="FEwrong_type_only_arg\\(@\\[[a-z-]+\\],"+p+",@\\[";
    const auto check_primitives=[&](const std::map<std::string,std::string> &expected) {
      check(abi.size()==expected.size(),"standard_source_field_access_unproved");
      for (const auto &[name,role] : expected)
        check(abi[name]["role"]==role && located_line(abi[name]["declaration"]).find(name)!=std::string::npos,
              "standard_source_field_access_unproved");
    };
    if (field=="ratio.num" || field=="ratio.den") {
      const bool denominator=field=="ratio.den";
      std::map<std::string,std::string> roles{{"ecl_t_of","type_read"},{"FEwrong_type_only_arg","typed_condition_exit"}};
      if (denominator) roles["ecl_make_fixnum"]="scalar_construction";
      check_primitives(roles);
      const auto integer_branch=denominator ? p+"=ecl_make_fixnum\\(1\\);" : "";
      check(std::regex_match(body,std::regex("switch\\(ecl_t_of\\("+p+"\\)\\)\\{caset_ratio:"+p+"="+p+
          "->ratio\\."+(denominator?"den":"num")+";break;caset_fixnum:caset_bignum:"+integer_branch+
          "break;default:"+wrong_type+"rational\\]\\);\\}\\@\\(return"+p+"\\)")),
          "standard_source_rational_guard_not_supported");
      return {array({"integer","ratio"}),array({"integer"})};
    }
    if (field=="array.dim") {
      check_primitives({{"ecl_unlikely","branch_hint"},{"ECL_ARRAYP","type_read"},
                        {"FEwrong_type_only_arg","typed_condition_exit"},{"ecl_make_fixnum","scalar_construction"}});
      check(std::regex_match(body,std::regex("if\\(ecl_unlikely\\(!ECL_ARRAYP\\("+p+
          "\\)\\)\\)"+wrong_type+"array\\]\\);\\@\\(returnecl_make_fixnum\\("+p+"->array\\.dim\\)\\);")),
          "standard_source_array_guard_not_supported");
      return {array({"text","vector","bits"}),array({"integer"})};
    }
    return {};
  }

public:
  explicit SourceValueProfile(const J &reference,const J &parts) : reference_(reference) {
    if (!reference.isMember("source_inference") || parts.isNull()) return;
    prefix_=reference["provider"]["archive_root"].asString()+"/";
    std::set<std::string> wanted{prefix_+"COPYING",prefix_+"LICENSE"};
    for (const auto &row : reference["declarations"]) {
      const auto &proof=row["implementation"];
      if (row["disposition"]!="prepared_independent_reference" || proof["closure"].size()!=1) continue;
      wanted.insert(prefix_+proof["closure"][0u]["member"].asString());
      for (const auto &doc : proof["standard_documents"])
        wanted.insert(prefix_+doc["entry"]["member"].asString());
      for (const auto &primitive : proof["abi_primitives"])
        wanted.insert(prefix_+primitive["declaration"]["member"].asString());
    }
    const auto archive=pinned_projection_input(parts["source"],96*1024*1024);
    signed_source_=corpus_archive_members(archive,wanted);
  }

  J admit(const J &row,const J &verified,const J &link) const {
    if (signed_source_.empty() || link.isNull()) return {};
    const auto &proof=row["implementation"], &closure=proof["closure"];
    check(proof["status"]=="bounded_source_closure" &&
          closure.size()==1 && closure[0u]["symbol"]==row["registration"]["symbol"] &&
          closure[0u]["parameters"].size()==1 &&
          row["registration"]["fixed_arity"]==J(1) && proof["standard_documents"].size()==1,
          "standard_source_supported_domain_pending");
    const auto &node=closure[0u], &doc=proof["standard_documents"][0u], &abi=proof["abi_primitives"];
    const auto parameter=node["parameters"][0u].asString(), symbol=node["symbol"].asString();
    const auto source=located_line(node);
    check(located_line(doc["entry"]).starts_with(doc["signed_declaration"].asString()) &&
          doc["signed_declaration"].asString().find(" "+symbol+"(")!=std::string::npos,
          "standard_signed_document_does_not_name_callable");
    static const std::regex identifier("[A-Za-z_][A-Za-z_0-9]*");
    check(std::regex_match(symbol,identifier) && std::regex_match(parameter,identifier) &&
          source.starts_with(symbol+"(cl_object "+parameter+")\n{"),
          "standard_source_definition_shape_not_supported");
    const auto start=source.find('{')+1;
    auto end=start;
    unsigned braces=1;
    for (; end<source.size() && braces; ++end) {
      if (source[end]=='{') ++braces;
      if (source[end]=='}') --braces;
    }
    check(braces==0,"standard_source_definition_body_exceeds_bound");
    auto body=source.substr(start,end-start-1);
    std::erase_if(body,[](unsigned char c){return std::isspace(c);});
    auto [kinds,output_kinds]=value_domain(node,abi,parameter,body);
    const bool predicate=kinds.isNull();
    if (predicate) {
      check(proof["predicate_shape"].asBool() && node["value_fields"].empty(),
            "standard_source_supported_domain_pending");
      const bool enum_read=body.starts_with("cl_typet=ecl_t_of("+parameter+");");
      if (enum_read)
        body.erase(0,std::string("cl_typet=ecl_t_of("+parameter+");").size());
      check(body.starts_with("@(return") && body.ends_with("?ECL_T:ECL_NIL));"),
            "standard_source_not_simple_total_predicate");
      auto expression=body.substr(8,body.size()-8-std::string("?ECL_T:ECL_NIL));").size());
      const std::string arg=enum_read ? "t" : parameter;
      // The class policy covers reads of the reviewed ECL representation.
      // It never uses callable names to choose which registrations to enroll.
      static const std::set<std::string> type_reads{"Null","CONSP","ECL_SYMBOLP","ECL_ATOM",
          "ECL_COMPLEXP","ECL_CHARACTERP","ECL_NUMBER_TYPE_P","ECL_REAL_TYPE_P","ECL_STRINGP",
          "ECL_ARRAYP","ECL_VECTORP","ECL_BIT_VECTOR_P","ECL_BASE_STRING_P","ECL_BASE_CHAR_P",
          "ECL_FIXNUMP","ecl_t_of"};
      auto used=std::set<std::string>{};
      if (enum_read) used.insert("ecl_t_of");
      for (const auto &name : abi.getMemberNames()) {
        check(abi[name]["role"]=="type_read" && type_reads.contains(name) &&
              located_line(abi[name]["declaration"]).find(name)!=std::string::npos,
              "standard_source_predicate_has_unproved_primitive");
        if (expression.find(name+"("+arg+")")==expression.npos) continue;
        expression=replace(expression,name+"("+arg+")","1");
        used.insert(name);
      }
      if (enum_read)
        expression=std::regex_replace(expression,std::regex("t==t_[a-z0-9_]+"),"1");
      std::erase(expression,'(');
      std::erase(expression,')');
      check(!expression.empty() && used.size()==abi.size() &&
            std::regex_match(expression,std::regex("!?1(?:(?:\\|\\||&&)!?1)*")),
            "standard_source_predicate_condition_not_supported");
      kinds=array({"nil","truth","text","number","integer","list","vector","bits","char","symbol","keyword","pair","ratio","complex"});
      output_kinds=array({"nil","truth"});
    }

    const auto &donor=reference_["provider"];
    auto cases=array();
    const auto &expected=verified["expected"];
    bool nil=false,truth=false;
    for (const auto &out : expected["rows"]) {
      const auto &values=out["values"];
      check(values.size()==1 && (predicate ? values[0u].isNull() || values[0u]==true : values[0u].isInt64()),
            "standard_source_reference_crossed_output_shape");
      nil|=values[0u].isNull();
      truth|=values[0u]==true;
    }
    check(!predicate || (nil && truth),"standard_predicate_missing_independent_true_or_false");
    cases.append(object({{"bytes",dump(verified["input"])},{"expected",expected}}));
    for (bool present : {true,false}) {
      cases.append(object({{"bytes",dump(object({{"schema","unllm.standard-arguments/1"},
          {"rows",array({object({{"id","invalid_arity"},{"arguments",array()}})})}}))},{"refuse",true},
          {"existing_destination",present},{"refusal_reason","Standard service refused the file"}}));
    }
    if (!predicate)
      cases.append(object({{"bytes",dump(object({{"schema","unllm.standard-arguments/1"},
          {"rows",array({object({{"id","invalid_type"},{"arguments",array({true})}})})}}))},
          {"refuse",true},{"refusal_reason","Standard service refused the file"}}));
    auto operation=row["operation_group"].asString();
    for (char &c : operation)
      if (!std::isalnum(static_cast<unsigned char>(c))) c='_';
    operation="mined_standard_"+operation;
    const auto signature=object({{"arguments",array({kinds})},{"values",array({output_kinds})},
       {"required",1},{"nonzero_arguments",array()},{"input_limits",object({
           {"numeric_magnitude",4096},{"sequence_length",128},{"tree_nodes",512},{"depth",14},
           {"text_bytes",1024},{"id_bytes",96},{"tagged_integers",false}})}});
    const auto soname=link["soname"].asString();
    const auto files=object({{"part.so",link["service"]},{soname,link["library"]}});
    const auto runtime=object({{"entry","part.so"},{"files",object({{"part.so",link["service"]["sha256"]},
        {soname,link["library"]["sha256"]}})}});
    const auto declaration=object({{"symbol",symbol},{"member",prefix_+node["member"].asString()},
      {"line",node["line"]},{"member_sha256",node["sha256"]},{"candidate_id",row["operation_group"]}});
    auto candidate=object({{"family","ecl"},{"runtime_id","ecl-standard-runtime"},{"operation",operation},
        {"description",row["meaning"]["standard_name"].asString()+" over bounded Common Lisp values."},
        {"profile",object({{"id",native_file_profile},{"method","program_source"},{"from","application/json"},
          {"scope",predicate ? "One inert Common Lisp value per row, one canonical truth value out. The signed implementation reads only type tags." :
           "One bounded typed value and one integer result per row. The signed implementation checks the representation before reading its field."}})},
        {"standard_program",object({{"operation",row["meaning"]["standard_name"]},
          {"standard_anchor",doc["standard_document"]},{"standard_sha256",doc["entry"]["sha256"]},
          {"signature",signature},{"effects",array({"bounded_value_only"})},{"runtime",runtime}})},
        {"semantics",object({{"operation",row["operation_group"]},{"input_role","ordered neutral Common Lisp values"},
          {"output_role",predicate ? "ordered canonical Lisp truth values" : "ordered integer properties"}})},
        {"materialization",object({{"files",files}})},{"declaration",declaration},
        {"source_claim",object({{"definition",node},{"standard",doc},{"closure",proof["normalized_closure_sha256"]},{"primitives",abi}})},
        {"source",object({{"package","ecl"},{"version",donor["release"]["version"]},{"archive",donor["archive"]["artifact"]},
          {"signer",donor["signer"]},{"licenses",donor["release"]["licenses"]},
          {"notice_members",array({prefix_+"COPYING",prefix_+"LICENSE"})}})},
        {"adapter_sha256",sha(native_file_header_bytes())},{"cases",cases}});
    (void)native_file_artifacts(candidate);
    return candidate;
  }
};
} // namespace

J standard_program_reference_census(const J &source,const Path &keyring) {
  const auto file=pinned_projection_input(source["reference"],16*1024*1024);
  const auto frozen=load(file);
  const auto &decls=frozen["declarations"];
  check(frozen["schema"]=="unllm.standard-program-reference/1" &&
        frozen["transport"]=="unllm_standard_file_1" && !frozen["illustrative"].asBool() &&
        frozen["provider"].isObject() && frozen["oracle"].isObject() && frozen["suite"].isObject() &&
        frozen["counts"]["target_attempts"].isUInt() && frozen["counts"]["target_attempts"].asUInt()==0 &&
        decls.isArray() && decls.size()<=4096,"standard_reference_is_illustrative_or_unverified");

  for (const auto *field : {"provider","oracle","suite"})
    check(verify_references(frozen[field])>0,"standard_reference_requires_pinned_"+std::string(field));

  const auto ledger=verify_observations(frozen,keyring);
  const auto parts=verify_native_parts(source,keyring);
  if (!parts.manifest.isNull()) {
    check(parts.manifest["source"]==frozen["provider"]["archive"]["artifact"] &&
          parts.manifest["package"]==frozen["provider"]["binary"]["artifact"],
          "standard_reference_crosses_the_signed_native_donor");
  }
  const SourceValueProfile domains(frozen,parts.manifest);
  std::map<std::string,J> linked;
  for (const auto &part : parts.manifest["declarations"])
    if (part["disposition"]=="linked_native_component")
      check(linked.emplace(part["name"].asString(),part).second,"standard_native_service_repeated");
  std::set<std::string> names;
  auto records=array(), counts=object(), jobs=object();
  unsigned projected=0, proved_links=0, joined_cases=0;
  for (const auto &entry : decls) {
    const auto &registration=entry["registration"];
    const auto name=entry["name"].asString();
    check(!name.empty() && name.size()<=120 && names.insert(name).second && located(registration) &&
          scalar_text(registration["symbol"],120) && entry["disposition"].isString(),
          "standard_reference_registration_missing_or_repeated");
    auto row=object({{"source","ecl"},{"meaning",name},{"entry",registration},
        {"passive_id",sha(dump(array({"unllm.standard-program-declaration/1",registration,name}),false))}});
    auto disposition=entry["disposition"].asString();
    if (disposition=="prepared_independent_reference") {
      if (frozen.isMember("requests")) {
        for (const auto &trial : entry["cases"])
          verify_observed_case(entry,trial,ledger);
        joined_cases+=entry["cases"].size();
      }
      const auto service=linked.extract(name);
      if (service) {
        row["native_service"]=verify_link(service.mapped(),entry,parts);
        ++proved_links;
      }
      try {
        const auto verified=checked_reference(entry);
        row["reference_case_count"]=verified["case_count"];
        row["reference_input_sha256"]=sha(dump(verified["input"],false));
        row["reference_output_sha256"]=sha(dump(verified["expected"],false));
        row["operation_group"]=entry["operation_group"];
        ++projected;
        disposition=entry["domain"]["kind"]=="finite_witnesses" ? "standard_source_supported_domain_pending" :
            !frozen.isMember("requests") ? "standard_independent_observation_ledger_pending" :
            row.isMember("native_service") ? "standard_runtime_execution_scope_pending" : "standard_native_service_join_pending";
        if (frozen.isMember("source_inference") && row.isMember("native_service")) {
          const auto candidate=domains.admit(entry,verified,row["native_service"]);
          if (!candidate.isNull()) {
            const auto job="family-bulk-"+sha(dump(array({entry["operation_group"],entry["registration"],
                candidate["standard_program"]["signature"]}),false)).substr(0,24);
            check(!jobs.isMember(job),"standard_ordinary_job_identity_repeated");
            jobs[job]=candidate;
            row["job"]=job;
            disposition="source_domain_and_native_service_verified";
          }
        }
      } catch (const std::exception &error) {
        disposition=error.what();
      }
    }
    row["status"]=disposition;
    counts[disposition]=counts[disposition].asUInt()+1;
    records.append(row);
  }
  check(linked.empty(),"standard_native_service_is_unmatched");
  return object({{"records",records},{"jobs",jobs},{"runtime",parts.manifest["runtime"]},{"report",object({{"id","ecl"},{"reference",source["reference"]},
      {"reference_counts",frozen["counts"]},{"all_declarations",decls.size()},{"typed_fixture_projections",projected},
      {"native_parts",source["parts"]},{"verified_native_service_links",proved_links},
      {"verified_independent_case_joins",joined_cases},
      {"dispositions",counts},{"ordinary_eligible",jobs.size()},{"candidate_attempts",0}})}});
}
} // namespace v5
