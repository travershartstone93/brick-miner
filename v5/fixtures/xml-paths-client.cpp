#include "structure.hpp"
#include <iostream>
#include <json/json.h>
#include <stdexcept>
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
  static_assert(std::is_same_v<decltype(&bricks::xml_paths), Reader>);
  if (argc != 2)
    return 2;
  Json::Value xpath;
  if (!(std::cin >> xpath) || !xpath.isString())
    return 2;
  Json::Value paths(Json::arrayValue);
  for (const auto &path : bricks::xml_paths(argv[1], xpath.asString()))
    paths.append(path);
  print(paths);
  return 0;
} catch (const pugi::xpath_exception &error) {
  return error_result("xpath_exception", error);
} catch (const std::invalid_argument &error) {
  return error_result("invalid_argument", error);
}
