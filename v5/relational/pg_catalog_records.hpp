#pragma once

#include "common.hpp"
#include <regex>
#include <sstream>
#include <vector>

namespace miner::postgres {

inline std::vector<J> catalog_records(const std::string &source) {
  std::vector<J> records;
  std::istringstream input(source);
  std::string entry;
  unsigned line = 0, first = 0;
  static const std::regex field(
      R"(\b([a-z_][a-z_0-9]*)\s*=>\s*'((?:[^'\\]|\\.)*)')");
  static const std::regex end_record(R"(\}\s*,?\s*$)");

  for (std::string text; std::getline(input, text);) {
    ++line;
    if (text.starts_with("#"))
      continue;
    if (text.starts_with("{")) {
      first = line;
      entry.clear();
    }
    if (!first)
      continue;
    entry += text + "\n";
    if (!std::regex_search(text, end_record))
      continue;
    J record = object({{"line", first}});
    for (std::sregex_iterator it(entry.begin(), entry.end(), field), end;
         it != end; ++it)
      record[(*it)[1]] = (*it)[2].str();
    if (record["oid"].isString())
      records.push_back(std::move(record));
    first = 0;
  }
  return records;
}

} // namespace miner::postgres
