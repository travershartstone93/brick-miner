#include "miner_graph_witnesses.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <map>
#include <set>
#include <vector>
#include <stdexcept>

namespace {
using J = Json::Value;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

brick_data::Rows prepare(const J &input, const J &parameters, int &visits) {
  auto rows = [&input, &visits](const brick_data::Visitor &visit) {
    ++visits;
    for (const auto &row : input) {
      brick_data::Fields fields;
      for (const auto &field : row[1])
        fields.push_back(field.asString());
      visit(row[0].asInt64(), fields);
    }
  };
  return brick_miner::shared::graph_witnesses(
      rows, parameters["source"].asUInt64(), parameters["target"].asUInt64(),
      parameters["length"].asString());
}

J observe(const brick_data::Rows &rows) {
  J result(Json::arrayValue);
  rows([&](std::int64_t position, const brick_data::Fields &fields) {
    J cells(Json::arrayValue);
    for (const auto &field : fields)
      cells.append(field);
    J row(Json::arrayValue);
    row.append(Json::Int64(position));
    row.append(cells);
    result.append(row);
  });
  return result;
}

using Neighbors = std::set<std::string>;
using Graph = std::map<std::string, Neighbors>;

Neighbors endpoints(const Graph &edges, const std::string &hop,
                    const std::string &length) {
  Neighbors reached{hop};
  if (length == "closure") {
    std::vector<std::string> queue{hop};
    for (std::size_t next = 0; next < queue.size(); ++next) {
      const auto edge = edges.find(queue[next]);
      if (edge != edges.end())
        for (const auto &dest : edge->second)
          if (reached.insert(dest).second)
            queue.push_back(dest);
    }
    return reached;
  }

  const auto steps = std::stoul(length);
  require(steps >= 1 && steps <= 3, "exact-length fixture outside the reference bound");
  for (unsigned long depth = 1; depth < steps; ++depth) {
    Neighbors next;
    for (const auto &end : reached) {
      const auto edge = edges.find(end);
      if (edge != edges.end())
        next.insert(edge->second.begin(), edge->second.end());
    }
    reached = std::move(next);
  }
  return reached;
}

J expected(const J &input, const J &parameters) {
  Graph edges;
  const auto source = parameters["source"].asUInt();
  const auto target = parameters["target"].asUInt();
  const auto length = parameters["length"].asString();
  for (const auto &row : input) {
    const auto &fields = row[1];
    require(source < fields.size() && target < fields.size(), "invalid reference edge");
    edges[fields[source].asString()].insert(fields[target].asString());
  }
  J result(Json::arrayValue);
  for (const auto &[start, neighbors] : edges)
    for (const auto &hop : neighbors)
      for (const auto &dest : endpoints(edges, hop, length)) {
        J fields(Json::arrayValue), row(Json::arrayValue);
        fields.append(start);
        fields.append(hop);
        fields.append(dest);
        fields.append(neighbors.find(dest) == neighbors.end() ? "0" : "1");
        row.append(Json::Int64(result.size()) + 1);
        row.append(fields);
        result.append(row);
      }
  return result;
}

std::string failed(const J &trial) {
  const auto error = trial["error"].asString();
  const auto name = trial["name"].asString();
  int visits = 0;
  brick_data::Rows rows;
  try {
    rows = prepare(trial["rows"], trial["parameters"], visits);
  } catch (const std::invalid_argument &) {
    require(error == "invalid_argument" && visits == 0, "unexpected invalid selector: " + name);
    return error;
  }
  require(error != "invalid_argument" && visits == 0,
          "expected eager selector failure: " + name);
  int emitted = 0;
  try {
    rows([&](std::int64_t, const brick_data::Fields &) { ++emitted; });
  } catch (const std::runtime_error &e) {
    require(std::string(e.what()).find(error) != std::string::npos &&
                emitted == 0 && visits == 1,
            "unexpected visitation failure for " + name + ": " + e.what());
    return e.what();
  }
  throw std::runtime_error("invalid input delivered rows: " + name);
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
    int visits = 0;
    const auto rows = prepare(trial["rows"], trial["parameters"], visits);
    require(visits == 0, "graph witness consumed input during preparation: " + name);
    const auto want = expected(trial["rows"], trial["parameters"]);
    const auto actual = observe(rows);
    require(actual == want && observe(rows) == want && visits == 2,
            "incorrect repeated graph witness: " + name);
    report["witnesses"][name] = actual;
  }
  for (const auto &trial : spec["errors"]) {
    const auto error = failed(trial);
    require(failed(trial) == error, "graph witness failure did not reproduce");
    report["errors"][trial["name"].asString()] = error;
  }
  for (const auto &control : spec["controls"]) {
    const auto witness = std::find_if(direct.begin(), direct.end(), [&](const J &trial) {
      return trial["name"] == control["witness"];
    });
    require(witness != direct.end(), "missing graph witness control witness");
    auto parameters = (*witness)["parameters"];
    parameters[control["field"].asString()] = control["value"];
    for (const auto &field : control["also"].getMemberNames())
      parameters[field] = control["also"][field];
    int visits = 0;
    const auto &input = (*witness)["rows"];
    const auto actual = observe(prepare(input, parameters, visits));
    const auto name = control["name"].asString();
    require(actual == expected(input, parameters) &&
                actual != expected(input, (*witness)["parameters"]),
            "unexpected graph witness substitution result: " + name);
    report["controls"][name] = actual;
  }
  Json::StreamWriterBuilder writer;
  std::cout << Json::writeString(writer, report) << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
