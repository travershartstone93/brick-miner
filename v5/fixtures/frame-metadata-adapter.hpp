#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <zstd.h>

namespace brick_miner {
enum class FrameExtentStatus { known, unknown, invalid };

struct FrameExtent {
  FrameExtentStatus status;
  std::uint64_t bytes = 0;
};

inline constexpr std::size_t frame_probe_max_bytes = 4096;

template <class Observe>
std::optional<FrameExtent> inspect_first_standard_frame(std::span<const unsigned char> bytes,
                                                        Observe observe) {
  if (bytes.size() > frame_probe_max_bytes)
    return std::nullopt;
  // The low nibble of the first byte identifies the skippable variant.
  if (bytes.size() >= 4 && (bytes[0] & 0xf0) == 0x50 &&
      bytes[1] == 0x2a && bytes[2] == 0x4d && bytes[3] == 0x18)
    return std::nullopt;
  return observe(bytes);
}

struct DeclaredFrameSize {
  FrameExtent operator()(std::span<const unsigned char> bytes) const {
    const auto value = ZSTD_getFrameContentSize(bytes.data(), bytes.size());
    if (value == ZSTD_CONTENTSIZE_UNKNOWN)
      return {FrameExtentStatus::unknown};
    if (value == ZSTD_CONTENTSIZE_ERROR)
      return {FrameExtentStatus::invalid};
    return {FrameExtentStatus::known, value};
  }
};

struct CompressedFrameExtent {
  FrameExtent operator()(std::span<const unsigned char> bytes) const {
    const auto value = ZSTD_findFrameCompressedSize(bytes.data(), bytes.size());
    if (ZSTD_isError(value))
      return {FrameExtentStatus::invalid};
    return {FrameExtentStatus::known, value};
  }
};
} // namespace brick_miner
