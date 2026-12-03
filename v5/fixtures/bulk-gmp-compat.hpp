#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace brick_miner::bulk_gmp {
template<class T>
class ArrayView {
  const T *items;
  std::size_t count;

public:
  template<std::size_t N>
  ArrayView(const std::array<T,N> &values) : items(values.data()), count(values.size()) {}
  ArrayView(const std::vector<T> &values) : items(values.data()), count(values.size()) {}
  std::size_t size() const { return count; }
  const T &operator[](std::size_t index) const { return items[index]; }
};

template<class T>
struct ArgumentType { using type = T; };
} // namespace brick_miner::bulk_gmp
