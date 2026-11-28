#pragma once

#include <cstdint>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <vector>

namespace brick_miner {
inline std::vector<std::int64_t>
integer_sequence_count(const std::vector<std::int64_t> &records) {
  const auto count = std::size(records);
  if (count > std::numeric_limits<std::int64_t>::max())
    throw std::overflow_error("Sequence count exceeds the signed 64-bit range");
  return {static_cast<std::int64_t>(count)};
}
} // namespace brick_miner
