#include "miner_reachable_nodes.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using J = Json::Value;
using Strings = std::vector<std::string>;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

Strings call(const J &trial, int &visits) {
  brick_data::Rows input = [&](const brick_data::Visitor &visit) {
    ++visits;
    for (const auto &row : trial["rows"]) {
      brick_data::Fields fields;
      for (const auto &field : row[1])
        fields.push_back(field.asString());
      visit(row[0].asInt64(), fields);
    }
  };
  const auto &args = trial["parameters"];
  return brick_miner::shared::reachable_nodes(
      input, args["from_column"].asUInt64(), args["to_column"].asUInt64(),
      args["seed"].asString());
}

Strings expected(const J &trial, std::string_view alternative = {}) {
  const auto &args = trial["parameters"];
  auto from = args["from_column"].asUInt();
  auto to = args["to_column"].asUInt();
  if (alternative == "swap_columns")
    std::swap(from, to);
  std::map<std::string, Strings> edges;
  for (const auto &row : trial["rows"]) {
    const auto &fields = row[1];
    require(std::max(from, to) < fields.size(), "invalid reference edge");
    edges[fields[from].asString()].push_back(fields[to].asString());
  }

  const auto seed = args["seed"].asString();
  std::set<std::string> visited{seed};
  Strings frontier{seed};
  for (std::size_t i = 0; i < frontier.size(); ++i) {
    const auto next = edges.find(frontier[i]);
    if (next != edges.end())
      for (const auto &target : next->second)
        if (visited.insert(target).second)
          frontier.push_back(target);
    if (alternative == "one_hop")
      break;
  }
  if (alternative != "keep_seed")
    frontier.erase(frontier.begin());
  if (alternative != "discovery_order")
    std::sort(frontier.begin(), frontier.end());
  return frontier;
}

J array(const Strings &values) {
  J result(Json::arrayValue);
  for (const auto &value : values)
    result.append(value);
  return result;
}

std::string failed(const J &trial) {
  const auto message = trial["error"].asString();
  const auto name = trial["name"].asString();
  int visits = 0;
  try {
    call(trial, visits);
  } catch (const std::invalid_argument &e) {
    require(message == "invalid_argument" && visits == 0,
            "unexpected selector failure: " + name);
    return e.what();
  } catch (const std::runtime_error &e) {
    require(message != "invalid_argument" && visits == 1 &&
                std::string(e.what()).find(message) != std::string::npos,
            "unexpected input failure for " + name + ": " + e.what());
    return e.what();
  }
  throw std::runtime_error("invalid graph delivered a result: " + name);
}
} // namespace

int main(int argc, char **argv) try {
  require(argc == 2, "fixture path required");
  std::ifstream file(argv[1]);
  J spec, report;
  file >> spec;
  const auto &direct = spec["direct"];
  for (const auto &trial : direct) {
    const auto name = trial["name"].asString();
    const auto want = expected(trial);
    int visits = 0;
    const auto actual = call(trial, visits);
    require(actual == want && visits == 1 &&
                call(trial, visits) == want && visits == 2,
            "incorrect repeated reachable-node list: " + name);
    report["nodes"][name] = array(actual);
  }
  for (const auto &trial : spec["errors"]) {
    const auto error = failed(trial);
    require(failed(trial) == error, "reachability failure did not reproduce");
    report["errors"][trial["name"].asString()] = error;
  }
  for (const auto &control : spec["controls"]) {
    const auto witness = std::find_if(direct.begin(), direct.end(), [&](const J &trial) {
      return trial["name"] == control["witness"];
    });
    const auto name = control["name"].asString();
    require(witness != direct.end(), "missing reachability control witness: " + name);
    const auto wrong = array(expected(*witness, control["alternative"].asString()));
    require(wrong != report["nodes"][(*witness)["name"].asString()],
            "graph does not distinguish alternative: " + name);
    report["controls"][name] = wrong;
  }
  Json::StreamWriterBuilder writer;
  std::cout << Json::writeString(writer, report) << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
