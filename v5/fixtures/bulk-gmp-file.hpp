#pragma once

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <dlfcn.h>

namespace brick_miner::bulk_gmp {
template<class Fn>
Fn checked_origin(QLibrary &library, const char *path, const char *name) {
  const auto symbol = library.resolve(name);
  Dl_info origin{};
  if (!symbol || !dladdr(reinterpret_cast<const void *>(symbol), &origin) ||
      QFileInfo(QString::fromUtf8(origin.dli_fname)).canonicalFilePath() != QString::fromUtf8(path))
    throw std::runtime_error("The GMP callable resolved outside its pinned ELF");
  return reinterpret_cast<Fn>(symbol);
}

template<class Function>
void file(const char *input, const char *output, const char *path, const char *digest, const char *symbol,
          const Policy &policy) {
  const auto raw = bulk::read<128>(input);
  QJsonParseError error;
  const auto document = QJsonDocument::fromJson(QByteArray::fromStdString(raw), &error);
  if (error.error != QJsonParseError::NoError || !document.isArray() || raw.find('\0') != raw.npos)
    throw std::invalid_argument("expected_json_decimal_array");
  std::vector<std::string> arguments;
  for (const auto &value : document.array()) {
    if (!value.isString())
      throw std::invalid_argument("expected_decimal_string");
    arguments.push_back(value.toString().toStdString());
  }
  (void)validated(policy, arguments);
  QLibrary library;
  (void)bulk::checked_symbol<Function>(library, path, digest, symbol);
  const auto callable = checked_origin<Function>(library, path, symbol);
  const Lifecycle operations{
      checked_origin<decltype(&mpz_init)>(library, path, "__gmpz_init"),
      checked_origin<decltype(&mpz_clear)>(library, path, "__gmpz_clear"),
      checked_origin<decltype(&mpz_set_si)>(library, path, "__gmpz_set_si"),
      checked_origin<decltype(&mpz_sizeinbase)>(library, path, "__gmpz_sizeinbase"),
      checked_origin<decltype(&mpz_get_str)>(library, path, "__gmpz_get_str")};
  QJsonArray values;
  for (const auto &value : call(callable, operations, policy, arguments))
    values.append(QString::fromStdString(value));
  bulk::output_json(output, QJsonDocument(values).toJson(QJsonDocument::Compact).toStdString() + "\n");
}
} // namespace brick_miner::bulk_gmp
