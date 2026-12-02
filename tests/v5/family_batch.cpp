#include "family_batch.hpp"
#include <iostream>

int main() try {
  std::cout << v5::dump(v5::family_reference_controls());
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
