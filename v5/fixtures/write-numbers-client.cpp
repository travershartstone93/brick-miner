#include "json_sequence.hpp"
#include <charconv>
#include <climits>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string_view>
#include <vector>

using Numbers = std::vector<std::int64_t>;
static_assert(std::is_same_v<decltype(&unllm::write_json_sequence<Numbers>),
                             void (*)(const char *, const Numbers &)>);
static_assert(CHAR_BIT == 8 && std::numeric_limits<std::int64_t>::digits == 63);

int main(int argc, char **argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--int64") {
    std::cout << "{\"bits\":64,\"min\":" << std::numeric_limits<std::int64_t>::min()
              << ",\"max\":" << std::numeric_limits<std::int64_t>::max() << '}';
    return 0;
  }
  if (argc < 2)
    return 2;
  Numbers values;
  for (int i = 2; i < argc; ++i) {
    const std::string_view text(argv[i]);
    const auto end = text.data() + text.size();
    std::int64_t value;
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end)
      return 2;
    values.push_back(value);
  }
  try {
    unllm::write_json_sequence(argv[1], values);
  } catch (const std::ios_base::failure &) {
    std::cout << "ios_base::failure";
    return 1;
  }
}
