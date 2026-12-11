#pragma once
// Development-only value ABI for compiled closed formulas. No source interpreter,
// no runtime formula document, and no dependency on the reference evaluator.
#include <json/json.h>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdio>
#include <unistd.h>

namespace numeric_native {
using V=Json::Value;
using I=std::int64_t;
using Frame=std::map<unsigned,V>;
struct Refusal {};
inline void require(bool ok) { if (!ok) throw Refusal{}; }
struct Budget { unsigned left=8000; void tick() { require(left>0); --left; } };
inline V number(__int128 n) {
  require(n>=-9007199254740991LL && n<=9007199254740991LL);
  return V(Json::Int64(n));
}
inline I integer(const V &v) {
  require(!v.isBool() && (v.type()==Json::intValue || v.type()==Json::uintValue) && v.isInt64());
  const auto n=v.asInt64(); (void)number(n); return n;
}
inline V arr(std::initializer_list<V> values={}) {
  V a(Json::arrayValue); for (const auto &v:values) a.append(v); return a;
}
inline V tagged(const char *key,const V &items) {
  require(items.isArray() && items.size()<=64);
  V v(Json::objectValue); v[key]=items; return v;
}
inline std::string sequence_tag(const V &v) {
  require(v.isObject() && v.size()==1);
  const auto k=v.getMemberNames().front();
  require((k=="list" || k=="tuple") && v[k].isArray() && v[k].size()<=64); return k;
}
inline const V &sequence(const V &v) { return v[sequence_tag(v)]; }
inline V iterable(const V &v) {
  if (v.isObject() && v.size()==1 && (v.isMember("scan") || v.isMember("range"))) {
    const auto &a=v[v.getMemberNames().front()]; require(a.isArray() && a.size()<=64); return a;
  }
  return sequence(v);
}
inline V local(const Frame &f,unsigned id) { require(f.contains(id)); return f.at(id); }
inline void assign(Frame &f,unsigned id,const V &v) {
  require(!(v.isObject() && v.isMember("scan"))); f[id]=v;
}
inline bool truth(const V &v) {
  if (v.isNull()) return false;
  if (v.isBool()) return v.asBool();
  if (v.type()==Json::intValue || v.type()==Json::uintValue) return integer(v)!=0;
  return !sequence(v).empty();
}
inline bool eq(const V &a,const V &b) {
  const auto scalar=[](const V &v){return v.isBool() || v.type()==Json::intValue || v.type()==Json::uintValue;};
  if (scalar(a) && scalar(b)) return (a.isBool()?I(a.asBool()):integer(a))==(b.isBool()?I(b.asBool()):integer(b));
  if (a.isNull() || b.isNull()) return a.isNull() && b.isNull();
  if (!a.isObject() || !b.isObject()) return false;
  if (sequence_tag(a)!=sequence_tag(b)) return false;
  const auto &x=sequence(a),&y=sequence(b);
  if (x.size()!=y.size()) return false;
  for (unsigned i=0;i<x.size();++i) if (!eq(x[i],y[i])) return false;
  return true;
}
inline V equal(const V &a,const V &b) { return V(eq(a,b)); }
inline V member(const V &a,const V &b) {
  for (const auto &v:sequence(b)) if (eq(a,v)) return V(true);
  return V(false);
}
inline V le(const V &a,const V &b) { return V(integer(a)<=integer(b)); }
inline V add(const V &a,const V &b) {
  if (a.isObject() && b.isObject()) {
    const auto k=sequence_tag(a); require(k==sequence_tag(b));
    auto out=sequence(a); for (const auto &x:sequence(b)) out.append(x);
    return tagged(k.c_str(),out);
  }
  return number(__int128(integer(a))+integer(b));
}
inline V sub(const V &a,const V &b) { return number(__int128(integer(a))-integer(b)); }
inline V mul(const V &a,const V &b) { return number(__int128(integer(a))*integer(b)); }
inline std::pair<I,I> floor_parts(const V &a,const V &b) {
  const I x=integer(a),y=integer(b); require(y!=0);
  I q=x/y,r=x%y;
  if (r!=0 && (r<0)!=(y<0)) { --q; r+=y; }
  return {q,r};
}
inline V quotient(const V &a,const V &b) { return number(floor_parts(a,b).first); }
inline V modulo(const V &a,const V &b) { return number(floor_parts(a,b).second); }
inline V at(const V &v,const V &index) {
  const auto &a=sequence(v); I i=integer(index); if (i<0) i+=a.size();
  require(i>=0 && i<I(a.size())); return a[unsigned(i)];
}
inline V slice(const V &v,const std::optional<V> &begin,const std::optional<V> &end,const std::optional<V> &step) {
  const auto k=sequence_tag(v); const auto &a=v[k]; const I n=a.size(),s=step?integer(*step):1;
  require(s!=0);
  const auto bound=[&](const std::optional<V> &p,I fallback) {
    if (!p) return fallback;
    const I x=integer(*p); return std::clamp<I>(x<0?x+n:x,s<0?-1:0,s<0?n-1:n);
  };
  auto out=arr(); const I last=bound(end,s<0?-1:n);
  for (I i=bound(begin,s<0?n-1:0);s<0?i>last:i<last;i+=s) out.append(a[unsigned(i)]);
  return tagged(k.c_str(),out);
}
inline V one(const V &args) { require(args.size()==1); return args[0u]; }
inline V length(const V &args) {
  auto v=one(args); return number(v.isObject() && v.isMember("range")?iterable(v).size():sequence(v).size());
}
inline V as_list(const V &args) { return tagged("list",iterable(one(args))); }
inline V as_tuple(const V &args) { return tagged("tuple",iterable(one(args))); }
inline V reverse(const V &args) {
  auto a=iterable(one(args)),out=arr(); for (unsigned i=a.size();i>0;--i) out.append(a[i-1]); return tagged("scan",out);
}
inline V zip(const V &args) {
  require(!args.empty()); std::vector<V> cols; unsigned count=64;
  for (const auto &v:args) { cols.push_back(iterable(v)); count=std::min(count,cols.back().size()); }
  auto out=arr(); for(unsigned i=0;i<count;++i) { auto row=arr(); for(const auto &c:cols) row.append(c[i]); out.append(tagged("tuple",row)); }
  return tagged("scan",out);
}
inline V range(const V &args) {
  require(args.size()>=1 && args.size()<=3);
  const I start=args.size()==1?0:integer(args[0u]),stop=integer(args[args.size()==1?0u:1u]),step=args.size()==3?integer(args[2u]):1;
  require(step!=0); auto out=arr();
  for(I i=start;step>0?i<stop:i>stop;i+=step) { require(out.size()<64); out.append(number(i)); }
  return tagged("range",out);
}
inline V sum(const V &args) { auto v=number(0); for (const auto &x:iterable(one(args))) v=add(v,x); return v; }
inline V all(const V &args) { for (const auto &x:iterable(one(args))) if (!truth(x)) return V(false); return V(true); }
inline V extrema(const V &args,bool maximum) {
  auto a=args.size()==1?iterable(args[0u]):args; require(!a.empty()); auto x=integer(a[0u]);
  for (const auto &v:a) x=maximum?std::max(x,integer(v)):std::min(x,integer(v)); return number(x);
}
inline V minimum(const V &a) { return extrema(a,false); }
inline V maximum(const V &a) { return extrema(a,true); }
inline void push(V &out,const V &v) { require(out.size()<64 && !(v.isObject() && v.isMember("scan"))); out.append(v); }
inline V decode(const V &a,unsigned depth=0) {
  require(depth<=8 && a.isObject() && a["type"].isString());
  const auto k=a["type"].asString();
  if(k=="integer") {
    require(a.size()==2 && a["value"].isString());
    const auto s=a["value"].asString(); require(!s.empty() && s.size()<=4);
    std::size_t end=0; I n=0;
    try { n=std::stoll(s,&end); } catch (const std::exception &) { throw Refusal{}; }
    require(end==s.size() && std::to_string(n)==s && n>=-128 && n<=128); return number(n);
  }
  if(k=="bool") { require(a.size()==2 && a["value"].isBool()); return a["value"]; }
  if(k=="none") { require(a.size()==1); return V{}; }
  require((k=="List" || k=="Tuple") && a.size()==2 && a["items"].isArray() && a["items"].size()<=8);
  auto out=arr(); for(const auto &x:a["items"]) out.append(decode(x,depth+1));
  return tagged(k=="List"?"list":"tuple",out);
}
inline void validate_result(const V &v,unsigned depth=0) {
  require(depth<=8);
  if(v.isNull() || v.isBool()) return;
  if(v.type()==Json::intValue || v.type()==Json::uintValue) { (void)integer(v); return; }
  for(const auto &x:sequence(v)) validate_result(x,depth+1);
}
inline V read_document(const char *path) {
  require(std::filesystem::is_regular_file(path) && std::filesystem::file_size(path)<=256*1024);
  std::ifstream in(path,std::ios::binary); require(bool(in));
  Json::CharReaderBuilder b; b["rejectDupKeys"]=true; b["failIfExtra"]=true; b["allowComments"]=false;
  V v; std::string err; require(Json::parseFromStream(b,in,&v,&err)); return v;
}
inline void publish(const char *path,const V &value) {
  Json::StreamWriterBuilder b; b["indentation"]="";
  const auto content=Json::writeString(b,value); require(content.size()<=1024*1024);
  std::string tmp=std::string(path)+".tmp-XXXXXX";
  const int fd=mkstemp(tmp.data()); if(fd<0) throw std::runtime_error("cannot create output");
  std::size_t pos=0; bool ok=true;
  while(pos<content.size()) {
    const auto written=::write(fd,content.data()+pos,content.size()-pos);
    if(written<=0) { ok=false; break; } pos+=std::size_t(written);
  }
  if(::close(fd)!=0) ok=false;
  if(ok && std::rename(tmp.c_str(),path)==0) return;
  ::unlink(tmp.c_str()); throw std::runtime_error("cannot publish output");
}
template<class Function> int file_main(int argc,char **argv,Function entry) {
  try {
    require(argc==3);
    const auto input=read_document(argv[1]);
    require(input.isObject() && input.size()==2 && input["schema"]=="unllm.standard-arguments/1" &&
      input["rows"].isArray() && input["rows"].size()<=256);
    std::set<std::string> ids; auto rows=arr();
    for(const auto &row:input["rows"]) {
      require(row.isObject() && row.size()==2 && row["id"].isString() && !row["id"].asString().empty() &&
        row["id"].asString().size()<=4096 && ids.insert(row["id"].asString()).second &&
        row["arguments"].isArray() && row["arguments"].size()<=9);
      auto args=arr(); for(const auto &a:row["arguments"]) args.append(decode(a));
      Budget b; const auto value=entry(b,args); validate_result(value);
      V out(Json::objectValue); out["id"]=row["id"]; out["values"]=arr({value}); rows.append(out);
    }
    V result(Json::objectValue); result["schema"]="unllm.standard-results/1"; result["rows"]=rows;
    publish(argv[2],result); return 0;
  } catch(const Refusal &) { std::cerr<<"numeric development refusal\n"; return 2; }
    catch(const std::exception &e) { std::cerr<<"numeric development error: "<<e.what()<<'\n'; return 3; }
}
} // namespace numeric_native
