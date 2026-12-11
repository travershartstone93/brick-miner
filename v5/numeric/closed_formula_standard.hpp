#pragma once
// Development bridge only. Preserve the existing common transport header.
// Nil is interpreted using the exact observed type contract; ambiguous
// decoding is refused. No source-specific function names or oracle data.
#include "closed_formula_native.hpp"
#include "standard_program_transport.h"
#include <QByteArray>
#include <memory>

namespace numeric_native {
namespace wire=unllm::standard_program;
struct AmbiguousWire {};
inline std::string compact(const V &v) {
  Json::StreamWriterBuilder b; b["indentation"]=""; return Json::writeString(b,v);
}
inline V strict_json(const QByteArray &bytes) {
  Json::CharReaderBuilder builder;
  builder["rejectDupKeys"]=true; builder["failIfExtra"]=true;
  builder["allowComments"]=false; builder["allowSpecialFloats"]=false;
  std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
  V v; std::string error;
  require(reader->parse(bytes.constData(),bytes.constData()+bytes.size(),&v,&error));
  return v;
}
inline V decode_choices(const V &encoded,const V &choices,unsigned depth);
inline V decode_as(const V &encoded,const V &type,unsigned depth) {
  require(depth<=8 && type.isObject() && type["type"].isString());
  const auto name=type["type"].asString();
  if(name=="integer") {
    const auto n=integer(encoded);
    if(type.isMember("minimum")) require(n>=integer(type["minimum"]));
    if(type.isMember("maximum")) require(n<=integer(type["maximum"]));
    return number(n);
  }
  if(name=="boolean") {
    require(encoded.isNull() || (encoded.isBool() && encoded.asBool()));
    return V(!encoded.isNull());
  }
  if(name=="null") { require(encoded.isNull());return V{}; }
  require(name=="list" || name=="tuple");
  const auto key=name=="list"?"list":"vector";
  V members;
  if(name=="list" && encoded.isNull()) members=arr();
  else {
    require(encoded.isObject() && encoded.size()==1 && encoded[key].isArray());
    members=encoded[key];
    require(name!="list" || !members.empty());
  }
  const auto max=type.isMember("maximum_length")?integer(type["maximum_length"]):64;
  require(max>=0 && max<=64 && members.size()<=static_cast<unsigned>(max) &&
          type["element_types"].isArray());
  auto decoded=arr();
  for(const auto &member:members) decoded.append(decode_choices(member,type["element_types"],depth+1));
  return tagged(name.c_str(),decoded);
}
inline V decode_choices(const V &encoded,const V &choices,unsigned depth) {
  require(choices.isArray());
  std::optional<V> found;
  for(const auto &type:choices) {
    std::optional<V> candidate;
    try { candidate=decode_as(encoded,type,depth); }
    catch(const Refusal &) { continue; }
    if(found && compact(*found)!=compact(*candidate)) throw AmbiguousWire{};
    found=std::move(candidate);
  }
  require(found.has_value());return *found;
}
inline V decode_arguments(const V &encoded,const V &patterns) {
  require(encoded.isArray() && patterns.isArray());
  std::optional<V> found;
  for(const auto &pattern:patterns) {
    if(!pattern.isArray() || pattern.size()!=encoded.size()) continue;
    auto candidate=arr();bool matches=true;
    try {
      for(unsigned i=0;i<pattern.size();++i) candidate.append(decode_as(encoded[i],pattern[i],0));
    } catch(const Refusal &) { matches=false; }
    if(!matches) continue;
    if(found && compact(*found)!=compact(candidate)) throw AmbiguousWire{};
    found=std::move(candidate);
  }
  require(found.has_value());return *found;
}
inline V encode_result(const V &v,unsigned depth=0) {
  require(depth<=8);
  if(v.isNull()) return {};
  if(v.isBool()) return v.asBool()?V(true):V{};
  if(v.type()==Json::intValue || v.type()==Json::uintValue) return number(integer(v));
  const auto tag=sequence_tag(v);auto items=arr();
  for(const auto &x:v[tag]) items.append(encode_result(x,depth+1));
  if(tag=="list" && items.empty()) return {};
  return tagged(tag=="tuple"?"vector":"list",items);
}
template<class Entry> int standard_file(const char *input,const char *output,Entry entry,const char *profile_json) {
  try {
    const auto profile_bytes=QByteArray(profile_json);
    const auto profile=strict_json(profile_bytes);
    const auto signature=wire::signature_from(wire::document(QByteArray::fromStdString(compact(profile["signature"]))));
    QByteArray bytes;
    QStringList ids;
    try {
      bytes=wire::read_bytes(input,wire::max_input_bytes);
      ids=wire::validate_file(bytes,signature);
    } catch(const std::runtime_error &) { throw Refusal{}; }
    const auto document=strict_json(bytes);
    auto rows=arr();
    // All input rows are decoded before invoking any compiled formula.
    std::vector<V> arguments;
    for(const auto &row:document["rows"]) arguments.push_back(decode_arguments(row["arguments"],profile["argument_patterns"]));
    for(unsigned i=0;i<arguments.size();++i) {
      Budget budget;
      const auto raw=entry(budget,arguments[i]);
      validate_result(raw);
      const auto value=encode_result(raw);
      // Refuse outputs outside the exact retained result-type union, or any
      // mapping that loses the original distinction between nil-like values.
      require(compact(decode_choices(value,profile["result_patterns"],0))==compact(raw));
      V row(Json::objectValue); row["id"]=document["rows"][i]["id"];
      row["values"]=arr({value});rows.append(row);
    }
    V result(Json::objectValue);result["schema"]="unllm.standard-results/1";result["rows"]=rows;
    const auto serialized=QByteArray::fromStdString(compact(result));
    require(serialized.size()<=wire::max_output_bytes);
    try { (void)wire::validate_file(serialized,signature,&ids); }
    catch(const std::runtime_error &) { throw Refusal{}; }
    publish(output,result);return 0;
  } catch(const Refusal &) {return 2;}
    catch(const AmbiguousWire &) {return 2;}
    catch(const std::exception &) {return 3;}
}
} // namespace numeric_native
