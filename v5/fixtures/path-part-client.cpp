#include BRICK_HEADER
#include <iostream>
#include <json/json.h>
#include <stdexcept>
#include <type_traits>

using Records = std::vector<std::string>;
static_assert(std::is_same_v<decltype(&BRICK_CALL), Records (*)(const Records &)> ||
              std::is_same_v<decltype(&BRICK_CALL), Records (*)(Records)>);

std::string decode_bytes(const Json::Value &record) {
  std::string result;
  for (const auto &byte : record) {
    if (!byte.isUInt() || byte.asUInt() > 255)
      throw std::invalid_argument("expected an unsigned byte");
    result.push_back(static_cast<char>(byte.asUInt()));
  }
  return result;
}

Json::Value encode_bytes(const std::string &record) {
  Json::Value result(Json::arrayValue);
  for (unsigned char byte : record)
    result.append(static_cast<unsigned>(byte));
  return result;
}

int main() {
  Json::Value cases;
  if (!(std::cin >> cases) || !cases.isArray())
    return 2;
  Json::Value observed(Json::arrayValue);
  for (const auto &test : cases) {
    if (!test.isArray())
      return 2;
    const bool binary = !test.empty() && test[0u].isArray();
    Records input;
    for (const auto &record : test) {
      if (binary ? !record.isArray() : !record.isString())
        return 2;
      input.push_back(binary ? decode_bytes(record) : record.asString());
    }
    const auto original = input;
    const auto output = BRICK_CALL(input);
    if (input != original)
      return 2;
#ifdef BRICK_INVOLUTION
    if (BRICK_CALL(output) != original)
      return 2;
#endif
    auto &result = observed.append(Json::Value(Json::arrayValue));
    for (const auto &record : output)
      result.append(binary ? encode_bytes(record) : Json::Value(record));
  }
  std::cout << observed;
}
