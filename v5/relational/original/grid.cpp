#include "profile.hpp"

#include <algorithm>
#include <cmath>
#include <regex>

namespace original_sql {
namespace {
bool contains_any(const std::string &text,const Strings &phrases) {
  return std::ranges::any_of(phrases,[&](const auto &p){return text.find(p)!=text.npos;});
}

std::string context(const Profile &p) {
  return lowercase(dump(p.descriptions,false)+" "+dump(p.roles,false));
}

std::string role(const Profile &p,unsigned i) {
  return i<p.roles.size() && p.roles[i].isString()?lowercase(p.roles[i].asString()):"";
}

std::vector<J> vocabulary(const Type &t,const std::string &slot,unsigned depth=0) {
  if (depth>3) return {};
  if (t.base=="LIST" || t.base=="ARRAY") {
    const auto values=vocabulary(t.child[0],"",depth+1);
    if (values.empty()) return {};
    std::vector<J> out;
    for (unsigned shift=0;shift<6;++shift) {
      auto items=array();
      const auto size=t.base=="ARRAY"?t.size:1+(shift%4);
      for (unsigned i=0;i<size;++i) items.append(values[(shift+i*(shift==3?0:1))%values.size()]);
      out.push_back(wire_array(t.base=="ARRAY"?"array":"list",items));
    }
    return out;
  }
  if (t.base=="BOOLEAN") return {J(false),J(true)};
  if (t.base=="VARCHAR") {
    if (contains_any(slot,{"datepart","specifier","unit"}) || slot=="part")
      return {"day","month","year","hour","week","minute"};
    if (contains_any(slot,{"format","fmt"}))
      return {"%Y-%m-%d","%Y","%m","%d"};
    if (contains_any(slot,{"pattern","regex"}))
      return {"a","[ab]+","^a","[0-9]","b$","."};
    if (contains_any(slot,{"separator","delim","replacement","pad","chars","trim","split","character"}))
      return {"a",","," ","-","ab","_"};
    if (contains_any(slot,{"escape","quote"})) return {"\\","'",".","-","_"};
    if (contains_any(slot,{"path","filename"})) return {"alpha.txt","a/b.txt","/a/b","x/y/z"};
    return {"","alpha","abba","A b","éa","a,b,b","a a","123","A_2","11","  Bee  ","2024-02-29"};
  }
  if (t.base=="DATE" || t.base=="TIME" || t.base=="TIMESTAMP" || t.base=="INTERVAL") {
    static const std::map<std::string,Strings> values{
      {"DATE",{"2024-02-27","2024-02-28","2024-02-29","2024-03-01","2024-03-02"}},
      {"TIME",{"00:00:00","00:01:00","12:34:56","23:59:59","02:00:01.125"}},
      {"TIMESTAMP",{"2024-02-27 00:00:00","2024-02-28 01:00:00","2024-02-29 11:00:00.125","2024-03-01 01:00:00"}},
      {"INTERVAL",{"1 day","2 days","3 hours","-1 day","4 hours"}}
    };
    std::vector<J> out;
    for (const auto &v:values.at(t.base)) out.push_back(object({{lowercase(t.base),v}}));
    return out;
  }
  if (t.base=="BLOB") {
    std::vector<J> out;
    for (const auto *binary:{"","00","6162","ff00","616263","c3a9","00010203"})
      out.push_back(object({{"blob",binary}}));
    return out;
  }
  if (t.base=="DECIMAL")
    return {object({{"decimal","0.0"}}),object({{"decimal","1.25"}}),object({{"decimal","-1.25"}}),
        object({{"decimal","2.30"}}),object({{"decimal","7.75"}}),object({{"decimal","-0.50"}})};
  if (t.base=="DOUBLE" || t.base=="FLOAT") {
    if (contains_any(slot,{"quantile","probabil","percentile","fraction"})) return {0.0,0.125,0.25,0.5,0.75,1.0};
    return {0.0,1.0,-1.0,0.5,-0.5,2.25,-2.25,0.125,8.0,3.0};
  }
  if (number_like(t)) {
    if (contains_any(slot,{"radix","base"})) return {2,3,8,10,16};
    if (contains_any(slot,{"length","count","size","width","offset","index","position","digits","places","group","limit"}))
      return {0,1,2,3,4,7,12};
    if (t.base.starts_with('U')) return {0,1,2,3,5,8,13,16};
    return {0,1,-1,2,-2,3,5,-3,7,11,16,-8};
  }
  return {};
}

bool typed_form(const J &v,const Type &type,unsigned depth=0) {
  if (depth>4) return false;
  if (v.isNull()) return true;
  if (type.base=="LIST" || type.base=="ARRAY") {
    const auto tag=lowercase(type.base);
    return v.isObject() && v.isMember(tag) && v[tag].isArray() &&
        (type.base!="ARRAY" || type.size==v[tag].size()) &&
        std::ranges::all_of(v[tag],[&](const auto &item){return typed_form(item,type.child[0],depth+1);});
  }
  if (type.base=="VARCHAR") return v.isString();
  if (type.base=="BOOLEAN") return v.isBool();
  if (type.base=="DECIMAL") return v.isObject() && v.isMember("decimal");
  if (number_like(type)) return v.isNumeric() && !v.isBool();
  return v.isObject() && v.isMember(lowercase(type.base));
}

bool value_budget(const J &value,bool grows,bool series, unsigned depth=0) {
  if (!bounded(value,depth)) return false;
  if (value.isNumeric() && !value.isBool())
    return !grows || std::abs(value.asDouble())<=16;
  if (value.isObject()) {
    const auto tag=value.getMemberNames().front();
    const auto &items=value[tag];
    if (items.isArray())
      return std::ranges::all_of(items,[&](const auto &item){return value_budget(item,grows,series,depth+1);});
    if (grows && (tag=="decimal" || tag=="integer"))
      return std::abs(std::stod(items.asString()))<=16;
    // Limit temporal sequence expansion before the original can allocate it.
    if (series && (tag=="date" || tag=="timestamp")) {
      const auto prefix=items.asString().substr(0,10);
      return prefix>="2024-02-27" && prefix<="2024-03-02";
    }
    if (series && tag=="interval") {
      const auto unit=items.asString();
      return !unit.starts_with("0 ") && unit.find("second")==unit.npos && unit.find("minute")==unit.npos;
    }
  }
  return true;
}
unsigned pick(const std::string &key,unsigned index,unsigned size) {
  return std::stoul(sha(key+"\n"+std::to_string(index)).substr(0,8),nullptr,16)%size;
}

J with_series(const std::vector<J> &values,unsigned take,const std::string &key,unsigned i) {
  auto series=array();
  for (unsigned r=0;r<take;++r)
    series.append(values[(pick(key,i,values.size())+r*(1+i%3))%values.size()]);
  return wire_array("series",series);
}
}

std::string argument_key(const J &args) {
  return sha(dump(args,false));
}

std::vector<std::string> hold_reasons(const Profile &p) {
  std::vector<std::string> reasons;
  if (!callable_name(p.name)) reasons.emplace_back("non_identifier_sql_surface");
  if (p.types.empty() || p.types.size()>8) reasons.emplace_back("no_bounded_input_arity");
  if (p.catalog["stability"]!="CONSISTENT" || p.catalog["has_side_effects"]!=false)
    reasons.emplace_back("original_catalog_does_not_declare_consistency_and_no_side_effects");
  for (const auto &marker:p.source["effects"]["registration_markers"])
    if (marker=="volatile" || marker=="query_scoped" || marker=="session_context" || marker=="external_access")
      reasons.push_back("signed_factory_"+marker.asString());
  const auto c=context(p);
  if (contains_any(c,{"lambda","function name","name of the function","aggregate name","aggregate function to apply",
                     "sql expression","sql query","sql statement","name of an aggregate","collation name",
                     "macro","session setting","configuration setting","current time","current date",
                     "time zone","timezone",
                     "scratch directory","operating system","load an extension","reads a file","query with"}))
    reasons.emplace_back("source_documentation_indicates_dynamic_or_ambient_domain");
  if (contains_any(c,{"printf","format string","format specifier","formatting string","format specifiers"}) &&
      std::ranges::any_of(p.roles,[](auto &slot){return slot.isString() && contains_any(lowercase(slot.asString()),{"format","fmt"});})) {
    // Arbitrary formatting controls cannot be bounded by input byte length alone.
    reasons.emplace_back("format_program_requires_a_separately_reviewed_control_language");
  }
  if (!std::ranges::all_of(p.types,concrete)) reasons.emplace_back("unresolved_or_oversize_sql_type");
  return reasons;
}

bool cheap_domain(const Profile &p,const J &args) {
  if (!args.isArray() || args.size()!=p.types.size() || dump(args,false).size()>8192) return false;
  const auto c=context(p);
  const auto temporals=std::ranges::count_if(p.types,[](const Type &type){return type.base=="DATE" || type.base=="TIMESTAMP";});
  const bool series=contains_any(c,{"series","range of","sequence of","generate a list","list of timestamps","list of dates"}) ||
      (temporals>1 && std::ranges::any_of(p.types,[](const Type &type){return type.base=="INTERVAL";}));
  const bool grows=series || contains_any(c,{"repeat","padding","pads ","resize","length specified","constructs",
                                           "number of copies","given size","expand","repetitions"});
  unsigned aggregate=0;
  for (unsigned i=0;i<args.size();++i) {
    const auto &arg=args[i];
    if (!value_budget(arg,grows,series)) return false;
    const auto slot=role(p,i);
    if (arg.isString() && (contains_any(slot,{"format","fmt"}) ||
        (arg.asString().find('%')!=std::string::npos && c.find("format")!=std::string::npos))) {
      static const std::set<std::string> bounded_formats{"%Y-%m-%d","%Y","%m","%d","%H:%M:%S"};
      if (!bounded_formats.contains(arg.asString())) return false;
    }
    if (p.kind=="aggregate" && arg.isObject() && arg.isMember("series")) {
      const auto &elements=arg["series"];
      if (aggregate && aggregate!=elements.size()) return false;
      aggregate=elements.size();
      if (!std::ranges::all_of(elements,[&](const auto &x){return typed_form(x,p.types[i]);})) return false;
    } else if (!typed_form(arg,p.types[i])) return false;
  }
  return p.kind!="aggregate" || aggregate>0;
}

J grid(const Profile &p,const std::string &seed,unsigned limit,const std::vector<Seed> &donors,
       const std::set<std::string> &reserved,std::set<std::string> &reserved_skips) {
  auto rows=array();
  std::set<std::string> seen;
  const auto insert=[&](const J &args,const J &origin) {
    if (rows.size()>=limit || !cheap_domain(p,args)) return;
    const auto key=argument_key(args);
    if (!seen.insert(key).second) return;
    if (reserved.contains(key)) { reserved_skips.insert(key); return; }
    rows.append(object({{"id",key.substr(0,28)},{"arguments",args},{"origin",origin}}));
  };
  unsigned signed_added=0;
  for (const auto &donor:donors) {
    if (signed_added>=8 || !donor.upstream) continue;
    const auto before=rows.size();
    insert(donor.arguments,donor.origin);
    signed_added+=rows.size()>before;
  }
  std::vector<std::vector<J>> inputs;
  for (unsigned i=0;i<p.types.size();++i)
    inputs.push_back(vocabulary(p.types[i],role(p,i)));
  if (std::ranges::any_of(inputs,[](const auto &grid){return grid.empty();})) return rows;
  for (const auto &donor:donors) {
    if (!donor.upstream) insert(donor.arguments,donor.origin);
    for (unsigned i=0;i<p.types.size() && donor.arguments.size()==p.types.size() && rows.size()<limit/2;++i) {
      auto changed=donor.arguments;
      const auto &column=inputs[i];
      for (unsigned k=0;k<std::min<std::size_t>(3,column.size());++k) {
        changed[i]=column[(pick(seed+p.id,i,column.size())+k)%column.size()];
        insert(changed,object({{"kind","one_position_variation_of_public_source_input"},
            {"source",donor.origin},{"position",i}}));
      }
    }
  }
  for (unsigned i=0;i<limit*5 && rows.size()<limit;++i) {
    auto args=array();
    for (unsigned a=0;a<inputs.size();++a) {
      const auto &choices=inputs[a];
      const auto key=seed+p.id+std::to_string(a);
      const auto slot=role(p,a);
      if (p.kind=="aggregate" && (a==0 || !contains_any(slot,{"quantile","percentile","separator","limit","percentage","buckets","order","accuracy"}))) {
        args.append(with_series(choices,1+i%6,key,i));
      } else {
        args.append(choices[pick(key,i,choices.size())]);
      }
    }
    insert(args,object({{"kind","seeded_crossed_type_grid"}}));
    if (p.kind=="scalar" && i%7==0) {
      args[static_cast<unsigned>(i%inputs.size())]=J();
      insert(args,object({{"kind","one_position_null_control"}}));
    }
  }
  return rows;
}

std::optional<J> independent_value(const Profile &p,const J &args,std::string &law) {
  const auto description=lowercase(dump(p.descriptions,false));
  if (args.size()==1 && args[0].isNumeric() && !args[0].isBool() &&
      contains_any(description,{"absolute value of","absolute value for"})) {
    law="absolute_value_by_sign_within_small_typed_domain";
    if (args[0].type()==Json::realValue) return J(std::abs(args[0].asDouble()));
    return J(Json::Int64(std::abs(args[0].asInt64())));
  }
  if (args.size()==2 && args[0].isObject() && args[0].isMember("list") && !args[1].isNull() &&
      contains_any(description,{"list contains the element","list contains the value","element is in the list"})) {
    const auto &values=args[0]["list"];
    const auto list_type=natural_type(args[0]),element_type=natural_type(args[1]);
    if (!list_type || !element_type || list_type->child[0]!=*element_type ||
        (!args[1].isNumeric() && !args[1].isString() && !args[1].isBool())) return {};
    law="list_membership_by_exact_typed_element_equality";
    return J(std::ranges::any_of(values,[&](const auto &item){
      return item.isNumeric()?item.asDouble()==args[1].asDouble():item==args[1];
    }));
  }
  if (args.size()==1 && args[0].isObject() && args[0].isMember("series")) {
    const auto &values=args[0]["series"];
    const bool minimum=contains_any(description,{"minimum value","smallest value"});
    const bool maximum=contains_any(description,{"maximum value","largest value"});
    if (minimum==maximum || values.empty() ||
        !std::ranges::all_of(values,[](const auto &item){return item.isNumeric() && !item.isBool();})) return {};
    J result=values[0];
    for (const auto &item:values)
      if (minimum?item.asDouble()<result.asDouble():item.asDouble()>result.asDouble()) result=item;
    law=minimum?"ordered_numeric_minimum":"ordered_numeric_maximum";
    return result;
  }
  return {};
}
}
