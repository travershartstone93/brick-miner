#include "pg_values.hpp"
#include <QFile>
#include <QSaveFile>
#include <filesystem>
#include <iostream>

namespace {
using namespace pgfiles;
struct Arena {
  Arena() { v5_pg_reset(); }
  ~Arena() { v5_pg_reset(); }
};
J evaluate(const J &args) {
  const auto count = v5_pg_arity();
  need(count > 0 && count <= 6 && args.isArray() && args.size() == count,
       "exact argument arity required");
  Arena arena;
  LOCAL_FCINFO(fcinfo, 6);
  FmgrInfo fmgr{};
  fmgr.fn_oid = v5_pg_oid();
  fmgr.fn_nargs = count;
  fmgr.fn_strict = true;
  InitFunctionCallInfoData(*fcinfo, &fmgr, count, InvalidOid, nullptr, nullptr);
  bool has_null = false;
  for (unsigned i = 0; i < count; ++i) {
    bool is_null = args[i].isNull();
    fcinfo->args[i].isnull = is_null;
    fcinfo->args[i].value =
        is_null ? Datum{0} : datum(v5_pg_input_type(i), args[i]);
    has_null |= is_null;
  }
  if (has_null)
    return {};
  Datum value{};
  need(v5_pg_invoke(fcinfo, &value), "original PostgreSQL function refused");
  return fcinfo->isnull ? J{} : result(v5_pg_output_type(), value);
}
} // namespace
extern "C" int unllm_standard_file_1(const char *input, const char *output) {
  using namespace pgfiles;
  try {
    need(input && output, "missing path");
    std::error_code err;
    need(!std::filesystem::equivalent(input, output, err),
         "input aliases destination");
    QFile file(QString::fromLocal8Bit(input));
    need(file.open(QIODevice::ReadOnly) && file.size() <= 65536, "input size");
    auto raw = file.read(65537);
    need(raw.size() <= 65536 && file.atEnd(), "input changed");
    Json::CharReaderBuilder opts;
    Json::CharReaderBuilder::strictMode(&opts.settings_);
    opts["stackLimit"] = 28;
    std::unique_ptr<Json::CharReader> parser(opts.newCharReader());
    J envelope;
    std::string reason;
    need(parser->parse(raw.data(), raw.data() + raw.size(), &envelope, &reason),
         "invalid JSON");
    need(envelope.isObject() && envelope.size() == 2 &&
             envelope["schema"] == "unllm.standard-arguments/1" &&
             envelope["rows"].isArray() && envelope["rows"].size() <= 64,
         "invalid argument envelope");
    J rows(Json::arrayValue);
    for (const auto &row : envelope["rows"]) {
      need(row.isObject() && row.size() == 2 && row["id"].isString() &&
               row["id"].asString().size() <= 96 && row.isMember("arguments"),
           "invalid row");
      J out;
      out["id"] = row["id"];
      out["values"] = J(Json::arrayValue);
      out["values"].append(evaluate(row["arguments"]));
      rows.append(out);
    }
    J out;
    out["schema"] = "unllm.standard-results/1";
    out["rows"] = rows;
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    auto bytes = Json::writeString(writer, out);
    need(bytes.size() <= 1048576, "output size");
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
