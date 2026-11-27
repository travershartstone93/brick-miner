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
  using Reader = std::vector<std::string> (*)(const char *);
  static_assert(std::is_same_v<decltype(&bricks::keys), Reader>);
  if (argc != 2)
    return 2;
  Json::Value result(Json::arrayValue);
  for (const auto &key : bricks::keys(argv[1]))
    result.append(key);
  print(result);
  return 0;
} catch (const std::invalid_argument &error) {
  return error_result("invalid_argument", error);
} catch (const std::runtime_error &error) {
  return error_result("runtime_error", error);
}
