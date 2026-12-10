#include "relational_enrollment.hpp"
#include <algorithm>
#include <cctype>
#include <sstream>

namespace v5 {
namespace {
std::string family_type(std::string type) {
  for (char &c : type) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if (type=="tinyint" || type=="smallint" || type=="integer" || type=="bigint" ||
      type=="hugeint" || type=="int2" || type=="int4" || type=="int8") return "integer";
  if (type=="float" || type=="double" || type=="float4" || type=="float8" || type=="real")
    return "binary_float";
  if (type=="varchar" || type=="bpchar" || type=="text") return "text";
  if (type=="bool" || type=="boolean") return "boolean";
  return type;
}

std::string family_name(std::string name) {
  for (char &c : name) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  for (const auto prefix : {"int2","int4","int8","float4","float8"})
    if (name.starts_with(prefix) && name.size()>std::string_view(prefix).size())
      return name.substr(std::string_view(prefix).size());
  return name;
}

std::string label(std::string name) {
  for (char &c : name)
    if (!std::isalnum(static_cast<unsigned char>(c))) c='_';
  return name.substr(0,48);
}

J trace(const J &observations,const J &profile_review) {
  std::map<std::string,J> by_arguments;
  std::set<std::string> results;
  unsigned independent=0;
  for (const auto &row : observations) {
    const auto key=dump(row["arguments"],false);
    auto [it,inserted]=by_arguments.emplace(key,row);
    if (!inserted) {
      if (dump(it->second["value"],false)!=dump(row["value"],false))
        return object({{"status","conflicting_relational_reference_values"}});
      if (row["provenance"]["independent_assertion"]==true) it->second=row;
    }
  }
  auto sorted=array();
  for (const auto &[key,row] : by_arguments) {
    if (row["value"].isNull()) continue;
    sorted.append(row);
    results.insert(dump(row["value"],false));
    independent+=row["provenance"]["independent_assertion"]==true;
  }
  if (results.size()<2)
    return object({{"status","relational_reference_is_sparse_or_constant"},{"distinct_inputs",sorted.size()}});
  if (independent==0 && profile_review.isNull())
    return object({{"status","relational_original_engine_only"},{"distinct_inputs",sorted.size()}});
  return object({{"status","relational_evidence_ready"},{"rows",sorted},{"independent_rows",independent},
                 {"distinct_values",static_cast<unsigned>(results.size())}});
}
}

J relational_observation(const J &arguments,const J &value,const J &provenance) {
  return object({{"arguments",arguments},{"value",value},{"provenance",provenance}});
}

J relational_trial(const J &release,const J &part,const J &contract,const J &observations) {
  const auto &profile_review=contract["origin"]["independent_profile_review"];
  auto measured=trace(observations,profile_review);
  if (!measured.isMember("rows")) return measured;
  const auto &types=contract["input_types"], &roles=contract["argument_roles"];
  const auto package=release["release"]["package"].asString(), name=contract["name"].asString();
  check(!name.empty() && contract["description"].isString() && !contract["description"].asString().empty() &&
        types.isArray() && roles.isArray() && types.size()==roles.size() && contract["output_type"].isString() &&
        (!types.empty() || contract["kind"]=="scalar"),"Incomplete SQL source signature or roles");
  auto base_types=array();
  for (const auto &type : types) base_types.append(family_type(type.asString()));
  const auto family=object({{"operator_or_function",family_name(contract["family"].asString())},
      {"inputs",base_types},{"result",family_type(contract["output_type"].asString())},{"kind",contract["kind"]}});
  const auto family_key=sha(dump(family,false));
  const auto source_key=sha(dump(array({relational_enrollment,part["id"],types,contract["output_type"],
                                       contract["kind"]}),false));
  auto cases=array(), inputs=array(), outputs=array(), rows=array(), behavior=array();
  const auto emit=[&] {
    const auto input=dump(object({{"schema","unllm.standard-arguments/1"},{"rows",inputs}}));
    check(input.size()<=65536,"SQL reference file exceeds the reviewed transport bound");
    cases.append(object({{"bytes",input},
        {"expected",object({{"schema","unllm.standard-results/1"},{"rows",outputs}})}}));
    inputs=array();
    outputs=array();
  };
  for (const auto &row : measured["rows"]) {
    if (inputs.size()==64) emit();
    check(row["arguments"].isArray() && row["arguments"].size()==types.size(),
          "SQL observation differs from the declared arity");
    const auto id=std::to_string(inputs.size());
    inputs.append(object({{"id",id},{"arguments",row["arguments"]}}));
    outputs.append(object({{"id",id},{"values",array({row["value"]})}}));
    rows.append(row["provenance"]);
    behavior.append(array({row["arguments"],row["value"]}));
  }
  if (!inputs.empty()) emit();
  for (const bool present : {true,false})
    cases.append(object({{"bytes","{\"schema\":\"unllm.standard-arguments/1\",\"rows\":[{\"id\":\"invalid\",\"arguments\":null}]}"},
        {"refuse",true},{"existing_destination",present},{"refusal_reason","Standard service refused the file"}}));
  auto files=part["runtime"], digests=object(), shared=array();
  for (const auto &key : files.getMemberNames()) shared.append(key);
  files["part.so"]=part["service"];
  for (const auto &key : files.getMemberNames()) digests[key]=files[key]["sha256"];
  auto role_pairs=array();
  for (Json::ArrayIndex i=0;i<types.size();++i)
    role_pairs.append(object({{"role",roles[i]},{"type",types[i]}}));
  const auto signature=object({{"schema","unllm.relational-sql-signature/1"},{"arguments",role_pairs},
      {"result",object({{"role","result"},{"type",contract["output_type"]}})},
      {"kind",contract["kind"]},{"domain",contract["domain"]}});
  const auto operation="mined_sql_"+package+"_"+label(name)+"_"+source_key.substr(0,12);
  const auto &definition=contract["definition"];
  auto candidate=object({{"family",package},{"runtime_id","native-file-header-stage"},{"operation",operation},
    {"description",contract["description"]},
    {"declaration",definition},{"source",object({{"package",package},{"version",release["release"]["version"]},
      {"archive",release["archive"]["artifact"]},{"signer",release["signer"]},{"licenses",release["release"]["licenses"]},
      {"notice_members",contract["notice_members"]}})},
    {"materialization",object({{"files",files}})},{"adapter_sha256",sha(native_file_header_bytes())},
    {"profile",object({{"id",native_file_profile},{"method","program_source"},{"from","application/json"},
      {"scope","Ordered neutral JSON rows in the signed SQL signature and the pinned measured domain."},
      {"output_file_limit_bytes",1024*1024}})},
    {"standard_program",object({{"operation",name},{"standard_anchor","sql:"+package+":"+source_key},
      {"standard_sha256",sha(dump(array({release["archive"]["artifact"]["sha256"],family}),false))},
      {"signature",signature},{"effects",array({"bounded_value_only"})},
      {"runtime",object({{"entry","part.so"},{"files",digests},{"shared_files",shared}})}})},
    {"semantics",object({{"operation",contract["family"]},{"input_role",dump(role_pairs,false)},
      {"output_role",contract["output_type"]},{"relational_family",family_key},
      {"relational_behavior",sha(dump(behavior,false))}})},
    {"source_claim",object({{"signature",signature},{"origin",contract["origin"]},
      {"oracle_classes",rows},{"independent_rows",measured["independent_rows"]}})},{"cases",cases}});
  auto trial=object({{"status",measured["status"]},{"candidate",candidate},{"job","family-bulk-"+source_key.substr(0,24)},
      {"family_key",family_key},{"distinct_inputs",behavior.size()},{"independent_rows",measured["independent_rows"]}});
  if (!profile_review.isNull()) trial["independent_profile_review"]=profile_review;
  if (contract["origin"].isMember("independent_rule_review"))
    trial["independent_rule_review"]=contract["origin"]["independent_rule_review"];
  return trial;
}

bool relational_file_cases(const J &input,const J &expected,const J &observations) {
  const auto &in=input["rows"], &out=expected["rows"];
  if (input["schema"]!="unllm.standard-arguments/1" || expected["schema"]!="unllm.standard-results/1" ||
      !in.isArray() || !out.isArray() || !observations.isArray() || in.size()!=out.size() ||
      in.size()>observations.size()) return false;
  std::map<std::string,J> heard;
  std::set<std::string> seen;
  for (const auto &row : observations)
    if (!row["id"].isString() || !heard.emplace(row["id"].asString(),row).second) return false;
  for (Json::ArrayIndex i=0;i<in.size();++i) {
    const auto id=in[i]["id"].asString();
    const auto found=heard.find(id);
    if (found==heard.end() || !seen.insert(id).second || out[i]["id"]!=id ||
        dump(in[i]["arguments"],false)!=dump(found->second["arguments"],false) ||
        dump(out[i]["values"],false)!=dump(array({found->second["value"]}),false)) return false;
  }
  return true;
}

J relational_postgres_trial(const J &release,const J &part,const J &entry,const J &ledger,
                            const J &observations,const J &provenance) {
  const auto &site=ledger["catalog"], &linked=ledger["linked_service"];
  auto archived=ledger["closure"], current=part["materialization"];
  auto archived_part=object(), current_part=object();
  archived.removeMember("part",&archived_part);
  current.removeMember("part",&current_part);
  auto types=array();
  std::istringstream signed_types(entry["proargtypes"].asString());
  for (std::string type;signed_types>>type;) types.append(type);
  check(ledger["oid"]==entry["oid"] && site["oid"]==entry["oid"] &&
        site["line"].asUInt()==entry["line"].asUInt() && ledger["function"]==entry["proname"] &&
        ledger["native_symbol"]==entry["prosrc"] && site["native_symbol"]==entry["prosrc"] &&
        ledger["argument_types"]==types && part["args"]==types && ledger["result"]==entry["prorettype"] &&
        archived==current && archived_part["sha256"]==current_part["sha256"] && linked["id"]==part["id"] &&
        linked["runtime"]==part["runtime"],"PostgreSQL reference crosses signed OID, argument order or original bitcode");
  const auto disposition=ledger["disposition"].asString();
  if (disposition=="independent_semantics_differ" || disposition=="signed_literal_value_differs")
    return object({{"status","relational_reference_counterexample"},{"reference_disposition",disposition},
        {"signed_literals",ledger["signed_postgresql_literals"]},{"counterexamples",ledger["independent_counterexamples"]}});
  if (!ledger["archived_gmp_overlap"].isNull() || !ledger["overlap_with_oid"].isNull())
    return object({{"status","relational_reference_overlap_hold"},{"reference_disposition",disposition},
                   {"overlap_with_oid",ledger["overlap_with_oid"]}});
  const auto &rule=provenance["independent_rule_review"];
  const bool supplemented=disposition=="original_engine_only_pending_independent_semantics" && rule.isObject();
  if (!supplemented && disposition!="independent_model_agreement_pending_candidate" &&
      disposition!="independent_overlap_review")
    return object({{"status",disposition.empty() ? "postgres_reference_missing_disposition" : disposition}});
  const auto &args=ledger["roles"];
  auto roles=array();
  for (const auto &role : args) roles.append(role["role"]);
  auto meaning=ledger["signed_meaning"].asString(), family=ledger["function"].asString();
  const auto &operators=ledger["operators"];
  if (operators.size()==1) {
    family=operators[0u]["symbol"].asString();
    if (meaning.empty()) meaning=operators[0u]["meaning"].asString();
  }
  if (supplemented) {
    const auto &rule_source=rule["source"];
    meaning=rule_source["meaning"].asString();
    if (rule_source.isMember("operator")) family=rule_source["operator"]["symbol"].asString();
  }
  const auto prefix=release["archive_root"].asString()+"/";
  const auto &definition=part["materialization"];
  const auto contract=object({{"name",ledger["function"]},{"family",family},{"kind","scalar"},
      {"description",meaning},{"input_types",types},{"argument_roles",roles},{"output_type",ledger["result"]},
      {"domain",object({{"basis","ordered_signed_scalar_signature_and_bounded_reference"},
        {"arity",types.size()},{"strict",true}})},{"notice_members",array({prefix+"COPYRIGHT"})},
      {"definition",object({{"symbol",entry["prosrc"]},{"member",prefix+definition["source_member"].asString()},
        {"member_sha256",definition["source_sha256"]},{"line",entry["line"]},{"catalog",site}})},
      {"origin",provenance}});
  if (meaning.empty()) return object({{"status","relational_source_meaning_unresolved"}});
  return relational_trial(release,part,contract,observations);
}
}
