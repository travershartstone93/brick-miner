#include "text_ops.hpp"
#include <algorithm>
#include <iostream>
#include <json/json.h>
#include <regex>
#include <type_traits>

namespace {
bool contains(const std::string &record, const std::string &needle) {
  return needle.empty() ||
         std::search(record.begin(), record.end(), needle.begin(), needle.end()) != record.end();
}

std::string fold_ascii(std::string text) {
  for (auto &ch : text)
    if (ch >= 'A' && ch <= 'Z')
      ch = char(ch - 'A' + 'a');
  return text;
}
} // namespace

int main() {
  static_assert(std::is_same_v<decltype(&bricks::contains_text),
                               bricks::Strings (*)(const bricks::Strings &,
                                                   const std::string &)>);
  Json::Value spec, report(Json::objectValue);
  std::cin >> spec;
  for (const auto &test : spec["cases"]) {
    bricks::Strings records;
    for (const auto &record : test["records"])
      records.push_back(record.asString());
    const auto before = records;
    const auto needle = test["needle"].asString();
    Json::Value oracle(Json::arrayValue), observed(Json::arrayValue);
    for (const auto &record : before)
      if (contains(record, needle))
        oracle.append(record);
    for (const auto &record : bricks::contains_text(records, needle))
      observed.append(record);
    const auto name = test["name"].asString();
    if (observed != oracle || oracle != test["expected"] || records != before) {
      std::cerr << "substring expectation failed for " << name << '\n';
      return 1;
    }
    report["cases"][name] = observed;
    if (name != "literal-metacharacter")
      continue;

    const std::regex pattern(needle);
    auto &controls = report["controls"];
    for (const char *key : {"prefix", "regex", "fold_case"})
      controls[key] = Json::Value(Json::arrayValue);
    for (const auto &record : before) {
      if (record.compare(0, needle.size(), needle) == 0)
        controls["prefix"].append(record);
      if (std::regex_search(record, pattern))
        controls["regex"].append(record);
      if (contains(fold_ascii(record), fold_ascii(needle)))
        controls["fold_case"].append(record);
    }
    for (const auto &alternative : controls)
      if (alternative == observed) {
        std::cerr << "literal fixture did not distinguish an alternative\n";
        return 1;
      }
  }
  if (report["controls"].size() != 3)
    return 1;
  std::cout << report;
}
