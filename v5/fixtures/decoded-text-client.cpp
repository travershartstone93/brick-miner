#include "text_ops.hpp"
#include <iostream>
#include <json/json.h>
#include <type_traits>

static_assert(std::is_same_v<decltype(&bricks::decoded_lines),
                             bricks::Strings (*)(const brick_data::ByteFile &)>);

int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  auto owner = std::make_shared<const std::string>(argv[1]);
  const std::weak_ptr<const std::string> witness = owner;
  try {
    const auto records = bricks::decoded_lines(owner);
    owner.reset();
    if (!witness.expired())
      return 2;
    constexpr char digits[] = "0123456789abcdef";
    Json::Value observed(Json::arrayValue);
    for (const auto &record : records) {
      std::string hex;
      for (unsigned char byte : record) {
        hex.push_back(digits[byte >> 4]);
        hex.push_back(digits[byte & 15]);
      }
      observed.append(hex);
    }
    std::cout << observed;
  } catch (const std::runtime_error &e) {
    Json::Value failure(Json::objectValue);
    failure["type"] = "runtime_error";
    failure["message"] = e.what();
    std::cout << failure;
    return 1;
  }
}
