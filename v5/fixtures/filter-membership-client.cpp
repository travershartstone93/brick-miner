#include "miner_filter_membership.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <stdexcept>

namespace {
using J = Json::Value;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

brick_data::Rows prepare(const J &input, const J &trial, int &visits) {
  auto rows = [&input, &visits](const brick_data::Visitor &visit) {
    ++visits;
    for (const auto &row : input) {
      brick_data::Fields fields;
      for (const auto &cell : row[1])
        fields.push_back(cell.asString());
      visit(row[0].asInt64(), fields);
    }
  };
  return brick_miner::shared::filter_membership(
      rows, trial["column"].asUInt64(), trial["pool"].asString(),
      trial["values"].asString(), trial["mode"].asString());
}

J observe(const brick_data::Rows &rows) {
  J result(Json::arrayValue);
  rows([&](std::int64_t pos, const brick_data::Fields &fields) {
    J cells(Json::arrayValue);
    for (const auto &field : fields)
      cells.append(field);
    J row(Json::arrayValue);
    row.append(Json::Int64(pos));
    row.append(cells);
    result.append(row);
  });
  return result;
}

J expected(const J &input, const J &trial) {
  J result(Json::arrayValue);
  for (const auto &index : trial["indices"]) {
    require(index.asUInt() < input.size(), "invalid frozen row index");
    result.append(input[index.asUInt()]);
  }
  return result;
}

std::string failed(const J &input, const J &trial) {
  const auto error = trial["error"].asString();
  int visits = 0;
  brick_data::Rows rows;
  try {
    rows = prepare(input, trial, visits);
  } catch (const std::invalid_argument &) {
    require(error == "invalid_argument" && visits == 0,
            "unexpected argument failure");
    return error;
  }
  require(error != "invalid_argument" && visits == 0,
          "expected eager argument validation");
  int emitted = 0;
  try {
    rows([&](std::int64_t, const brick_data::Fields &) { ++emitted; });
  } catch (const std::runtime_error &e) {
    require(std::string(e.what()).find(error) != std::string::npos &&
                emitted == 0 && visits == 1,
            "unexpected row-consumption failure: " + std::string(e.what()));
    return e.what();
  }
  throw std::runtime_error("invalid input produced a result");
}
} // namespace

int main(int argc, char **argv) try {
  require(argc == 2, "fixture path required");
  std::ifstream file(argv[1]);
  J spec, report;
  file >> spec;
  auto input = [&](const J &trial) -> const J & {
    return trial.isMember("rows") ? trial["rows"] : spec["rows"];
  };
  const auto &direct = spec["direct"];
  for (const auto &trial : direct) {
    const auto name = trial["name"].asString();
    int visits = 0;
    const auto rows = prepare(input(trial), trial, visits);
    require(visits == 0, "membership consumed rows during preparation: " + name);
    const auto want = expected(input(trial), trial);
    const auto actual = observe(rows);
    require(actual == want && observe(rows) == want && visits == 2,
            "incorrect repeated membership: " + name);
    report["memberships"][name] = actual;
  }
  for (const auto &trial : spec["errors"]) {
    const auto error = failed(input(trial), trial);
    require(failed(input(trial), trial) == error, "failure did not reproduce");
    report["errors"][trial["name"].asString()] = error;
  }
  for (const auto &control : spec["controls"]) {
    const auto witness = std::find_if(direct.begin(), direct.end(), [&](const J &trial) {
      return trial["name"] == control["witness"];
    });
    require(witness != direct.end(), "missing membership control witness");
    auto changed = *witness;
    changed[control["field"].asString()] = control["value"];
    changed["indices"] = control["indices"];
    int visits = 0;
    const auto actual = observe(prepare(input(changed), changed, visits));
    const auto name = control["name"].asString();
    require(actual == expected(input(changed), changed) &&
                actual != expected(input(*witness), *witness),
            "unexpected membership substitution result: " + name);
    report["controls"][name] = actual;
  }
  Json::StreamWriterBuilder writer;
  std::cout << Json::writeString(writer, report) << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
