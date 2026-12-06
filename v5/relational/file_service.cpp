#include <QFile>
#include <QSaveFile>
#include <cmath>
#include <duckdb.hpp>
#include <duckdb/main/client_context.hpp>
#include <duckdb/main/config.hpp>
#include <duckdb/parser/parsed_data/create_scalar_function_info.hpp>
#include <filesystem>
#include <iostream>
#include <json/json.h>
#include <map>
#include <stdexcept>
#include <string>

namespace {
using namespace duckdb;
using J = Json::Value;
constexpr char local_name[] = "v5_extracted_scalar";
void need(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
J read_rows(const char *input) {
  QFile file(QString::fromLocal8Bit(input));
  need(file.open(QIODevice::ReadOnly) && file.size() <= 65536, "input size");
  auto raw = file.read(65537);
  need(raw.size() <= 65536 && file.atEnd(), "input changed");
  Json::CharReaderBuilder settings;
  Json::CharReaderBuilder::strictMode(&settings.settings_);
  settings["stackLimit"] = 28;
  settings["rejectDupKeys"] = true;
  std::unique_ptr<Json::CharReader> parser(settings.newCharReader());
  J envelope;
  std::string errors;
  need(parser->parse(raw.data(), raw.data() + raw.size(), &envelope, &errors),
       "JSON input");
  need(envelope.isObject() && envelope.size() == 2 &&
           envelope["schema"] == "unllm.standard-arguments/1" &&
           envelope["rows"].isArray() && envelope["rows"].size() <= 64,
       "row envelope");
  return envelope["rows"];
}
Value native_value(const J &v, unsigned depth) {
  need(depth <= 3, "value nesting");
  if (v.isNull())
    return Value();
  if (v.isBool())
    return Value::BOOLEAN(v.asBool());
  if (v.type() == Json::intValue || v.type() == Json::uintValue) {
    need(v.isInt64(), "integer outside signed 64 bits");
    auto i = v.asInt64();
    if (i >= INT32_MIN && i <= INT32_MAX)
      return Value::INTEGER(static_cast<int32_t>(i));
    return Value::BIGINT(i);
  }
  if (v.isDouble()) {
    need(std::isfinite(v.asDouble()), "nonfinite");
    return Value::DOUBLE(v.asDouble());
  }
  if (v.isString()) {
    auto s = v.asString();
    need(s.size() <= 1024 && s.find('\0') == s.npos, "string size");
    return Value(s);
  }
  need(v.isObject() && v.size() == 1, "typed input");
  if (v.isMember("blob")) {
    auto hex = v["blob"].asString();
    need(v["blob"].isString() && hex.size() <= 2048 && hex.size() % 2 == 0 &&
             hex.find_first_not_of("0123456789abcdefABCDEF") == hex.npos,
         "invalid binary string");
    const auto bytes = QByteArray::fromHex(QByteArray::fromStdString(hex));
    return Value::BLOB_RAW(bytes.toStdString());
  }
  if (v.isMember("list") || v.isMember("array")) {
    const bool fixed = v.isMember("array");
    const auto &items = fixed ? v["array"] : v["list"];
    need(items.isArray() && items.size() > 0 && items.size() <= 32,
         "list arity");
    vector<Value> members;
    for (const auto &item : items)
      members.push_back(native_value(item, depth + 1));
    const auto kind = members.front().type();
    for (const auto &item : members)
      need(item.type() == kind, "mixed list types");
    return fixed ? Value::ARRAY(kind, std::move(members))
                 : Value::LIST(kind, std::move(members));
  }
  const auto key = v.getMemberNames().front();
  const auto &datum = v[key];
  static const std::map<std::string, LogicalType> casts{
      {"date", LogicalType::DATE},
      {"time", LogicalType::TIME},
      {"timestamp", LogicalType::TIMESTAMP},
      {"interval", LogicalType::INTERVAL}};
  auto cast = casts.find(key);
  need(cast != casts.end() && datum.isString() && datum.asString().size() <= 64,
       "unsupported input type");
  return Value(datum.asString()).DefaultCastAs(cast->second, true);
}
std::string statement(const J &arguments, bool aggregate,
                      vector<Value> &values) {
  std::string sql = "SELECT " + std::string(local_name) + "(";
  std::vector<const J *> columns;
  unsigned length = 0;
  for (Json::ArrayIndex i = 0; i < arguments.size(); ++i) {
    if (i)
      sql += ",";
    const auto &arg = arguments[i];
    if (aggregate && arg.isObject() && arg.isMember("series")) {
      need(arg.size() == 1 && arg["series"].isArray() &&
               !arg["series"].empty() && arg["series"].size() <= 64,
           "aggregate series arity");
      auto n = arg["series"].size();
      need(columns.empty() || length == n, "aggregate series lengths differ");
      length = n;
      sql += "v.c" + std::to_string(columns.size());
      columns.push_back(&arg["series"]);
    } else {
      sql += "?";
      values.push_back(native_value(arg, 0));
    }
  }
  sql += ")";
  if (!aggregate)
    return sql;
  need(!columns.empty(), "aggregate needs a nonempty input series");
  sql += " FROM (VALUES ";
  for (unsigned i = 0; i < length; ++i) {
    if (i)
      sql += ",";
    sql += "(";
    for (std::size_t j = 0; j < columns.size(); ++j) {
      if (j)
        sql += ",";
      sql += "?";
      values.push_back(native_value((*columns[j])[i], 0));
    }
    sql += ")";
  }
  sql += ") AS v(";
  for (std::size_t j = 0; j < columns.size(); ++j) {
    if (j)
      sql += ",";
    sql += "c" + std::to_string(j);
  }
  return sql + ")";
}
J neutral_result(const Value &v, unsigned depth) {
  need(depth <= 4, "result nesting");
  if (v.IsNull())
    return J{};
  const auto &type = v.type();
  switch (type.id()) {
  case LogicalTypeId::BOOLEAN:
    return v.GetValue<bool>();
  case LogicalTypeId::TINYINT:
  case LogicalTypeId::SMALLINT:
  case LogicalTypeId::INTEGER:
  case LogicalTypeId::BIGINT:
    return Json::Int64(v.GetValue<int64_t>());
  case LogicalTypeId::UTINYINT:
  case LogicalTypeId::USMALLINT:
  case LogicalTypeId::UINTEGER:
  case LogicalTypeId::UBIGINT:
    return Json::UInt64(v.GetValue<uint64_t>());
  case LogicalTypeId::DOUBLE:
  case LogicalTypeId::FLOAT: {
    double n = v.GetValue<double>();
    need(std::isfinite(n), "nonfinite output");
    return n;
  }
  case LogicalTypeId::BLOB: {
    const auto &raw = StringValue::Get(v);
    need(raw.size() <= 8192, "binary result size");
    J out;
    out["blob"] = QByteArray(raw.data(), raw.size()).toHex().toStdString();
    return out;
  }
  case LogicalTypeId::VARCHAR: {
    auto s = v.GetValue<std::string>();
    need(s.size() <= 8192, "output size");
    return s;
  }
  case LogicalTypeId::LIST:
  case LogicalTypeId::ARRAY: {
    const bool fixed = type.id() == LogicalTypeId::ARRAY;
    auto &items =
        fixed ? ArrayValue::GetChildren(v) : ListValue::GetChildren(v);
    need(items.size() <= 512, "list result size");
    J list(Json::arrayValue);
    for (const auto &item : items)
      list.append(neutral_result(item, depth + 1));
    J box;
    box[fixed ? "array" : "list"] = list;
    return box;
  }
  default:
    break;
  }
  static const std::map<LogicalTypeId, std::string> tagged{
      {LogicalTypeId::DATE, "date"},
      {LogicalTypeId::TIME, "time"},
      {LogicalTypeId::TIMESTAMP, "timestamp"},
      {LogicalTypeId::INTERVAL, "interval"},
      {LogicalTypeId::DECIMAL, "decimal"},
      {LogicalTypeId::HUGEINT, "integer"},
      {LogicalTypeId::UHUGEINT, "integer"}};
  auto it = tagged.find(type.id());
  need(it != tagged.end(), "unsupported result type");
  J out;
  out[it->second] = v.ToString();
  return out;
}
} // namespace

// The generated selector constructs the original factory through a direct ELF
// reference.
bool install_v5_factory(duckdb::ClientContext &, const char *);
extern "C" int unllm_standard_file_1(const char *input, const char *output) {
  using namespace duckdb;
  try {
    need(input && output, "missing path");
    std::error_code path_error;
    need(!std::filesystem::equivalent(input, output, path_error),
         "input and output refer to the same file");
    auto rows = read_rows(input);
    DBConfig cfg;
    cfg.SetOptionByName("threads", Value::INTEGER(1));
    cfg.SetOptionByName("enable_external_access", Value::BOOLEAN(false));
    cfg.SetOptionByName("autoinstall_known_extensions", Value::BOOLEAN(false));
    cfg.SetOptionByName("autoload_known_extensions", Value::BOOLEAN(false));
    cfg.SetOptionByName("memory_limit", Value("64MB"));
    cfg.SetOptionByName("max_temp_directory_size", Value("0B"));
    DuckDB db(nullptr, &cfg);
    Connection connection(db);
    const bool aggregate = install_v5_factory(*connection.context, local_name);
    J resultRows(Json::arrayValue);
    for (const auto &row : rows) {
      need(row.isObject() && row.size() == 2 && row["id"].isString() &&
               row["id"].asString().size() <= 96 &&
               row["arguments"].isArray() && row["arguments"].size() <= 8,
           "malformed argument row");
      vector<Value> args;
      auto sql = statement(row["arguments"], aggregate, args);
      auto stmt = connection.Prepare(sql);
      need(!stmt->HasError(), "no matching argument shape");
      auto result = stmt->Execute(args, false);
      need(!result->HasError() && result->ColumnCount() == 1,
           "function refused");
      auto chunk = result->Fetch();
      need(chunk && chunk->size() == 1, "scalar result arity");
      J record;
      record["id"] = row["id"];
      record["values"] = J(Json::arrayValue);
      record["values"].append(neutral_result(chunk->GetValue(0, 0), 0));
      resultRows.append(record);
    }
    J envelope;
    envelope["schema"] = "unllm.standard-results/1";
    envelope["rows"] = resultRows;
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    auto bytes = Json::writeString(writer, envelope);
    need(bytes.size() <= 1048576, "oversized response");
    QSaveFile dest(QString::fromLocal8Bit(output));
    dest.setDirectWriteFallback(false);
    need(dest.open(QIODevice::WriteOnly) &&
             dest.write(bytes.data(), bytes.size()) ==
                 static_cast<qint64>(bytes.size()) &&
             dest.commit(),
         "output commit");
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
