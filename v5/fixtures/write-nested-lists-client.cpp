#include "structure.hpp"
#include <QByteArray>
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <type_traits>

int main(int argc, char **argv) try {
  using Writer = void (*)(const bricks::Groups &, const char *);
  static_assert(std::is_same_v<decltype(&bricks::save_groups), Writer>);
  if (argc != 3)
    return 2;
  std::ifstream input(argv[1], std::ios::binary);
  Json::Value value;
  input >> value;
  const bool hex_fixture = value.isObject();
  const auto &groups = hex_fixture ? value["bytes"] : value;
  bricks::Groups decoded;
  for (const auto &group : groups) {
    auto &members = decoded.emplace_back();
    for (const auto &record : group) {
      auto text = record.asString();
      if (hex_fixture) {
        auto hex = QByteArray::fromStdString(text);
        auto bytes = QByteArray::fromHex(hex);
        if (bytes.toHex() != hex)
          return 2;
        text = bytes.toStdString();
      }
      members.push_back(text);
    }
  }
  const auto before = decoded;
  bricks::save_groups(decoded, argv[2]);
  return decoded == before ? 0 : 2;
} catch (const std::runtime_error &error) {
  Json::Value result;
  result["type"] = "runtime_error";
  result["message"] = error.what();
  Json::StreamWriterBuilder writer;
  writer["indentation"] = "";
  std::cout << Json::writeString(writer, result) << '\n';
  return 1;
}
