#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <png.h>

namespace brick_miner {
inline constexpr std::size_t png_header_max_bytes = 4096;

struct PngDimensions {
  std::uint32_t width;
  std::uint32_t height;
};

// Absence on an admitted span means the simplified header read did not
// succeed. Callers requiring a separate size refusal check the bound first.
inline std::optional<PngDimensions> png_header_dimensions(std::span<const unsigned char> input) {
  if (input.size() > png_header_max_bytes)
    return std::nullopt;
  struct Image {
    png_image value{};
    Image() { value.version = PNG_IMAGE_VERSION; }
    ~Image() { png_image_free(&value); }
  } image;
  if (png_image_begin_read_from_memory(&image.value,input.data(),input.size()) == 0)
    return std::nullopt;
  return PngDimensions{image.value.width,image.value.height};
}
} // namespace brick_miner
