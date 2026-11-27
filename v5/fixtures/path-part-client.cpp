#include BRICK_HEADER
#include <iostream>
#include <json/json.h>
#include <type_traits>

using Records = std::vector<std::string>;
static_assert(std::is_same_v<decltype(&BRICK_CALL), Records (*)(const Records &)> ||
              std::is_same_v<decltype(&BRICK_CALL), Records (*)(Records)>);

int main() {
  Json::Value cases;
  if (!(std::cin >> cases) || !cases.isArray())
    return 2;
  Json::Value observed(Json::arrayValue);
  for (const auto &test : cases) {
    if (!test.isArray())
      return 2;
    Records input;
    for (const auto &record : test) {
      if (!record.isString())
        return 2;
      input.push_back(record.asString());
    }
    auto &result = observed.append(Json::Value(Json::arrayValue));
    for (const auto &record : BRICK_CALL(input))
      result.append(record);
  }
  std::cout << observed;
}
