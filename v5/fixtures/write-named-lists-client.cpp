#include "structure.hpp"
#include <QByteArray>
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <type_traits>

namespace {
std::string from_hex(const std::string &text) {
  const auto hex = QByteArray::fromStdString(text);
  const auto bytes = QByteArray::fromHex(hex);
  if (bytes.toHex() != hex)
    throw std::invalid_argument("Malformed hexadecimal fixture");
  return bytes.toStdString();
}
}

int main(int argc, char **argv) try {
  using Writer = void (*)(const bricks::NamedLists &, const char *);
  static_assert(std::is_same_v<decltype(&bricks::save_named<bricks::NamedLists>), Writer>);
  if (argc != 3)
    return 2;
  std::ifstream input(argv[1], std::ios::binary);
  Json::Value value;
  input >> value;
  const bool hex_fixture = value.isArray() && value.size() == 1;
  const auto &entries = hex_fixture ? value[0u] : value;
  if (!entries.isObject())
    return 2;
  bricks::NamedLists decoded;
  for (const auto &key : entries.getMemberNames()) {
    const auto &items = entries[key];
    if (!items.isArray())
      return 2;
    auto &list = decoded[hex_fixture ? from_hex(key) : key];
    for (const auto &record : items) {
      if (!record.isString())
        return 2;
      const auto text = record.asString();
      list.push_back(hex_fixture ? from_hex(text) : text);
    }
  }
  const auto before = decoded;
  bricks::save_named(decoded, argv[2]);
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
