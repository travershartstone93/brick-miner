#include "program_campaign.hpp"
#include <iostream>

int main(int argc, char **argv) try {
  using namespace miner;
  check(argc == 6,
        "v5-prepare-relational REQUEST SHA DISCOVERY SHA OUTPUT");
  const auto input = [](const char *path, const char *digest) {
    return object({{"path", fs::absolute(path).lexically_normal().string()},
                   {"sha256", digest}});
  };
  std::cout << dump(prepare_relational_from_discovery(
      input(argv[1], argv[2]), input(argv[3], argv[4]),
      fs::absolute(argv[5]).lexically_normal()));
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
