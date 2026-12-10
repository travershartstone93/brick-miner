#include "relational_reference.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <numeric>

namespace v5 {
namespace {
J reference(const char *rule,const J &value) {
  return object({{"rule",rule},{"value",value}});
}

bool small_number(const J &value) {
  return value.isNumeric() && std::isfinite(value.asDouble()) && std::abs(value.asDouble())<=32768;
}

bool ascii(const J &value) {
  if (!value.isString()) return false;
  const auto text=value.asString();
  return text.size()<=4096 && std::ranges::all_of(text,[](unsigned char c) {return c>0 && c<128;});
}

std::optional<std::string> civil_key(const J &value,const std::string &type) {
  if (!value.isObject() || value.size()!=1 || !value[type].isString()) return {};
  auto key=value[type].asString();
  if (type=="timestamptz") {
    if (!key.ends_with("+00")) return {};
    key.resize(key.size()-3);
  }
  const auto integral=type=="date" ? 10u : type=="time" ? 8u : 19u;
  if (key.size()<integral || key.size()>integral+7) return {};
  for (std::size_t i=0;i<key.size();++i) {
    const bool date=type!="time" && i<10;
    const auto expected=date ? (i==4 || i==7 ? '-' : '0') :
        i==10 && type!="time" ? ' ' : i==integral ? '.' :
        i==integral-6 || i==integral-3 ? ':' : '0';
    if (expected=='0' ? key[i]<'0' || key[i]>'9' : key[i]!=expected) return {};
  }
  if (type=="date") return key.size()==10 ? std::optional(key) : std::nullopt;
  if (key.size()==integral) key+='.';
  if (key.size()==integral+1 && value[type].asString().ends_with(".")) return {};
  key.resize(integral+7,'0');
  return key;
}

std::optional<std::string> blob(const J &value) {
  if (!value.isObject() || value.size()!=1 || !value["blob"].isString()) return {};
  const auto hex=value["blob"].asString();
  if (hex.size()>8192 || hex.size()%2 || !std::ranges::all_of(hex,[](char c) {
      return (c>='0' && c<='9') || (c>='a' && c<='f');
  })) return {};
  return hex;
}

std::optional<int> compare_keys(const J &left,const J &right,const std::string &type) {
  if (type=="bytea") {
    const auto a=blob(left), b=blob(right);
    if (a && b) return a->compare(*b);
  }
  if (type=="text" && ascii(left) && ascii(right)) return left.asString().compare(right.asString());
  if (type=="date" || type=="time" || type=="timestamp" || type=="timestamptz") {
    const auto a=civil_key(left,type), b=civil_key(right,type);
    if (a && b) return a->compare(*b);
  }
  if ((type=="int2" || type=="int4" || type=="int8" || type=="float4" || type=="float8") &&
      small_number(left) && small_number(right))
    return static_cast<int>(left.asDouble()>right.asDouble())-static_cast<int>(left.asDouble()<right.asDouble());
  return {};
}

J ordered_result(std::string_view meaning,int order,const J &left,const J &right,const J &result) {
  if (result=="bool") {
    if (meaning=="equal") return order==0;
    if (meaning=="not equal") return order!=0;
    if (meaning=="less than") return order<0;
    if (meaning=="less than or equal") return order<=0;
    if (meaning=="greater than") return order>0;
    if (meaning=="greater than or equal") return order>=0;
  }
  if (meaning=="less-equal-greater" && result=="int4") return (order>0)-(order<0);
  if (meaning=="larger of two") return order>=0 ? left : right;
  if (meaning=="smaller of two") return order<=0 ? left : right;
  return {};
}

struct Point { double x,y; };
struct Bounds { Point low,high; };
struct Circle { Point center; double radius; };

std::optional<Point> point_components(const J &tuple) {
  if (!tuple.isArray() || tuple.size()!=2 || !small_number(tuple[0u]) || !small_number(tuple[1u])) return {};
  const auto x=tuple[0u].asDouble(), y=tuple[1u].asDouble();
  if (std::abs(x)>256 || std::abs(y)>256 || std::trunc(16*x)!=16*x || std::trunc(16*y)!=16*y) return {};
  return Point{x,y};
}

std::optional<Circle> circle(const J &value) {
  if (!value.isObject() || value.size()!=1) return {};
  const auto &tuple=value["circle"];
  if (!tuple.isArray() || tuple.size()!=2 || !small_number(tuple[1u])) return {};
  const auto center=point_components(tuple[0u]);
  const auto radius=tuple[1u].asDouble();
  if (!center || radius<0 || radius>256 || std::trunc(16*radius)!=16*radius) return {};
  return Circle{*center,radius};
}

std::optional<Bounds> bounds(const J &value,const J &type) {
  if (!value.isObject() || value.size()!=1) return {};
  if (type=="point") {
    const auto p=point_components(value["point"]);
    if (p) return Bounds{*p,*p};
  }
  if (type=="circle") {
    const auto c=circle(value);
    if (c)
      return Bounds{{c->center.x-c->radius,c->center.y-c->radius},
                    {c->center.x+c->radius,c->center.y+c->radius}};
  }
  if (type=="box") {
    const auto &p=value["box"];
    if (!p.isArray() || p.size()!=2) return {};
    const auto first=point_components(p[0u]), second=point_components(p[1u]);
    if (first && second)
      return Bounds{{std::min(first->x,second->x),std::min(first->y,second->y)},
                    {std::max(first->x,second->x),std::max(first->y,second->y)}};
  }
  return {};
}

bool contains(const Bounds &outer,const Bounds &inner) {
  return outer.low.x<=inner.low.x && outer.low.y<=inner.low.y &&
         outer.high.x>=inner.high.x && outer.high.y>=inner.high.y;
}

double distance_squared(const Point &a,const Point &b) {
  const auto dx=a.x-b.x,dy=a.y-b.y;
  return dx*dx+dy*dy;
}

std::optional<std::pair<Point,Point>> endpoints(const J &value) {
  if (!value.isObject() || value.size()!=1) return {};
  const auto &segment=value["lseg"];
  if (!segment.isArray() || segment.size()!=2) return {};
  const auto a=point_components(segment[0u]), b=point_components(segment[1u]);
  if (!a || !b) return {};
  return std::pair{*a,*b};
}

J segment_reference(std::string_view meaning,const J &types,const J &result,const J &args) {
  const auto a=endpoints(args[0u]);
  if (!a) return {};
  const auto &p=a->first, &q=a->second;
  if (args.size()==1) {
    if (meaning=="distance between endpoints" && result=="float8")
      return reference("bounded_segment_length",std::sqrt(distance_squared(p,q)));
    if (meaning=="horizontal" && result=="bool") return reference("bounded_axis_alignment",p.y==q.y);
    if (meaning=="vertical" && result=="bool") return reference("bounded_axis_alignment",p.x==q.x);
    return {};
  }
  if (types[1u]!="lseg" || result!="bool") return {};
  const auto b=endpoints(args[1u]);
  if (!b) return {};
  const auto &r=b->first, &s=b->second;
  if (meaning=="equal" || meaning=="not equal") {
    const bool equal=(distance_squared(p,r)==0 && distance_squared(q,s)==0) ||
                     (distance_squared(p,s)==0 && distance_squared(q,r)==0);
    return reference("unordered_segment_endpoints",meaning=="equal" ? equal : !equal);
  }
  if (meaning.ends_with(" by length")) {
    const auto m=distance_squared(p,q),n=distance_squared(r,s);
    const auto value=ordered_result(meaning.substr(0,meaning.size()-10),(m>n)-(m<n),{}, {},result);
    if (!value.isNull()) return reference("bounded_segment_length_order",value);
  }
  if ((meaning=="parallel" || meaning=="perpendicular") && distance_squared(p,q)>0 && distance_squared(r,s)>0) {
    const auto ux=q.x-p.x,uy=q.y-p.y,vx=s.x-r.x,vy=s.y-r.y;
    return reference("nondegenerate_segment_orientation",meaning=="parallel" ? ux*vy==uy*vx : ux*vx+uy*vy==0);
  }
  return {};
}

J spatial_reference(std::string_view meaning,const J &types,const J &result,const J &args) {
  const auto a=bounds(args[0u],types[0u]);
  if (!a) return {};
  if (args.size()==1) {
    const auto width=a->high.x-a->low.x, height=a->high.y-a->low.y;
    if (result=="float8" && meaning=="box width") return reference("bounded_planar_extent",width);
    if (result=="float8" && meaning=="box height") return reference("bounded_planar_extent",height);
    if (result=="float8" && meaning=="box area") return reference("bounded_planar_extent",width*height);
    if (result=="point" && meaning=="center of")
      return reference("bounded_planar_midpoint",object({{"point",array({
          std::midpoint(a->low.x,a->high.x),std::midpoint(a->low.y,a->high.y)})}}));
    if (types[0u]=="circle" && result=="float8") {
      const auto c=circle(args[0u]);
      if (meaning=="radius of circle") return reference("bounded_circle_measure",c->radius);
      if (meaning=="diameter of circle") return reference("bounded_circle_measure",2*c->radius);
      if (meaning=="area of circle") return reference("bounded_circle_measure",std::numbers::pi*c->radius*c->radius);
    }
    return {};
  }
  const auto b=bounds(args[1u],types[1u]);
  if (!b || result!="bool") return {};
  if (meaning=="vertically aligned" && types[0u]=="point" && types[1u]=="point")
    return reference("bounded_axis_alignment",a->low.x==b->low.x);
  if (meaning=="horizontally aligned" && types[0u]=="point" && types[1u]=="point")
    return reference("bounded_axis_alignment",a->low.y==b->low.y);
  if (meaning=="is left of") return reference("bounded_planar_extent",a->high.x<b->low.x);
  if (meaning=="is right of") return reference("bounded_planar_extent",a->low.x>b->high.x);
  if (meaning=="is above") return reference("bounded_planar_extent",a->low.y>b->high.y);
  if (meaning=="is below") return reference("bounded_planar_extent",a->high.y<b->low.y);
  if (meaning=="is above (allows touching)") return reference("bounded_planar_extent",a->low.y>=b->high.y);
  if (meaning=="is below (allows touching)") return reference("bounded_planar_extent",a->high.y<=b->low.y);
  if (meaning=="overlaps or is left of") return reference("bounded_planar_extent",a->high.x<=b->high.x);
  if (meaning=="overlaps or is right of") return reference("bounded_planar_extent",a->low.x>=b->low.x);
  if (meaning=="overlaps or is above") return reference("bounded_planar_extent",a->low.y>=b->low.y);
  if (meaning=="overlaps or is below") return reference("bounded_planar_extent",a->high.y<=b->high.y);
  if (types[0u]=="circle" || types[1u]=="circle") {
    const auto lhs=circle(args[0u]), rhs=circle(args[1u]);
    if (lhs && rhs && meaning.ends_with(" by area")) {
      const auto order=(lhs->radius>rhs->radius)-(lhs->radius<rhs->radius);
      const auto value=ordered_result(meaning.substr(0,meaning.size()-8),order,{}, {},result);
      if (!value.isNull()) return reference("bounded_circle_area_order",value);
    }
    if (lhs && rhs && meaning=="same as")
      return reference("bounded_circle_identity",distance_squared(lhs->center,rhs->center)==0 && lhs->radius==rhs->radius);
    const auto encloses=[](const Circle &outer,const Circle &inner) {
      const auto margin=outer.radius-inner.radius;
      return margin>=0 && distance_squared(outer.center,inner.center)<=margin*margin;
    };
    if (meaning=="contains" && lhs && (rhs || types[1u]=="point"))
      return reference("bounded_circle_containment",encloses(*lhs,rhs.value_or(Circle{b->low,0})));
    if (meaning=="is contained by" && rhs && (lhs || types[0u]=="point"))
      return reference("bounded_circle_containment",encloses(*rhs,lhs.value_or(Circle{a->low,0})));
    return {};
  }
  if (meaning=="contains") return reference("bounded_planar_containment",contains(*a,*b));
  if (meaning=="point inside box" || meaning=="is contained by")
    return reference("bounded_planar_containment",contains(*b,*a));
  if (meaning=="same as" || (meaning=="not equal" && types[0u]=="point" && types[1u]=="point")) {
    const bool same=contains(*a,*b) && contains(*b,*a);
    return reference("bounded_planar_identity",meaning=="not equal" ? !same : same);
  }
  if (types[0u]=="box" && types[1u]=="box" && meaning.ends_with(" by area")) {
    const auto area=[](const Bounds &v) {return (v.high.x-v.low.x)*(v.high.y-v.low.y);};
    const int order=(area(*a)>area(*b))-(area(*a)<area(*b));
    const auto value=ordered_result(meaning.substr(0,meaning.size()-8),order,{}, {},result);
    if (!value.isNull()) return reference("bounded_planar_area_order",value);
  }
  return {};
}

J interval_reference(std::string_view meaning,const J &result,const J &args) {
  static constexpr auto day=86400000000LL;
  static constexpr auto span=2000*day;
  for (const auto &arg : args) {
    if (!arg.isObject() || arg.size()!=1 || !arg["interval"].isObject() || arg["interval"].size()!=3) return {};
    const auto &parts=arg["interval"];
    if (!parts["months"].isInt() || !parts["days"].isInt() || !parts["microseconds"].isInt64() ||
        std::abs(static_cast<double>(parts["months"].asInt()))>240 ||
        std::abs(static_cast<double>(parts["days"].asInt()))>480 ||
        std::abs(static_cast<double>(parts["microseconds"].asInt64()))>span) return {};
  }
  const auto &a=args[0u]["interval"];
  if ((args.size()==1 && meaning=="negate" && result=="interval") ||
      (args.size()==2 && (meaning=="add" || meaning=="subtract") && result=="interval")) {
    auto value=object();
    for (const auto *component : {"months","days","microseconds"}) {
      const auto left=a[component].asInt64();
      const auto right=args.size()==1 ? 0 : args[1u]["interval"][component].asInt64();
      value[component]=args.size()==1 ? -left : meaning=="add" ? left+right : left-right;
    }
    return reference("bounded_interval_component_arithmetic",object({{"interval",value}}));
  }
  if (args.size()==2) {
    const auto &b=args[1u]["interval"];
    if (a["months"].asInt()!=0 || b["months"].asInt()!=0) return {};
    const auto duration=[](const J &v) {return v["days"].asInt64()*day+v["microseconds"].asInt64();};
    const auto x=duration(a),y=duration(b);
    const bool selection=meaning=="larger of two" || meaning=="smaller of two";
    if (selection && result!="interval") return {};
    if (selection && x==y && a!=b) return {};
    const auto value=ordered_result(meaning,(x>y)-(x<y),args[0u],args[1u],result);
    if (!value.isNull()) return reference("bounded_month_free_interval_order",value);
  }
  return {};
}

J byte_reference(std::string_view meaning,const J &types,const J &result,const J &args) {
  const auto hex=blob(args[0u]);
  if (!hex) return {};
  if (args.size()==1 && meaning=="octet length" && result=="int4")
    return reference("octet_cardinality",static_cast<Json::UInt64>(hex->size()/2));
  if (args.size()==2 && types[1u]=="bytea" && result=="bytea") {
    const auto other=blob(args[1u]);
    if (!other) return {};
    if (meaning=="concatenate")
      return reference("octet_sequence_concatenation",object({{"blob",*hex+*other}}));
    const bool trim_both=meaning=="trim selected bytes from both ends of string";
    if (trim_both || meaning=="trim selected bytes from right end of string") {
      std::set<std::string> set;
      for (std::size_t i=0;i<other->size();i+=2) set.insert(other->substr(i,2));
      std::size_t begin=0,end=hex->size();
      while (trim_both && begin<end && set.contains(hex->substr(begin,2))) begin+=2;
      while (begin<end && set.contains(hex->substr(end-2,2))) end-=2;
      return reference("bounded_octet_set_trimming",object({{"blob",hex->substr(begin,end-begin)}}));
    }
  }
  if (args.size()<2 || !args[1u].isInt64() || args[1u].asInt64()<0) return {};
  const auto index=args[1u].asUInt64();
  if (meaning=="get bit" || meaning=="set bit") {
    if (index/8>=hex->size()/2) return {};
    const auto offset=index/8*2+(index%8<4);
    const auto digit=(*hex)[offset];
    const auto nybble=digit<='9' ? digit-'0' : digit-'a'+10;
    if (meaning=="get bit" && result=="int4" && args.size()==2)
      return reference("bounded_packed_byte_bit_order",(nybble>>(index%4))&1);
    if (meaning=="set bit" && result=="bytea" && args.size()==3 && args[2u].isInt() &&
        (args[2u].asInt()==0 || args[2u].asInt()==1)) {
      auto changed=*hex;
      const auto mask=1<<(index%4);
      changed[offset]="0123456789abcdef"[args[2u].asInt()==1 ? (nybble|mask) : (nybble&~mask)];
      return reference("bounded_packed_byte_bit_replacement",object({{"blob",changed}}));
    }
  }
  if (meaning=="set byte" && args.size()==3 && result=="bytea" &&
      index<hex->size()/2 && args[2u].isInt() && args[2u].asInt()>=0 && args[2u].asInt()<256) {
    auto updated=*hex;
    const auto value=args[2u].asInt();
    updated[2*index]="0123456789abcdef"[value/16];
    updated[2*index+1]="0123456789abcdef"[value%16];
    return reference("bounded_octet_replacement",object({{"blob",updated}}));
  }
  return {};
}

std::string compact_civil_time(std::string time) {
  if (time.find('.')!=time.npos) {
    while (time.ends_with('0')) time.pop_back();
    if (time.ends_with('.')) time.pop_back();
  }
  return time;
}

J civil_projection(std::string_view meaning,const J &types,const J &result,const J &args) {
  if (args.size()==1 && types[0u]=="date" && result=="timestamp" && meaning=="convert date to timestamp") {
    const auto date=civil_key(args[0u],"date");
    if (date) return reference("finite_iso_civil_projection",object({{"timestamp",*date+" 00:00:00"}}));
  }
  if (args.size()==1 && types[0u]=="timestamp") {
    const auto time=civil_key(args[0u],"timestamp");
    if (!time) return {};
    if (meaning=="convert timestamp to date" && result=="date")
      return reference("finite_iso_civil_projection",object({{"date",time->substr(0,10)}}));
    if (meaning=="convert timestamp to time" && result=="time")
      return reference("finite_iso_civil_projection",object({{"time",compact_civil_time(time->substr(11))}}));
  }
  if (args.size()==2 && types[0u]=="date" && types[1u]=="time" && result=="timestamp" &&
      meaning=="convert date and time to timestamp") {
    const auto date=civil_key(args[0u],"date"), time=civil_key(args[1u],"time");
    if (date && time && !time->starts_with("24:"))
      return reference("finite_iso_civil_composition",object({{"timestamp",*date+" "+compact_civil_time(*time)}}));
  }
  return {};
}
}

J postgres_reference_value(const J &types,const J &result,std::string_view meaning,const J &args) {
  if (!args.isArray() || args.size()!=types.size() || args.empty()) return {};
  if (args.size()<=2 && (types[0u]=="point" || types[0u]=="box" || types[0u]=="circle"))
    return spatial_reference(meaning,types,result,args);
  if (args.size()<=2 && types[0u]=="lseg") return segment_reference(meaning,types,result,args);
  if (args.size()<=2 && std::ranges::all_of(types,[](const J &t) {return t=="interval";}))
    return interval_reference(meaning,result,args);
  if (args.size()==2 && types[0u]==types[1u]) {
    const auto order=compare_keys(args[0u],args[1u],types[0u].asString());
    const bool selection=meaning=="larger of two" || meaning=="smaller of two";
    if (order && (!selection || result==types[0u])) {
      const auto value=ordered_result(meaning,*order,args[0u],args[1u],result);
      if (!value.isNull()) return reference("bounded_typed_order",value);
    }
  }
  if (args.size()==1 && types[0u]=="bytea") {
    const auto hex=blob(args[0u]);
    if (!hex) return {};
    if (meaning=="reverse bytea" && result=="bytea") {
      std::string rev;
      for (std::size_t i=hex->size();i>0;i-=2) rev.append(*hex,i-2,2);
      return reference("byte_sequence_reversal",object({{"blob",rev}}));
    }
    if (meaning=="number of set bits" && result=="int8") {
      int total=0;
      for (const char ch : *hex)
        total+=std::popcount(static_cast<unsigned>(ch<='9' ? ch-'0' : ch-'a'+10));
      return reference("byte_sequence_population_count",total);
    }
  }
  if (args.size()==1 && types[0u]==result && small_number(args[0u])) {
    const auto x=args[0u].asDouble();
    if (meaning=="nearest integer >= value") return reference("finite_scalar_rounding",std::ceil(x));
    if (meaning=="nearest integer <= value") return reference("finite_scalar_rounding",std::floor(x));
    if (meaning=="truncate to integer") return reference("finite_scalar_rounding",std::trunc(x));
    if (meaning=="sign of value") return reference("finite_scalar_sign",(x>0)-(x<0));
    if (meaning=="absolute value") return reference("finite_scalar_magnitude",std::abs(x));
    if (meaning=="negate") return reference("finite_scalar_negation",-x);
    if (meaning=="increment") return reference("finite_scalar_unit_step",x+1);
    if (meaning=="decrement") return reference("finite_scalar_unit_step",x-1);
  }
  if (args.size()==2 && types[0u]==result && types[1u]==result && (result=="float4" || result=="float8") &&
      small_number(args[0u]) && small_number(args[1u])) {
    const auto a=args[0u].asDouble(),b=args[1u].asDouble();
    const auto x=result=="float4" ? static_cast<double>(static_cast<float>(a)) : a;
    const auto y=result=="float4" ? static_cast<double>(static_cast<float>(b)) : b;
    std::optional<double> value;
    if (meaning=="add") value=x+y;
    if (meaning=="subtract") value=x-y;
    if (meaning=="multiply") value=x*y;
    if (meaning=="divide" && y!=0) value=x/y;
    if (value) return reference("finite_binary_arithmetic",result=="float4" ?
        static_cast<double>(static_cast<float>(*value)) : *value);
  }
  if (types[0u]=="bytea") return byte_reference(meaning,types,result,args);
  return civil_projection(meaning,types,result,args);
}

namespace {
J duckdb_scalar_reference(const J &types,const J &result,std::string_view meaning,const J &args) {
  if (args.size()==1 && types[0u]=="VARCHAR" && result=="BIGINT" && meaning=="Number of bytes in `string`." &&
      args[0u].isString())
    return reference("utf8_byte_count",static_cast<Json::UInt64>(args[0u].asString().size()));
  if (args.size()==2 && types[0u]=="VARCHAR" && types[1u]=="VARCHAR" && result=="BOOLEAN" &&
      args[0u].isString() && args[1u].isString()) {
    const auto text=args[0u].asString(),query=args[1u].asString();
    if (meaning=="Returns `true` if `string` starts with `search_string`.")
      return reference("literal_text_affix",text.starts_with(query));
    if (meaning=="Returns `true` if `string` ends with `search_string`.")
      return reference("literal_text_affix",text.ends_with(query));
  }
  if (args.size()>=1 && args.size()<=2 && types[0u]=="VARCHAR" && result=="VARCHAR" && ascii(args[0u]) &&
      (args.size()==1 || (types[1u]=="VARCHAR" && ascii(args[1u])))) {
    const auto text=args[0u].asString(), chars=args.size()==1 ? " " : args[1u].asString();
    const bool left=meaning.starts_with("Removes any occurrences of any of the `characters` from the left side");
    const bool right=meaning.starts_with("Removes any occurrences of any of the `characters` from the right side");
    const bool both=meaning.starts_with("Removes any occurrences of any of the `characters` from either side");
    if (left || right || both) {
      const auto begin=left || both ? text.find_first_not_of(chars) : 0;
      const auto end=right || both ? text.find_last_not_of(chars) : text.size()-1;
      const auto output=begin==text.npos || end==text.npos ? std::string{} : text.substr(begin,end-begin+1);
      return reference("ascii_character_set_trimming",output);
    }
  }
  if (args.size()==2 && result=="BOOLEAN" && types[0u]==types[1u] &&
      types[0u].asString().ends_with("[]") && args[0u].isObject() && args[1u].isObject()) {
    const auto &a=args[0u]["list"], &b=args[1u]["list"];
    if (!a.isArray() || !b.isArray() || a.size()>16 || b.size()>16) return {};
    const auto matches=[&](const J &v) {return !v.isNull() && std::ranges::find(a,v)!=a.end();};
    if (meaning=="Returns true if the lists have any element in common. NULLs are ignored.")
      return reference("bounded_set_intersection",std::ranges::any_of(b,matches));
    if (meaning=="Returns true if all elements of list2 are in list1. NULLs are ignored.")
      return reference("bounded_set_containment",std::ranges::all_of(b,[&](const J &v) {return v.isNull() || matches(v);}));
  }
  return {};
}

J duckdb_exact_statistics(std::string_view meaning,const J &result,const J &args) {
  if ((args.size()!=1 && args.size()!=2) || result!="DOUBLE") return {};
  std::vector<Json::Int64> a,b;
  for (const auto &arg : args) {
    if (!arg.isObject() || arg.size()!=1 || !arg["series"].isArray() || arg["series"].empty() ||
        arg["series"].size()>16) return {};
    auto &values=a.empty() ? a : b;
    for (const auto &value : arg["series"]) {
      if (!small_number(value) || std::trunc(value.asDouble())!=value.asDouble()) return {};
      values.push_back(static_cast<Json::Int64>(value.asDouble()));
    }
  }
  const auto n=static_cast<Json::Int64>(a.size());
  if (args.size()==2 && a.size()!=b.size()) return {};
  const auto sum=[](const auto &values) {return std::accumulate(values.begin(),values.end(),Json::Int64{0});};
  const auto dot=[](const auto &x,const auto &y) {return std::inner_product(x.begin(),x.end(),y.begin(),Json::Int64{0});};
  Json::Int64 numerator=0,denominator=0;
  bool square_root=false;
  const char *group=nullptr;
  if (args.size()==1) {
    if (meaning=="Calculates the average value for all tuples in x.") {
      numerator=sum(a);
      denominator=n;
      group="statistics.mean";
    }
    const bool population=meaning=="Returns the population variance." ||
        meaning=="Returns the population standard deviation.";
    const bool sample=meaning=="Returns the sample variance of all input values." ||
        meaning=="Returns the sample standard deviation";
    if (population || sample) {
      numerator=n*dot(a,a)-sum(a)*sum(a);
      denominator=n*(sample ? n-1 : n);
      square_root=meaning.find("standard deviation")!=meaning.npos;
      group=sample ? (square_root ? "statistics.sample_standard_deviation" : "statistics.sample_variance") :
                     (square_root ? "statistics.population_standard_deviation" : "statistics.population_variance");
    }
  } else {
    const bool population=meaning=="Returns the population covariance of input values.";
    const bool sample=meaning=="Returns the sample covariance for non-NULL pairs in a group.";
    if (population || sample) {
      numerator=n*dot(a,b)-sum(a)*sum(b);
      denominator=n*(sample ? n-1 : n);
      group=sample ? "statistics.sample_covariance" : "statistics.population_covariance";
    }
  }
  if (!group || denominator==0) return {};
  const auto divisor=std::gcd(numerator,denominator);
  const auto reduced=static_cast<std::uint64_t>(denominator/divisor);
  if (!std::has_single_bit(reduced)) return {};
  auto value=static_cast<double>(numerator/divisor)/static_cast<double>(reduced);
  if (square_root) {
    const auto root=std::sqrt(value);
    if (root*root!=value) return {};
    value=root;
  }
  auto proof=reference("exact_small_integer_series_moments",value);
  proof["semantic_group"]=group;
  return proof;
}
}

J duckdb_reference_value(const J &types,const J &result,std::string_view kind,
                        std::string_view meaning,const J &args) {
  if (!args.isArray() || !types.isArray() || args.size()!=types.size() || args.empty()) return {};
  if (kind=="scalar") return duckdb_scalar_reference(types,result,meaning,args);
  if (kind!="aggregate") return {};
  const auto moments=duckdb_exact_statistics(meaning,result,args);
  if (!moments.isNull()) return moments;
  if (args.size()!=1 || !args[0u].isObject() || args[0u].size()!=1) return {};
  const auto &series=args[0u]["series"];
  if (!series.isArray() || series.empty() || series.size()>16) return {};
  if (types[0u]=="BOOLEAN" && result=="BOOLEAN") {
    const bool every=meaning=="Returns TRUE if every input value is TRUE, otherwise FALSE.";
    const bool any=meaning=="Returns TRUE if any input value is TRUE, otherwise FALSE.";
    if (!every && !any) return {};
    if (!std::ranges::all_of(series,[](const J &v) {return v.isBool();})) return {};
    const auto truth=[](const J &v) {return v.asBool();};
    return reference("boolean_series_reduction",every ? std::ranges::all_of(series,truth) :
                                                        std::ranges::any_of(series,truth));
  }
  if (types[0u]=="BOOLEAN" && result=="HUGEINT" &&
      meaning=="Counts the total number of TRUE values for a boolean column" &&
      std::ranges::all_of(series,[](const J &v) {return v.isBool();}))
    return reference("boolean_series_true_count",static_cast<Json::Int64>(std::ranges::count_if(
        series,[](const J &v) {return v.asBool();})));
  if (types[0u]!=result || (result!="TINYINT" && result!="SMALLINT" && result!="INTEGER" &&
                            result!="BIGINT" && result!="HUGEINT")) return {};
  const bool all_bits=meaning=="Returns the bitwise AND of all bits in a given expression.";
  const bool any_bits=meaning=="Returns the bitwise OR of all bits in a given expression.";
  const bool odd_bits=meaning=="Returns the bitwise XOR of all bits in a given expression.";
  if ((!all_bits && !any_bits && !odd_bits) ||
      !std::ranges::all_of(series,[](const J &v) {return v.isInt64() && v.asInt64()>=0 && v.asInt64()<=127;})) return {};
  auto accumulator=series[0u].asInt64();
  for (Json::ArrayIndex i=1;i<series.size();++i) {
    const auto value=series[i].asInt64();
    if (all_bits) accumulator&=value;
    else if (any_bits) accumulator|=value;
    else accumulator^=value;
  }
  return reference("nonnegative_integer_series_bitwise_reduction",accumulator);
}

bool same_reference_value(const J &expected,const J &observed) {
  if (expected.isNumeric() && observed.isNumeric())
    return std::abs(expected.asDouble())<=9007199254740991.0 &&
           std::abs(observed.asDouble())<=9007199254740991.0 &&
           expected.asDouble()==observed.asDouble();
  if (expected.isArray() && observed.isArray() && expected.size()==observed.size()) {
    for (Json::ArrayIndex i=0;i<expected.size();++i)
      if (!same_reference_value(expected[i],observed[i])) return false;
    return true;
  }
  if (expected.isObject() && observed.isObject() && expected.getMemberNames()==observed.getMemberNames()) {
    for (const auto &key : expected.getMemberNames())
      if (!same_reference_value(expected[key],observed[key])) return false;
    return true;
  }
  return expected==observed;
}

std::string relational_documented_family(const J &candidate) {
  if (candidate["family"]!="duckdb") return {};
  const auto &types=candidate["source_claim"]["signature"]["arguments"];
  const auto result=candidate["source_claim"]["signature"]["result"]["type"].asString();
  const auto meaning=candidate["description"].asString();
  if (types.size()==1 && (result=="integer" || result=="INTEGER") &&
      (types[0u]["type"]=="varchar" || types[0u]["type"]=="VARCHAR") &&
      (meaning=="Returns an integer that represents the Unicode code point of the first character of the `string`." ||
       meaning=="Returns an `INTEGER` representing the `unicode` codepoint of the first character in the `string`."))
    return "unicode_first_code_point";
  if ((result=="BOOLEAN" || result=="boolean") && types.size()==2) {
    const auto text=[](const J &arg) {return arg["type"]=="VARCHAR" || arg["type"]=="varchar";};
    if (text(types[0u]) && text(types[1u]) &&
        (meaning=="Returns `true` if `string` starts with `search_string`." ||
         meaning=="Returns `true` if `string` begins with `search_string`."))
      return "literal_text_prefix";
    const auto shape=types[0u]["type"].asString(), element=types[1u]["type"].asString();
    if (shape.ends_with("[]") && shape.substr(0,shape.size()-2)==element &&
        meaning=="Returns true if the list contains the element.") return "list_element_membership";
    if (shape.ends_with("[]") && shape==element) {
      if (meaning=="Returns true if the lists have any element in common. NULLs are ignored.")
        return "list_intersection_predicate";
      if (meaning=="Returns true if all elements of list2 are in list1. NULLs are ignored.")
        return "list_containment_predicate";
    }
  }
  if (result=="VARCHAR" && (types.size()==1 || types.size()==2) &&
      meaning.starts_with("Removes any occurrences of any of the `characters` from") &&
      meaning.ends_with("`characters` defaults to `space`."))
    return meaning;
  return {};
}
}
