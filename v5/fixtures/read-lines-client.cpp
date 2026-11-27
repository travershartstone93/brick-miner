#include "text_ops.hpp"
#include <QByteArray>
#include <iostream>
#include <json/json.h>
#include <type_traits>

namespace {
void print(const Json::Value &report) {
  Json::StreamWriterBuilder writer;
  writer["indentation"] = "";
  std::cout << Json::writeString(writer, report) << '\n';
}
} // namespace

int main(int argc, char **argv) try {
  static_assert(std::is_same_v<decltype(&bricks::lines),
                               bricks::Strings (*)(const char *)>);
  if (argc != 2)
    return 2;
  Json::Value report;
  auto &records = report["records_hex"];
  records = Json::Value(Json::arrayValue);
  for (const auto &record : bricks::lines(argv[1]))
    records.append(QByteArray::fromStdString(record).toHex().toStdString());
  print(report);
  return 0;
} catch (const std::runtime_error &error) {
  Json::Value report;
  report["exception"] = "runtime_error";
  report["message"] = error.what();
  print(report);
  return 1;
}
