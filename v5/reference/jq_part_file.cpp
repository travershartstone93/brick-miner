#include <QFile>
#include <QSaveFile>
#include <array>
#include <cmath>
#include <jq.h>
#include <json/json.h>
#include <memory>
#include <string>

extern "C" jv unllm_jv_apply(jv *);
extern "C" unsigned unllm_jv_arity();

namespace {
bool bounded(const Json::Value &value, unsigned depth, unsigned &nodes) {
  if (depth > 12 || ++nodes > 256)
    return false;
  if (value.isNumeric())
    return std::abs(value.asDouble()) <= 4096;
  if (value.isString())
    return value.asString().size() <= 1024;
  for (auto i = value.begin(); i != value.end(); ++i) {
    if (value.isObject() && i.name().size() > 1024)
      return false;
    if (!bounded(*i, depth + 1, nodes))
      return false;
  }
  return true;
}
} // namespace

extern "C" __attribute__((visibility("default"))) int
unllm_json_file_1(const char *input_path, const char *output_path) {
  QFile input(QString::fromLocal8Bit(input_path));
  if (!input.open(QIODevice::ReadOnly))
    return 1;
  const auto bytes = input.read(4097);
  if (input.error() != QFileDevice::NoError)
    return 1;
  if (!input.atEnd() || bytes.size() > 4096)
    return 2;
  Json::CharReaderBuilder reader;
  Json::CharReaderBuilder::strictMode(&reader.settings_);
  reader["skipBom"] = false;
  reader["stackLimit"] = 24;
  Json::Value parsed;
  std::string diagnostic;
  try {
    std::unique_ptr<Json::CharReader> parser(reader.newCharReader());
    if (!parser->parse(bytes.constData(), bytes.constData() + bytes.size(),
                       &parsed, &diagnostic))
      return 2;
  } catch (const Json::Exception &) {
    return 2;
  }
  const auto count = unllm_jv_arity();
  unsigned nodes = 0;
  if (!parsed.isObject() || parsed.size() != 2 || !parsed.isMember("input") ||
      !parsed["arguments"].isArray() || count == 0 || count > 3 ||
      parsed["arguments"].size() != count - 1 || !bounded(parsed, 0, nodes))
    return 2;
  // Parse the original bytes with the donor library to preserve object
  // iteration order.
  jv record = jv_parse_sized(bytes.constData(), static_cast<int>(bytes.size()));
  if (!jv_is_valid(record)) {
    jv_free(record);
    return 2;
  }
  jv args = jv_object_get(jv_copy(record), jv_string("arguments"));
  std::array<jv, 3> values{};
  values[0] = jv_object_get(record, jv_string("input"));
  for (unsigned i = 1; i < count; ++i)
    values[i] = jv_array_get(jv_copy(args), static_cast<int>(i - 1));
  jv_free(args);
  jv value = unllm_jv_apply(
      values.data()); // The selected callback owns each supplied argument.
  if (!jv_is_valid(value)) {
    jv_free(value);
    return 2;
  }
  jv encoded = jv_dump_string(value, 0);
  if (jv_get_kind(encoded) != JV_KIND_STRING) {
    jv_free(encoded);
    return 2;
  }
  const int length = jv_string_length_bytes(jv_copy(encoded));
  if (length < 0 || length > 65535) {
    jv_free(encoded);
    return 2;
  }
  QSaveFile output(QString::fromLocal8Bit(output_path));
  output.setDirectWriteFallback(false);
  const bool complete =
      output.open(QIODevice::WriteOnly) &&
      output.write(jv_string_value(encoded), length) == length &&
      output.write("\n", 1) == 1;
  jv_free(encoded);
  if (!complete) {
    output.cancelWriting();
    return 1;
  }
  return output.commit() ? 0 : 1;
}

int main(int argc, char **argv) {
  return argc == 3 ? unllm_json_file_1(argv[1], argv[2]) : 1;
}
