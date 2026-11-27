#include "structure.hpp"
#include <iostream>
#include <json/json.h>
#include <stdexcept>

namespace {
void print(const Json::Value &value) {
  Json::StreamWriterBuilder writer;
  writer["indentation"] = "";
  std::cout << Json::writeString(writer, value) << '\n';
}
} // namespace

int main(int argc, char **argv) try {
  if (argc != 2)
    return 2;
  Json::Value result(Json::arrayValue);
  for (const auto &group : bricks::groups(argv[1])) {
    Json::Value strings(Json::arrayValue);
    for (const auto &text : group)
      strings.append(text);
    result.append(strings);
  }
  print(result);
  return 0;
} catch (const std::invalid_argument &error) {
  Json::Value result;
  result["type"] = "invalid_argument";
  result["message"] = error.what();
  print(result);
  return 1;
} catch (const std::runtime_error &error) {
  Json::Value result;
  result["type"] = "runtime_error";
  result["message"] = error.what();
  print(result);
  return 1;
}
