#include FILE_VALUE_HEADER
#include <json/json.h>
#include <iostream>
#include <stdexcept>

int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    Json::Value result(Json::arrayValue);
    for (const auto &record : FILE_VALUE_READ(argv[1]))
      result.append(Json::Value(record));
    std::cout << result;
    return 0;
  } catch (const std::invalid_argument &error) {
    Json::Value failure(Json::objectValue);
    failure["type"] = "invalid_argument";
    failure["message"] = error.what();
    std::cout << failure;
  } catch (const std::runtime_error &error) {
    Json::Value failure(Json::objectValue);
    failure["type"] = "runtime_error";
    failure["message"] = error.what();
    std::cout << failure;
  }
  return 1;
}
