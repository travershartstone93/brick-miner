#include BRICK_HEADER
#include <cstdint>
#include <iostream>
#include <json/json.h>
#include <string>
#include <type_traits>
#include <vector>

using Input = std::vector<BRICK_ELEMENT>;
using Output = std::vector<std::int64_t>;
constexpr Output (*call)(const Input &) = &BRICK_CALL;

template <class T>
bool append_checked(std::vector<T> &records, const Json::Value &value) {
  if constexpr (std::is_same_v<T, std::int64_t>) {
    if ((value.type() != Json::intValue && value.type() != Json::uintValue) ||
        !value.isInt64())
      return false;
    records.push_back(value.asInt64());
  } else {
    static_assert(std::is_same_v<T, std::string>);
    if (!value.isString())
      return false;
    records.push_back(value.asString());
  }
  return true;
}

int main() {
  Json::Value inputs;
  if (!(std::cin >> inputs) || !inputs.isArray())
    return 2;
  Json::Value observations(Json::arrayValue);
  for (const auto &set : inputs) {
    if (!set.isArray())
      return 2;
    Input input;
    for (const auto &value : set)
      if (!append_checked(input, value))
        return 2;
    Json::Value numbers(Json::arrayValue);
    for (auto value : call(input))
      numbers.append(Json::Int64(value));
    observations.append(numbers);
  }
  std::cout << observations;
}
