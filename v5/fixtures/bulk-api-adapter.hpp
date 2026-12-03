#pragma once
#ifndef BRICK_MINER_BULK_API_ADAPTER_HPP
#define BRICK_MINER_BULK_API_ADAPTER_HPP

#include <QCryptographicHash>
#include <QFile>
#include <QLibrary>
#include <QSaveFile>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace brick_miner::bulk {
template <class Function>
Function checked_symbol(QLibrary &library, const char *path, const char *digest, const char *name) {
  QFile file(QString::fromUtf8(path));
  QCryptographicHash hash(QCryptographicHash::Sha256);
  if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file) || hash.result().toHex() != digest)
    throw std::runtime_error("The qualified runtime digest differs");
  library.setFileName(QString::fromUtf8(path));
  library.setLoadHints(QLibrary::PreventUnloadHint);
  auto function = library.resolve(name);
  if (function == nullptr)
    throw std::runtime_error("The qualified callable is unavailable");
  return reinterpret_cast<Function>(function);
}

template <std::size_t Limit>
auto read(const char *path) {
  std::ifstream input(path,std::ios::binary);
  std::array<char,Limit+1> bytes{};
  if (!input)
    throw std::runtime_error("Cannot open the qualified input");
  input.read(bytes.data(),bytes.size());
  if (input.bad() || (!input.eof() && input.fail()) || static_cast<std::size_t>(input.gcount()) > Limit)
    throw std::runtime_error("Input exceeds the qualified file domain");
  return std::string(bytes.data(),static_cast<std::size_t>(input.gcount()));
}

inline bool scalar(std::uint32_t value) {
  return value <= 0x10ffff && (value < 0xd800 || value > 0xdfff);
}

inline std::uint32_t read_scalar(const char *path) {
  const auto raw = read<64>(path);
  constexpr std::string_view spaces = " \t\r\n";
  std::string_view input(raw);
  const auto first = input.find_first_not_of(spaces);
  if (first == input.npos)
    throw std::runtime_error("Expected a JSON Unicode scalar");
  input = input.substr(first,input.find_last_not_of(spaces)+1-first);
  if (input == "-0")
    return 0;
  std::uint32_t value{};
  const auto parsed = std::from_chars(input.data(),input.data()+input.size(),value);
  if (parsed.ec != std::errc{} || parsed.ptr != input.data()+input.size() ||
      (input.size() > 1 && input.front() == '0') || !scalar(value))
    throw std::runtime_error("Expected a JSON Unicode scalar");
  return value;
}

inline void output_json(const char *path, const std::string &contents) {
  QSaveFile file(QString::fromUtf8(path));
  if (!file.open(QIODevice::WriteOnly) || file.write(contents.data(),contents.size()) != static_cast<qint64>(contents.size()) ||
      !file.commit())
    throw std::runtime_error("Cannot publish the qualified result");
}

inline void unicode_property(const char *in,const char *out,const char *path,const char *digest,const char *symbol) {
  const auto value = read_scalar(in);
  QLibrary library;
  const auto predicate = checked_symbol<bool(*)(std::uint32_t)>(library,path,digest,symbol);
  output_json(out,predicate(value) ? "true\n" : "false\n");
}

inline void checksum(const char *in,const char *out,const char *path,const char *digest,const char *symbol,std::uint32_t seed) {
  const auto input = read<4096>(in);
  QLibrary library;
  const auto calculate = checked_symbol<std::uint32_t(*)(std::uint32_t,const void *,std::size_t)>(library,path,digest,symbol);
  output_json(out,std::to_string(calculate(seed,input.data(),input.size())) + "\n");
}
} // namespace brick_miner::bulk

#endif
