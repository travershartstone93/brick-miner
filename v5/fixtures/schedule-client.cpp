#include "dependency_waves.hpp"
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <type_traits>

namespace {
void print(const Json::Value &value) {
  Json::StreamWriterBuilder writer;
  writer["indentation"] = "";
  std::cout << Json::writeString(writer, value) << '\n';
}
} // namespace

int main(int argc, char **argv) try {
  using Waves = std::vector<std::vector<std::string>>;
  using Scheduler = Waves (*)(const unllm::Prerequisites &);
  static_assert(std::is_same_v<decltype(&unllm::dependency_waves), Scheduler>);
  if (argc != 2)
    return 2;
  std::ifstream file(argv[1], std::ios::binary);
  Json::Value value;
  file >> value;
  unllm::Prerequisites graph;
  for (const auto &name : value.getMemberNames()) {
    auto &dependencies = graph[name];
    for (const auto &item : value[name])
      dependencies.insert(item.asString());
  }
  const auto original = graph;
  const auto waves = unllm::dependency_waves(graph);
  if (graph != original)
    return 2;
  Json::Value result(Json::arrayValue);
  for (const auto &group : waves) {
    Json::Value ready(Json::arrayValue);
    for (const auto &name : group)
      ready.append(name);
    result.append(ready);
  }
  print(result);
  return 0;
} catch (const std::invalid_argument &error) {
  Json::Value failure;
  failure["type"] = "invalid_argument";
  failure["message"] = error.what();
  print(failure);
  return 1;
}
