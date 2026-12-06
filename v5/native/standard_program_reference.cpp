#include "standard_program_reference.hpp"
#include "sqlite_projection.hpp"
#include "bulk_qualification.hpp"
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
          id==sha(dump(array({"unllm.standard-program-case/1",origin,request["name"],request["arguments"]}),false)) &&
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
        request->second["origin"]==trial["origin"] && dump(request->second["arguments"],false)==dump(trial["arguments"],false) &&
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
  std::map<std::string,J> linked;
  for (const auto &part : parts.manifest["declarations"])
    if (part["disposition"]=="linked_native_component")
      check(linked.emplace(part["name"].asString(),part).second,"standard_native_service_repeated");
  std::set<std::string> names;
  auto records=array(), counts=object();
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
      } catch (const std::exception &error) {
        disposition=error.what();
      }
    }
    row["status"]=disposition;
    counts[disposition]=counts[disposition].asUInt()+1;
    records.append(row);
  }
  check(linked.empty(),"standard_native_service_is_unmatched");
  return object({{"records",records},{"report",object({{"id","ecl"},{"reference",source["reference"]},
      {"reference_counts",frozen["counts"]},{"all_declarations",decls.size()},{"typed_fixture_projections",projected},
      {"native_parts",source["parts"]},{"verified_native_service_links",proved_links},
      {"verified_independent_case_joins",joined_cases},
      {"dispositions",counts},{"ordinary_eligible",0},{"candidate_attempts",0}})}});
}
} // namespace v5
