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
  using Reader = bricks::NamedLists (*)(const char *);
  static_assert(std::is_same_v<decltype(&bricks::named<bricks::NamedLists>), Reader>);
  if (argc != 2)
    return 2;
  const auto lists = bricks::named<bricks::NamedLists>(argv[1]);
  Json::Value result(Json::objectValue);
  for (const auto &[name, items] : lists) {
    auto &values = result[name];
    values = Json::Value(Json::arrayValue);
    for (const auto &item : items)
      values.append(item);
  }
  print(result);
  return 0;
} catch (const std::invalid_argument &error) {
  return error_result("invalid_argument", error);
} catch (const std::runtime_error &error) {
  return error_result("runtime_error", error);
}
