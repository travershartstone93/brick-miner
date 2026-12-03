#include "adapter.hpp"
#include <array>
#include <cstdio>
#include <fstream>

namespace {
unsigned begins, releases, signatures;
bool acquired, released;

void observe(std::span<const unsigned char> input) {
  begins = releases = signatures = 0;
  acquired = released = false;
  const bool admitted = input.size() <= brick_miner::png_header_max_bytes;
  const bool signature = admitted && input.size() >= 8 && png_sig_cmp(input.data(),0,8) == 0;
  const auto dimensions = brick_miner::png_header_dimensions(input);
  std::printf("%s %u %lu %lu %u %u %u %u %u\n",
      admitted ? dimensions ? "header_readable" : "unreadable_header" : "out_of_scope",
      signature,dimensions ? static_cast<unsigned long>(dimensions->width) : 0ul,
      dimensions ? static_cast<unsigned long>(dimensions->height) : 0ul,
      begins,releases,signatures,acquired,released);
}
} // namespace

extern "C" int __real_png_image_begin_read_from_memory(png_imagep,png_const_voidp,std::size_t);
extern "C" void __real_png_image_free(png_imagep);
extern "C" int __real_png_sig_cmp(png_const_bytep,std::size_t,std::size_t);

extern "C" int __wrap_png_image_begin_read_from_memory(png_imagep image,png_const_voidp data,std::size_t size) {
  ++begins;
  const auto result = __real_png_image_begin_read_from_memory(image,data,size);
  acquired = image->opaque != nullptr;
  return result;
}

extern "C" void __wrap_png_image_free(png_imagep image) {
  ++releases;
  __real_png_image_free(image);
  released = image->opaque == nullptr;
}

extern "C" int __wrap_png_sig_cmp(png_const_bytep data,std::size_t start,std::size_t size) {
  ++signatures;
  return __real_png_sig_cmp(data,start,size);
}

int main(int argc,char **argv) {
  for (int i = 1; i < argc; ++i) {
    std::array<unsigned char,brick_miner::png_header_max_bytes + 1> data{};
    std::ifstream in(argv[i],std::ios::binary);
    if (!in)
      return 2;
    in.read(reinterpret_cast<char *>(data.data()),data.size());
    if (in.bad() || (!in.eof() && in.fail()))
      return 3;
    observe(std::span(data).first(static_cast<std::size_t>(in.gcount())));
  }
}
