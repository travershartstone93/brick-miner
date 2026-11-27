#include "path_ops.hpp"
#include <iostream>
#include <json/json.h>
#include <type_traits>

namespace {
using Paths = std::vector<std::string>;
static_assert(
    std::is_same_v<decltype(&bricks::basename), Paths (*)(const Paths &)>);

Json::Value values(const Paths &paths) {
  Json::Value out(Json::arrayValue);
  for (const auto &path : paths)
    out.append(path);
  return out;
}

std::string reference_leaf(const std::string &text) {
  const auto slash = text.rfind('/');
  return slash == text.npos ? text : text.substr(slash + 1);
}
} // namespace

int main() {
  Json::Value spec, report(Json::objectValue);
  if (!(std::cin >> spec) || !spec["cases"].isArray())
    return 2;
  for (const auto &test : spec["cases"]) {
    Paths paths;
    for (const auto &record : test["records"])
      paths.push_back(record.asString());
    Paths expected;
    for (const auto &text : paths)
      expected.push_back(reference_leaf(text));
    const auto actual = bricks::basename(paths);
    if (actual != expected || values(actual) != test["expected"] ||
        values(paths) != test["records"])
      return 1;
    report["cases"][test["name"].asString()] = values(actual);
  }

  unsigned trials = 0;
  for (std::string prefix : {"", "./", "../", "/x/", "x//", "x/./", "//"})
    for (std::string leaf : {"leaf", ".hidden", "..", "a b", "ü"}) {
      const auto path = prefix + leaf;
      const Paths input{path, path + "/", path};
      if (bricks::basename(input) != Paths{leaf, "", leaf})
        return 1;
      ++trials;
    }
  report["constructed_triples"] = trials;
  std::cout << report;
}
