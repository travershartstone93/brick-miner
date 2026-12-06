#include "standard_program_reference.hpp"
#include "sqlite_projection.hpp"
#include <algorithm>
#include <cmath>
#include <regex>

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
  unsigned nodes=0;

  bool check(const J &value,unsigned depth=0) {
    if (++nodes>512 || depth>14) return false;
    if (value.isNull()) return true;
    if (value.isBool()) return value.asBool();
    if (value.isNumeric()) {
      const auto number=value.asDouble();
      return std::isfinite(number) && std::abs(number)<=9007199254740991.0;
    }
    if (value.isString()) return scalar_text(value,1024);
    if (!value.isObject() || value.size()!=1) return false;
    const auto tag=value.getMemberNames().front();
    const auto &body=value[tag];
    if (tag=="char") {
      if (!body.isUInt()) return false;
      const auto point=body.asUInt();
      return point<=0x10ffff && (point<0xd800 || point>0xdfff);
    }
    if (tag=="bits") {
      if (!scalar_text(body,512)) return false;
      return body.asString().find_first_not_of("01")==std::string::npos;
    }
    static const std::regex name("[A-Z0-9_-]{1,48}");
    static const std::regex integer("0|-?[1-9][0-9]{0,127}");
    if (tag=="symbol" || tag=="keyword") return body.isString() && std::regex_match(body.asString(),name);
    if (tag=="integer") return body.isString() && std::regex_match(body.asString(),integer);
    const bool pair=tag=="pair" || tag=="ratio" || tag=="complex";
    if (!body.isArray() || (pair && body.size()!=2) || (tag=="list" && body.empty()) ||
        (!pair && tag!="list" && tag!="vector")) return false;
    if (tag=="ratio") {
      const auto valid=[](const J &v) {
        return v.isInt64() || (v.isObject() && v.size()==1 && v["integer"].isString() &&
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
    ValueBudget given, observed;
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
} // namespace

J standard_program_reference_census(const J &source) {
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

  std::set<std::string> names;
  auto records=array(), counts=object();
  unsigned projected=0;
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
      try {
        const auto verified=checked_reference(entry);
        row["reference_case_count"]=verified["case_count"];
        row["reference_input_sha256"]=sha(dump(verified["input"],false));
        row["reference_output_sha256"]=sha(dump(verified["expected"],false));
        row["operation_group"]=entry["operation_group"];
        ++projected;
        disposition=entry["domain"]["kind"]=="finite_witnesses" ?
            "standard_source_supported_domain_pending" : "standard_native_service_join_pending";
      } catch (const std::exception &error) {
        disposition=error.what();
      }
    }
    row["status"]=disposition;
    counts[disposition]=counts[disposition].asUInt()+1;
    records.append(row);
  }
  return object({{"records",records},{"report",object({{"id","ecl"},{"reference",source["reference"]},
      {"reference_counts",frozen["counts"]},{"all_declarations",decls.size()},{"typed_fixture_projections",projected},
      {"dispositions",counts},{"ordinary_eligible",0},{"candidate_attempts",0}})}});
}
} // namespace v5
