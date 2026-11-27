#include "miner_interval_endpoints.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <stdexcept>
#include <string_view>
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
  return brick_miner::shared::interval_endpoints(
      rows, parameters["key"].asUInt64(), parameters["start"].asUInt64(),
      parameters["stop"].asUInt64());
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

struct Event {
  std::int64_t position, minute;
  std::string key;
  int change;
};

J expected(const J &input, const J &parameters, std::string_view alternative = {}) {
  std::vector<Event> events;
  const auto key = parameters["key"].asUInt();
  const auto start = parameters["start"].asUInt();
  const auto stop = parameters["stop"].asUInt();
  for (const auto &row : input) {
    const auto &fields = row[1];
    require(std::max({key, start, stop}) < fields.size(), "invalid reference row");
    const auto from = std::stoll(fields[start].asString());
    const auto until = std::stoll(fields[stop].asString());
    const auto position = row[0].asInt64();
    const auto group = fields[key].asString();
    require(from < until, "nonpositive reference interval");
    events.push_back({position, from, group, 1});
    events.push_back({position, until, group, -1});
  }

  std::stable_sort(events.begin(), events.end(), [&](const Event &a, const Event &b) {
    if (alternative == "arrivals_first")
      return std::make_tuple(a.key, a.minute, -a.change) <
             std::make_tuple(b.key, b.minute, -b.change);
    if (alternative == "lexical_minute")
      return std::make_tuple(a.key, std::to_string(a.minute), a.change) <
             std::make_tuple(b.key, std::to_string(b.minute), b.change);
    if (alternative == "position_ties")
      return std::tie(a.key, a.minute, a.change, a.position) <
             std::tie(b.key, b.minute, b.change, b.position);
    return std::tie(a.key, a.minute, a.change) < std::tie(b.key, b.minute, b.change);
  });

  J result(Json::arrayValue);
  for (const auto &event : events) {
    J fields(Json::arrayValue), row(Json::arrayValue);
    fields.append(event.key);
    fields.append(std::to_string(event.minute));
    fields.append(std::to_string(event.change));
    row.append(Json::Int64(event.position));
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
    require(visits == 0, "endpoint event consumed input during preparation: " + name);
    const auto want = expected(trial["rows"], trial["parameters"]);
    const auto actual = observe(rows);
    require(actual == want && observe(rows) == want && visits == 2,
            "incorrect repeated endpoint event: " + name);
    report["events"][name] = actual;
  }
  for (const auto &trial : spec["errors"]) {
    const auto error = failed(trial);
    require(failed(trial) == error, "endpoint event failure did not reproduce");
    report["errors"][trial["name"].asString()] = error;
  }
  for (const auto &control : spec["controls"]) {
    const auto witness = std::find_if(direct.begin(), direct.end(), [&](const J &trial) {
      return trial["name"] == control["witness"];
    });
    require(witness != direct.end(), "missing endpoint event control witness");
    const auto name = control["name"].asString();
    const auto alternative = control["alternative"].asString();
    const auto wrong = expected((*witness)["rows"], (*witness)["parameters"], alternative);
    require(wrong != report["events"][(*witness)["name"].asString()],
            "event witnesses do not distinguish ordering control: " + name);
    report["controls"][name] = wrong;
  }
  Json::StreamWriterBuilder writer;
  std::cout << Json::writeString(writer, report) << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
