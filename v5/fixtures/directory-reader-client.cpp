#include BRICK_HEADER
#include <filesystem>
#include <iostream>
#include <json/json.h>
#include <type_traits>

static_assert(std::is_same_v<decltype(&BRICK_CALL),
                             std::vector<std::string> (*)(const char *)>);

int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    Json::Value rows(Json::arrayValue);
    for (const auto &path : BRICK_CALL(argv[1]))
      rows.append(path);
    std::cout << rows;
  } catch (const std::filesystem::filesystem_error &e) {
    if (e.code() == std::errc::no_such_file_or_directory)
      std::cout << "no_such_file_or_directory";
    else if (e.code() == std::errc::not_a_directory)
      std::cout << "not_a_directory";
    else
      return 3;
    return 1;
  }
}
