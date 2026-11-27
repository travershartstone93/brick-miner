#include "text_ops.hpp"
#include <algorithm>
#include <iostream>
#include <json/json.h>
#include <limits>
#include <set>
#include <stdexcept>
#include <type_traits>

namespace {
using J = Json::Value;
using Strings = bricks::Strings;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

Strings records(const J &values) {
  Strings result;
  for (const auto &value : values)
    result.push_back(value.asString());
  return result;
}

J encode(const Strings &values) {
  J result(Json::arrayValue);
  for (const auto &value : values)
    result.append(value);
  return result;
}

std::size_t count(const J &test) {
  const auto &value = test["count"];
  require(value.isUInt64() &&
              value.asUInt64() <= std::numeric_limits<std::size_t>::max(),
          "Fixture count is outside the native argument range");
  return static_cast<std::size_t>(value.asUInt64());
}

Strings reference(const Strings &input, std::size_t n) {
  Strings backwards;
  for (auto it = input.rbegin(); it != input.rend() && backwards.size() < n; ++it)
    backwards.push_back(*it);
  return Strings(backwards.rbegin(), backwards.rend());
}

Strings newest_distinct(const Strings &input, std::size_t n) {
  Strings newest;
  std::set<std::string> seen;
  for (auto it = input.rbegin(); it != input.rend() && newest.size() < n; ++it)
    if (seen.insert(*it).second)
      newest.push_back(*it);
  return newest;
}
} // namespace

int main() try {
  using Suffix = Strings (*)(Strings, std::size_t);
  static_assert(std::is_same_v<decltype(&bricks::take_last), Suffix>);

  J fixture, report;
  std::cin >> fixture;
  report["size_t_bits"] = std::numeric_limits<std::size_t>::digits;
  const auto &tests = fixture["cases"];
  for (const auto &test : tests) {
    const auto name = test["name"].asString();
    const auto input = records(test["records"]);
    const auto n = count(test);
    const auto expected = reference(input, n);
    auto actual = bricks::take_last(input, n);
    require(actual == expected && encode(actual) == test["expected"],
            "Unexpected suffix for " + name);
    report["cases"][name] = encode(actual);
    if (!actual.empty())
      actual.front().assign("changed returned value");
    require(encode(input) == test["records"] && bricks::take_last(input, n) == expected,
            "Suffix did not repeat with independent values for " + name);
  }
  for (const auto &control : fixture["controls"]) {
    const auto witness = std::find_if(tests.begin(), tests.end(), [&](const J &test) {
      return test["name"] == control["witness"];
    });
    require(witness != tests.end(), "Missing suffix control witness");
    const auto name = control["name"].asString();
    auto input = records((*witness)["records"]);
    const auto n = count(*witness);
    Strings alternative;
    if (name == "prefix-instead-of-suffix") {
      alternative = bricks::take_first(input, n);
    } else if (name == "drop-empty-before-selection") {
      input.erase(std::remove(input.begin(), input.end(), ""), input.end());
      alternative = reference(input, n);
    } else if (name == "newest-distinct-instead-of-raw-suffix") {
      alternative = newest_distinct(input, n);
    } else {
      throw std::runtime_error("Unknown suffix control: " + name);
    }
    require(encode(alternative) != (*witness)["expected"],
            "Indistinguishable suffix control: " + name);
    report["controls"][name] = encode(alternative);
  }
  std::cout << report << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
