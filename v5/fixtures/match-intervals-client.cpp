#include "miner_match_intervals.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <stdexcept>
#include <tuple>
#include <vector>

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
  return brick_miner::shared::match_intervals(
      rows, parameters["key"].asUInt64(), parameters["id"].asUInt64(),
      parameters["start"].asUInt64(), parameters["stop"].asUInt64(),
      parameters["relation"].asString());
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

struct Interval {
  std::int64_t position;
  std::string key, id;
  std::int64_t start, stop;
};

J expected(const J &input, const J &parameters) {
  std::vector<Interval> intervals;
  const auto key = parameters["key"].asUInt();
  const auto id = parameters["id"].asUInt();
  const auto start = parameters["start"].asUInt();
  const auto stop = parameters["stop"].asUInt();
  const auto relation = parameters["relation"].asString();
  for (const auto &row : input) {
    const auto &fields = row[1];
    require(std::max({key, id, start, stop}) < fields.size(), "invalid reference row");
    const auto lower = std::stoll(fields[start].asString());
    const auto upper = std::stoll(fields[stop].asString());
    require(lower < upper, "nonpositive reference interval");
    intervals.push_back({row[0].asInt64(), fields[key].asString(),
                         fields[id].asString(), lower, upper});
  }

  using Pair = std::pair<std::size_t, std::size_t>;
  std::vector<Pair> pairs;
  for (std::size_t a = 0; a < intervals.size(); ++a) {
    const auto &left = intervals[a];
    for (std::size_t b = 0; b < intervals.size(); ++b) {
      const auto &right = intervals[b];
      if (left.key != right.key)
        continue;
      bool match = false;
      if (relation == "overlap") {
        const auto lower = std::max(left.start, right.start);
        const auto upper = std::min(left.stop, right.stop);
        match = lower < upper && std::tie(left.id, a) < std::tie(right.id, b);
      } else if (relation == "touches") {
        match = left.stop == right.start;
      } else {
        require(relation == "contains", "unknown reference relation");
        match = left.start <= right.start && right.stop <= left.stop &&
                (left.start != right.start || left.stop != right.stop);
      }
      if (match)
        pairs.emplace_back(a, b);
    }
  }
  const auto key_for = [&](const Pair &pair) {
    return std::tie(intervals[pair.first].id, intervals[pair.second].id,
                    pair.first, pair.second);
  };
  std::sort(pairs.begin(), pairs.end(), [&](const Pair &a, const Pair &b) {
    return key_for(a) < key_for(b);
  });

  J result(Json::arrayValue);
  for (const auto &[a, b] : pairs) {
    J fields(Json::arrayValue), row(Json::arrayValue);
    fields.append(intervals[a].id);
    fields.append(intervals[b].id);
    row.append(Json::Int64(intervals[a].position));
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
  } catch (const std::out_of_range &) {
    require(error == "out_of_range" && visits == 0, "unexpected selector range error: " + name);
    return error;
  }
  require(error != "invalid_argument" && error != "out_of_range" && visits == 0,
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
    require(visits == 0, "interval match consumed input during preparation: " + name);
    const auto want = expected(trial["rows"], trial["parameters"]);
    const auto actual = observe(rows);
    require(actual == want && observe(rows) == want && visits == 2,
            "incorrect repeated interval match: " + name);
    report["pairs"][name] = actual;
  }
  for (const auto &trial : spec["errors"]) {
    const auto error = failed(trial);
    require(failed(trial) == error, "interval match failure did not reproduce");
    report["errors"][trial["name"].asString()] = error;
  }
  for (const auto &control : spec["controls"]) {
    const auto witness = std::find_if(direct.begin(), direct.end(), [&](const J &trial) {
      return trial["name"] == control["witness"];
    });
    require(witness != direct.end(), "missing interval match control witness");
    auto parameters = (*witness)["parameters"];
    parameters[control["field"].asString()] = control["value"];
    int visits = 0;
    const auto &input = (*witness)["rows"];
    const auto actual = observe(prepare(input, parameters, visits));
    const auto name = control["name"].asString();
    require(actual == expected(input, parameters) &&
                actual != expected(input, (*witness)["parameters"]),
            "unexpected interval match substitution result: " + name);
    report["controls"][name] = actual;
  }
  Json::StreamWriterBuilder writer;
  std::cout << Json::writeString(writer, report) << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
