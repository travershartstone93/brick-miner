#include "typed_row_trial_v1.hpp"
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
std::string quoted(std::string_view value) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result = "\"";
  for (unsigned char ch : value) {
    if (ch == '"' || ch == '\\') {
      result += '\\';
      result += static_cast<char>(ch);
    } else if (ch < 0x20) {
      result += "\\u00";
      result += digits[ch >> 4];
      result += digits[ch & 15];
    } else {
      result += static_cast<char>(ch);
    }
  }
  return result + '"';
}
}

int main(int argc, char **argv) try {
  if (argc < 4 || argc > 19)
    return 2;
  const std::vector<std::string> columns(argv + 3, argv + argc);
  std::string result = "[";
  std::int64_t visited = 0;
  unllm_row_trial_v1::read_projection(argv[1],argv[2],columns)(
      [&](std::int64_t position, const unllm_row_trial_v1::Fields &row) {
    if (position != ++visited || row.size() != columns.size())
      throw std::runtime_error("Invalid visit number or row width");
    if (visited > 1)
      result += ',';
    result += '[';
    for (std::size_t index = 0; index < row.size(); ++index) {
      if (index)
        result += ',';
      const auto &cell = row[index];
      if (const auto *number = std::get_if<std::int64_t>(&cell))
        result += "{\"type\":\"int64\",\"value\":" + quoted(std::to_string(*number)) + '}';
      else if (const auto *value = std::get_if<std::string>(&cell))
        result += "{\"type\":\"text\",\"value\":" + quoted(*value) + '}';
      else
        result += "{\"type\":\"null\"}";
      if (result.size() > 1024 * 1024)
        throw std::runtime_error("Trace exceeded its output bound");
    }
    result += ']';
  });
  result += "]\n";
  std::cout << result;
  return std::cout ? 0 : 1;
} catch (const std::exception &error) {
  std::fprintf(stderr,"%s\n",error.what());
  return 1;
}
