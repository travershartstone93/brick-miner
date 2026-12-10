#include "gir_annotations.hpp"
#include <iostream>

using namespace gir_annotation;
int main(int argc, char **argv) try {
  check(argc == 5 || (argc == 7 && std::string_view(argv[5]) == "--source"),
        "Usage: v5-gir-annotations HANDOFF SHA256 BATCH SHA256 [--source PACKAGE]");
  const auto report = build(fs::canonical(argv[1]),argv[2],fs::canonical(argv[3]),argv[4],argc == 7 ? argv[6] : "");
  std::cout << dump(report);
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
