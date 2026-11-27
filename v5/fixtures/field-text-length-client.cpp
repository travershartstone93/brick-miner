#include "miner_field_text_length.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <json/json.h>
#include <stdexcept>
#include <string_view>

namespace {
using J = Json::Value;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

brick_data::Rows prepare(const J &trial, int &visits) {
  const auto &input = trial["rows"];
  brick_data::Rows rows = [&input, &visits](const brick_data::Visitor &visit) {
    ++visits;
    for (const auto &row : input) {
      brick_data::Fields fields;
      for (const auto &field : row[1])
        fields.push_back(field.asString());
      visit(row[0].asInt64(), fields);
    }
  };
  return brick_miner::shared::field_text_length(
      rows, trial["parameters"]["column"].asUInt64());
}

J observe(const brick_data::Rows &rows) {
  J result(Json::arrayValue);
  rows([&](std::int64_t position, const brick_data::Fields &fields) {
    J row(Json::arrayValue), values(Json::arrayValue);
    for (const auto &field : fields)
      values.append(field);
    row.append(Json::Int64(position));
    row.append(values);
    result.append(row);
  });
  return result;
}

J expected(const J &trial, std::string_view alternative = {}) {
  auto result = trial["rows"];
  const auto column = trial["parameters"]["column"].asUInt();
  for (Json::ArrayIndex i = 0; i < result.size(); ++i) {
    auto &fields = result[i][1];
    require(column < fields.size(), "missing field in reference fixture");
    const auto text = fields[column].asString();
    // Each lead byte introduces one code point in the frozen valid UTF-8.
    auto count = std::count_if(text.begin(), text.end(), [](unsigned char byte) {
      return (byte & 0xc0) != 0x80;
    });
    if (alternative == "bytes")
      count = text.size();
    if (alternative == "utf16_units")
      count += std::count_if(text.begin(), text.end(), [](unsigned char byte) {
        return (byte & 0xf8) == 0xf0;
      });
    if (alternative == "graphemes")
      count = trial["graphemes"][i].asInt();
    fields.append(std::to_string(count));
  }
  return result;
}

std::string failure(const J &trial) {
  const auto error = trial["error"].asString();
  const auto name = trial["name"].asString();
  int visits = 0, emitted = 0;
  brick_data::Rows rows;
  try {
    rows = prepare(trial, visits);
  } catch (const std::invalid_argument &e) {
    require(error == "invalid_argument" && visits == 0,
            "unexpected selector failure: " + name);
    return e.what();
  }
  require(visits == 0 && error != "invalid_argument",
          "wrong preparation outcome: " + name);
  try {
    rows([&](std::int64_t, const brick_data::Fields &) { ++emitted; });
  } catch (const std::runtime_error &e) {
    require(emitted == 0 && visits == 1 &&
                std::string(e.what()).find(error) != std::string::npos,
            "unexpected visitation failure for " + name + ": " + e.what());
    return e.what();
  }
  throw std::runtime_error("invalid field length delivered rows: " + name);
}
} // namespace

int main(int argc, char **argv) try {
  require(argc == 2, "fixture path required");
  std::ifstream file(argv[1]);
  J spec, report;
  file >> spec;
  for (const auto &trial : spec["direct"]) {
    const auto name = trial["name"].asString();
    int visits = 0;
    const auto rows = prepare(trial, visits);
    require(visits == 0, "count eagerly consumed rows: " + name);
    const auto want = expected(trial), actual = observe(rows);
    require(actual == want && observe(rows) == want && visits == 2,
            "code point count or repeated row traversal differed: " + name);
    report["lengths"][name] = actual;
  }
  for (const auto &trial : spec["errors"]) {
    const auto error = failure(trial);
    require(failure(trial) == error, "field length error did not reproduce");
    report["errors"][trial["name"].asString()] = error;
  }
  const auto &witness = spec["direct"][0u];
  require(witness["name"] == "code-point-witness" &&
              witness["graphemes"].size() == witness["rows"].size(),
          "missing reviewed witness for measurement units");
  for (const auto &control : spec["controls"]) {
    const auto name = control["name"].asString();
    const auto wrong = expected(witness, control["alternative"].asString());
    require(wrong != report["lengths"]["code-point-witness"],
            "expected differing measurement: " + name);
    report["controls"][name] = wrong;
  }
  Json::StreamWriterBuilder writer;
  std::cout << Json::writeString(writer, report) << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
