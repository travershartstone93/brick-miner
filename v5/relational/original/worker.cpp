#include "types.hpp"

#include <duckdb.hpp>
#include <duckdb/common/types/value.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <memory>

namespace original_sql {
namespace {
using duckdb::Value;
using duckdb::LogicalType;
using duckdb::LogicalTypeId;

void require(bool ok,const std::string &why) {
  if (!ok) throw std::runtime_error(why);
}
J record(std::initializer_list<std::pair<std::string,J>> fields={}) {
  J out(Json::objectValue);
  for (const auto &[key,value]:fields) out[key]=value;
  return out;
}
J sequence() { return J(Json::arrayValue); }
std::string csv(const Strings &fields) {
  std::string out;
  for (const auto &field:fields) {
    if (!out.empty()) out+=",";
    out+=field;
  }
  return out;
}
J decode(const std::string &bytes) {
  Json::CharReaderBuilder settings;
  Json::CharReaderBuilder::strictMode(&settings.settings_);
  settings["stackLimit"]=32;
  std::unique_ptr<Json::CharReader> reader(settings.newCharReader());
  J out;
  std::string error;
  require(reader->parse(bytes.data(),bytes.data()+bytes.size(),&out,&error),"invalid private worker request");
  return out;
}
std::string encode(const J &value) {
  Json::StreamWriterBuilder settings;
  settings["indentation"]="";
  return Json::writeString(settings,value);
}

LogicalType logical(const Type &type) {
  static const std::map<std::string,LogicalType> primitives{
      {"BOOLEAN",LogicalType::BOOLEAN},{"TINYINT",LogicalType::TINYINT},{"SMALLINT",LogicalType::SMALLINT},
      {"INTEGER",LogicalType::INTEGER},{"BIGINT",LogicalType::BIGINT},{"HUGEINT",LogicalType::HUGEINT},
      {"UTINYINT",LogicalType::UTINYINT},{"USMALLINT",LogicalType::USMALLINT},{"UINTEGER",LogicalType::UINTEGER},
      {"UBIGINT",LogicalType::UBIGINT},{"UHUGEINT",LogicalType::UHUGEINT},{"FLOAT",LogicalType::FLOAT},{"DOUBLE",LogicalType::DOUBLE},
      {"VARCHAR",LogicalType::VARCHAR},{"BLOB",LogicalType::BLOB},{"DATE",LogicalType::DATE},{"TIME",LogicalType::TIME},
      {"TIMESTAMP",LogicalType::TIMESTAMP},{"INTERVAL",LogicalType::INTERVAL}};
  if (type.base=="LIST") return LogicalType::LIST(logical(type.child[0]));
  if (type.base=="ARRAY") return LogicalType::ARRAY(logical(type.child[0]),type.size);
  if (type.base=="DECIMAL") return LogicalType::DECIMAL(type.size,type.scale);
  return primitives.at(type.base);
}

std::string unhex(const std::string &hex) {
  std::string out;
  for (std::size_t i=0;i<hex.size();i+=2)
    out+=char(std::stoi(hex.substr(i,2),nullptr,16));
  return out;
}

Value bind_value(const J &v,const std::optional<Type> &selected,unsigned depth=0) {
  require(depth<=4,"input nesting");
  if (v.isNull()) return selected?Value(logical(*selected)):Value();
  if (v.isObject() && (v.isMember("array") || v.isMember("list"))) {
    const auto tag=v.getMemberNames().front();
    const auto t=selected?selected:natural_type(v);
    require(t && t->base==uppercase(tag),"unsupported or mismatched collection type");
    const auto &items=v[tag];
    require(t->base!="ARRAY" || t->size==items.size(),"fixed array length");
    duckdb::vector<Value> children;
    for (const auto &item:items) children.push_back(bind_value(item,t->child[0],depth+1));
    return tag=="array"?Value::ARRAY(logical(t->child[0]),std::move(children)):
        Value::LIST(logical(t->child[0]),std::move(children));
  }
  Value result;
  if (v.isBool()) result=Value::BOOLEAN(v.asBool());
  else if (v.type()==Json::intValue || v.type()==Json::uintValue) {
    require(v.isInt64(),"signed integer transport");
    const auto n=v.asInt64();
    result=n>=INT32_MIN && n<=INT32_MAX?Value::INTEGER(static_cast<int>(n)):Value::BIGINT(n);
  } else if (v.type()==Json::realValue) result=Value::DOUBLE(v.asDouble());
  else if (v.isString()) result=Value(v.asString());
  else if (v.isObject() && v.size()==1) {
    const auto key=v.getMemberNames().front();
    if (key=="blob") result=Value::BLOB_RAW(unhex(v[key].asString()));
    else if (key=="decimal" || key=="integer") {
      require(selected.has_value(),"typed-only numeric input");
      result=Value(v[key].asString());
    } else {
      result=Value(v[key].asString()).DefaultCastAs(logical({uppercase(key),0,0,{}}),true);
    }
  } else {
    throw std::runtime_error("unsupported input value");
  }
  if (selected && result.type()!=logical(*selected)) result=result.DefaultCastAs(logical(*selected),true);
  return result;
}

J result_value(const Value &v,unsigned depth=0) {
  require(depth<=4,"result nesting");
  if (v.IsNull()) return J();
  switch (v.type().id()) {
  case LogicalTypeId::BOOLEAN: return v.GetValue<bool>();
  case LogicalTypeId::TINYINT: case LogicalTypeId::SMALLINT:
  case LogicalTypeId::INTEGER: case LogicalTypeId::BIGINT:
    return J(Json::Int64(v.GetValue<int64_t>()));
  case LogicalTypeId::UTINYINT: case LogicalTypeId::USMALLINT:
  case LogicalTypeId::UINTEGER: case LogicalTypeId::UBIGINT:
    return J(Json::UInt64(v.GetValue<uint64_t>()));
  case LogicalTypeId::FLOAT: case LogicalTypeId::DOUBLE: {
    const auto value=v.GetValue<double>();
    require(std::isfinite(value),"nonfinite result");
    return value==0.0?0.0:value;
  }
  case LogicalTypeId::VARCHAR: {
    const auto value=v.GetValue<std::string>();
    require(value.size()<=8192,"oversize text result");
    return value;
  }
  case LogicalTypeId::BLOB: {
    const auto &text=duckdb::StringValue::Get(v);
    require(text.size()<=8192,"oversize binary result");
    const std::string digits="0123456789abcdef";
    std::string hex;
    for (const unsigned char b:text) {
      hex+=digits[b>>4];
      hex+=digits[b&15];
    }
    return record({{"blob",hex}});
  }
  case LogicalTypeId::LIST: case LogicalTypeId::ARRAY: {
    const bool fixed=v.type().id()==LogicalTypeId::ARRAY;
    const auto &items=fixed?duckdb::ArrayValue::GetChildren(v):duckdb::ListValue::GetChildren(v);
    require(items.size()<=512,"oversize collection result");
    auto out=sequence();
    for (const auto &item:items) out.append(result_value(item,depth+1));
    return wire_array(fixed?"array":"list",out);
  }
  default: break;
  }
  static const std::map<LogicalTypeId,std::string> labels{{LogicalTypeId::DATE,"date"},{LogicalTypeId::TIME,"time"},
      {LogicalTypeId::TIMESTAMP,"timestamp"},{LogicalTypeId::INTERVAL,"interval"},{LogicalTypeId::DECIMAL,"decimal"},
      {LogicalTypeId::HUGEINT,"integer"},{LogicalTypeId::UHUGEINT,"integer"}};
  require(labels.contains(v.type().id()),"no exact transport for return type "+v.type().ToString());
  return record({{labels.at(v.type().id()),v.ToString()}});
}

J catalog(duckdb::Connection &db,const J &names) {
  require(names.isArray() && !names.empty() && names.size()<=409,"metadata inventory bound");
  duckdb::vector<Value> atoms;
  Strings markers;
  for (const auto &name:names) {
    require(name.isString() && callable_name(name.asString()),"invalid signed metadata name");
    atoms.emplace_back(name.asString());
    markers.push_back("?");
  }
  const auto sql="SELECT function_name, function_type, alias_of, parameter_types, parameters, return_type, stability, "
      "has_side_effects, varargs, description, examples FROM duckdb_functions() "
      "WHERE database_name='system' AND schema_name='main' AND internal AND function_type IN ('scalar','aggregate') "
      "AND function_name IN ("+csv(markers)+") ORDER BY ALL";
  auto statement=db.Prepare(sql);
  require(!statement->HasError(),"fixed catalog query could not be prepared: "+statement->GetError());
  auto rows=statement->Execute(atoms,false);
  require(!rows->HasError(),"fixed catalog query refused: "+rows->GetError());
  auto out=sequence();
  const Strings keys{"name","kind","alias_of","parameter_types","parameters","return_type","stability",
      "has_side_effects","varargs","description","examples"};
  while (const auto batch=rows->Fetch()) {
    if (!batch->size()) break;
    for (unsigned r=0;r<batch->size();++r) {
      require(out.size()<16384,"fixed catalog row budget");
      auto row=record();
      for (unsigned c=0;c<keys.size();++c) row[keys[c]]=result_value(batch->GetValue(c,r));
      out.append(row);
    }
  }
  return out;
}

std::string call_sql(const std::string &name,const J &args,const std::vector<Type> &types,bool aggregate,bool typed,
    duckdb::vector<Value> &values) {
  require(callable_name(name),"invalid fixed name");
  require(args.isArray() && args.size()==types.size() && args.size()<=8,"fixed input arity");
  Strings slots;
  std::vector<unsigned> columns;
  unsigned count=0;
  const auto bind=[&](const J &item,unsigned position){
    const auto cast=typed?std::optional<Type>(types[position]):std::nullopt;
    values.push_back(bind_value(item,cast));
  };
  for (unsigned i=0;i<args.size();++i) {
    const auto &arg=args[i];
    require(bounded(arg),"input exceeds wire bounds");
    if (arg.isObject() && arg.isMember("series")) {
      require(aggregate && (!count || count==arg["series"].size()),"invalid aggregate series lengths");
      count=arg["series"].size();
      slots.push_back("v.c"+std::to_string(columns.size()));
      columns.push_back(i);
    } else {
      bind(arg,i);
      slots.push_back("?");
    }
  }
  auto sql="SELECT \""+name+"\"("+csv(slots)+")";
  if (!aggregate) return sql;
  require(!columns.empty(),"aggregate requires an aligned nonempty series");
  Strings value_rows, column_names;
  for (unsigned r=0;r<count;++r) {
    Strings cells;
    for (const auto index:columns) {
      bind(args[index]["series"][r],index);
      cells.push_back("?");
    }
    value_rows.push_back("("+csv(cells)+")");
  }
  for (unsigned c=0;c<columns.size();++c) column_names.push_back("c"+std::to_string(c));
  return sql+" FROM (VALUES "+csv(value_rows)+") AS v("+csv(column_names)+")";
}

std::string diagnostic(std::string input) {
  const auto end=input.find('\n');
  return input.substr(0,std::min<std::size_t>(end,300));
}
J evaluate(duckdb::Connection &db,const J &request) {
  const auto name=request["name"].asString();
  const auto aggregate=request["kind"]=="aggregate",typed=request["typed"].asBool();
  auto types=std::vector<Type>{};
  for (const auto &field:request["types"]) {
    const auto parsed=read_type(field.asString());
    require(parsed && concrete(*parsed),"unsupported fixed SQL shape");
    types.push_back(*parsed);
  }
  require(request["rows"].isArray() && request["rows"].size()<=96,"oracle request row bound");
  auto out=sequence();
  for (const auto &row:request["rows"]) {
    auto observed=record({{"id",row["id"]}});
    try {
      duckdb::vector<Value> values;
      const auto sql=call_sql(name,row["arguments"],types,aggregate,typed,values);
      auto statement=db.Prepare(sql);
      if (statement->HasError()) {
        observed["status"]="bind_refusal";
        observed["detail"]=diagnostic(statement->GetError());
      } else {
        auto result=statement->Execute(values,false);
        if (result->HasError()) {
          observed["status"]="engine_refusal";
          observed["detail"]=diagnostic(result->GetError());
        } else {
          require(result->ColumnCount()==1,"result column count");
          auto batch=result->Fetch();
          require(batch && batch->size()==1,"result row count");
          const auto value=batch->GetValue(0,0);
          observed["result_type"]=value.type().ToString();
          observed["value"]=result_value(value);
          observed["status"]="value";
        }
      }
    } catch (const std::exception &error) {
      observed["status"]="transport_refusal";
      observed["detail"]=diagnostic(error.what());
    }
    out.append(observed);
  }
  return out;
}

std::string stdin_bytes() {
  std::string out;
  char data[8192];
  while (std::cin.read(data,sizeof(data)) || std::cin.gcount()) {
    out.append(data,std::cin.gcount());
    require(out.size()<=16*1024*1024,"reference request is too large");
  }
  return out;
}
}
}

int main() {
  using namespace original_sql;
  try {
    const auto input=decode(stdin_bytes());
    require(input["schema"]=="unllm.duckdb-original-worker/1","unsupported worker request");
    duckdb::DBConfig cfg;
    cfg.SetOptionByName("temp_directory",duckdb::Value(""));
    cfg.SetOptionByName("max_temp_directory_size",duckdb::Value("0B"));
    for (const auto *name:{"enable_external_access","autoinstall_known_extensions","autoload_known_extensions"})
      cfg.SetOptionByName(name,duckdb::Value::BOOLEAN(false));
    cfg.SetOptionByName("threads",duckdb::Value::INTEGER(1));
    cfg.SetOptionByName("memory_limit",duckdb::Value("96MB"));
    duckdb::DuckDB engine(nullptr,&cfg);
    duckdb::Connection db(engine);
    auto out=sequence();
    if (input.isMember("names")) out=catalog(db,input["names"]);
    else {
      require(input["requests"].isArray() && input["requests"].size()<=96,"worker command bound");
      for (const auto &request:input["requests"])
        out.append(record({{"id",request["id"]},{"rows",evaluate(db,request)}}));
    }
    std::cout<<encode(out)<<'\n';
    return 0;
  } catch (const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
  }
}
