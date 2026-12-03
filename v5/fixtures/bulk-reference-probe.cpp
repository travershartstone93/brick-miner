#include "bulk-adapter.hpp"
#include <unicode/uchar.h>
#include <cstdio>
#include <iostream>
#include <vector>

namespace {
int unicode(const char *property,const char *library_path,const char *hash,const char *symbol) {
  UVersionInfo version{};
  u_getUnicodeVersion(version);
  const auto type = u_getPropertyEnum(property);
  if (version[0] != 17 || version[1] != 0 || type < UCHAR_BINARY_START || type >= UCHAR_BINARY_LIMIT)
    return 3;
  const auto canonical = u_getPropertyName(type,U_LONG_PROPERTY_NAME);
  if (canonical == nullptr || std::string_view(canonical).empty())
    return 3;
  QLibrary library;
  const auto predicate = brick_miner::bulk::checked_symbol<bool(*)(std::uint32_t)>(library,library_path,hash,symbol);
  std::vector<std::uint32_t> cases;
  bool last = false;
  unsigned edges = 0, yes = 0, no = 0, differences = 0;
  QByteArray bitmap(0x110000/8,'\0');
  for (std::uint32_t value=0; value<=0x10ffff; ++value) {
    if (!brick_miner::bulk::scalar(value))
      continue;
    const bool expected = u_hasBinaryProperty(static_cast<UChar32>(value),type);
    differences += predicate(value) != expected;
    yes += expected;
    no += !expected;
    if (expected)
      bitmap[value/8] = static_cast<char>(static_cast<unsigned char>(bitmap[value/8]) | (1u << (value%8)));
    if (value == 0 || (edges < 6 && expected != last)) {
      cases.push_back(value);
      ++edges;
    }
    last = expected;
  }
  std::cout << canonical << ' ' << yes << ' ' << no << ' ' << differences << ' '
            << QCryptographicHash::hash(bitmap,QCryptographicHash::Sha256).toHex().constData() << '\n';
  for (const auto value : cases)
    std::cout << value << ' ' << int(u_hasBinaryProperty(static_cast<UChar32>(value),type)) << '\n';
  return differences == 0 && yes && no ? 0 : 4;
}

std::uint32_t crc32(std::string_view text) {
  std::uint32_t value = 0xffffffff;
  for (const unsigned char byte : text) {
    value ^= byte;
    for (unsigned i=0; i<8; ++i)
      value = (value >> 1) ^ ((value & 1) ? 0xedb88320u : 0u);
  }
  return value ^ 0xffffffff;
}

std::uint32_t adler32(std::string_view text) {
  std::uint32_t a = 1, b = 0;
  for (const unsigned char byte : text) {
    a = (a + byte) % 65521;
    b = (b + a) % 65521;
  }
  return b << 16 | a;
}

int checksum(std::string_view operation,const char *library_path,const char *hash,const char *symbol) {
  if (operation != "crc32" && operation != "adler32")
    return 3;
  const auto crc = operation == "crc32";
  QLibrary library;
  const auto calculate = brick_miner::bulk::checked_symbol<std::uint32_t(*)(std::uint32_t,const void *,std::size_t)>(
      library,library_path,hash,symbol);
  unsigned differences = 0;
  for (const auto &text : {std::string{},std::string("123456789"),std::string("\0\xff\rX",4),std::string(4096,'a')}) {
    const auto value = crc ? crc32(text) : adler32(text);
    differences += calculate(crc ? 0 : 1,text.data(),text.size()) != value;
    std::cout << value << '\n';
  }
  return differences ? 4 : 0;
}
} // namespace

int main(int argc,char **argv) {
  if (argc != 6)
    return 2;
  const std::string_view profile = argv[1];
  if (profile == "unicode-binary")
    return unicode(argv[2],argv[3],argv[4],argv[5]);
  if (profile == "checksum")
    return checksum(argv[2],argv[3],argv[4],argv[5]);
  return 2;
}
