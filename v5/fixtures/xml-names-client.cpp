#include "structure.hpp"
#include <iostream>
#include <json/json.h>
#include <type_traits>

namespace {
void print(const Json::Value &value) {
  Json::StreamWriterBuilder writer;
  writer["indentation"] = "";
  std::cout << Json::writeString(writer, value) << '\n';
}
int error_result(const char *type, const std::exception &error) {
  Json::Value result;
  result["type"] = type;
  result["message"] = error.what();
  print(result);
  return 1;
}
} // namespace

int main(int argc, char **argv) try {
  using Reader = std::vector<std::string> (*)(const char *, const std::string &);
  static_assert(std::is_same_v<decltype(&bricks::xml_names), Reader>);
  if (argc != 2)
    return 2;
  Json::Value xpath;
  if (!(std::cin >> xpath) || !xpath.isString())
    return 2;
  Json::Value result(Json::arrayValue);
  for (const auto &name : bricks::xml_names(argv[1], xpath.asString()))
    result.append(name);
  print(result);
  return 0;
} catch (const pugi::xpath_exception &error) {
  return error_result("xpath_exception", error);
} catch (const std::runtime_error &error) {
  return error_result("runtime_error", error);
}
