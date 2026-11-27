#include "text_ops.hpp"
#include <iostream>
#include <json/json.h>
#include <type_traits>

namespace {
using Layers = brick_data::Layers;
static_assert(std::is_same_v<decltype(&bricks::reversed<Layers>), Layers (*)(Layers)>);

Layers decode(const Json::Value &input) {
  if (!input.isArray())
    throw std::invalid_argument("Expected fixture groups");
  Layers groups;
  for (const auto &row : input) {
    if (!row.isArray())
      throw std::invalid_argument("Expected fixture group");
    auto &group = groups.emplace_back();
    for (const auto &member : row) {
      if (!member.isString())
        throw std::invalid_argument("Expected fixture record");
      group.push_back(member.asString());
    }
  }
  return groups;
}

Layers observe(Layers &input) {
  const auto before = input;
  const auto out = bricks::reversed(input);
  if (input != before || out.size() != before.size() || bricks::reversed(out) != before)
    throw std::runtime_error("Value, size or double-reversal invariant failed");
  for (std::size_t i = 0; i < out.size(); ++i)
    if (out[i] != before[before.size() - 1 - i])
      throw std::runtime_error("Outer positional oracle disagrees");
  return out;
}

struct Counts {
  unsigned cases = 0;
  unsigned identity_rejected = 0;
  unsigned inner_reversal_rejected = 0;
};

void visit(const Layers &alphabet, Layers &input, Counts &counts) {
  const auto out = observe(input);
  auto inner_reversed = out;
  for (auto &group : inner_reversed)
    std::reverse(group.begin(), group.end());
  ++counts.cases;
  counts.identity_rejected += out != input;
  counts.inner_reversal_rejected += out != inner_reversed;
  if (input.size() == 4)
    return;
  for (const auto &group : alphabet) {
    input.push_back(group);
    visit(alphabet, input, counts);
    input.pop_back();
  }
}
} // namespace

int main() try {
  Json::Value fixtures, receipt;
  if (!(std::cin >> fixtures) || !fixtures.isArray())
    return 2;
  auto &fixed = receipt["fixed"];
  fixed = Json::Value(Json::arrayValue);
  for (const auto &test : fixtures) {
    auto input = decode(test["input"]);
    if (observe(input) != decode(test["expected"]))
      throw std::runtime_error("Frozen fixture differed: " + test["name"].asString());
    fixed.append(test["name"]);
  }
  const Layers alphabet{{}, {""}, {"head", "head", "tail"},
                        {std::string("a\0b", 3), std::string(1, char(0xff)), "stop"}};
  Layers input;
  Counts counts;
  visit(alphabet, input, counts);
  receipt["finite_cases"] = counts.cases;
  receipt["identity_rejected"] = counts.identity_rejected;
  receipt["inner_reversal_rejected"] = counts.inner_reversal_rejected;
  std::cout << receipt;
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
