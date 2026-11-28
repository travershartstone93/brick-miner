#pragma once

#include <cstdint>
#include <fstream>
#include <iterator>
#include <json/json.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace brick_miner {
namespace integer_input {
inline bool digit(char byte) { return byte >= '0' && byte <= '9'; }

// JsonCpp validates array structure. Constrain its number tokens to the
// integer spelling in the requested format before it decodes their values.
inline void check_tokens(const std::string &bytes) {
  for (std::size_t i = 0; i < bytes.size();) {
    const char byte = bytes[i++];
    if (byte == '[' || byte == ']' || byte == ',' || byte == ' ' ||
        byte == '\t' || byte == '\r' || byte == '\n')
      continue;
    if (byte != '-')
      --i;
    if (i == bytes.size() || !digit(bytes[i]))
      throw std::invalid_argument("Expected a JSON integer token");
    if (bytes[i++] == '0') {
      if (i < bytes.size() && digit(bytes[i]))
        throw std::invalid_argument("Leading zero in JSON integer token");
    } else {
      while (i < bytes.size() && digit(bytes[i]))
        ++i;
    }
  }
}
} // namespace integer_input

inline std::vector<std::int64_t> read_json_integer_array(const char *path) {
  std::ifstream file(path, std::ios::binary);
  if (!file)
    throw std::runtime_error("Cannot open JSON integer file");
  const std::string bytes((std::istreambuf_iterator<char>(file)),
                          std::istreambuf_iterator<char>());
  integer_input::check_tokens(bytes);
  std::istringstream input(bytes);
  Json::CharReaderBuilder builder;
  Json::CharReaderBuilder::strictMode(&builder.settings_);
  builder["skipBom"] = false;
  Json::Value array;
  if (!Json::parseFromStream(builder, input, &array, nullptr) || !array.isArray())
    throw std::invalid_argument("Expected one JSON integer array");
  std::vector<std::int64_t> result;
  result.reserve(array.size());
  for (const auto &value : array) {
    if ((value.type() != Json::intValue && value.type() != Json::uintValue) ||
        !value.isInt64())
      throw std::invalid_argument("Expected a signed 64-bit JSON integer");
    result.push_back(value.asInt64());
  }
  return result;
}
} // namespace brick_miner
