#pragma once
#include <QCryptographicHash>
#include <QFile>
#include <QString>
#include <dlfcn.h>
#include <filesystem>
#include <stdexcept>

namespace brick_miner::json_part {
inline bool verified_file(const std::filesystem::path &path, const char *pin) {
  QFile file(QString::fromStdString(path.string()));
  if (!file.open(QIODevice::ReadOnly))
    return false;
  QCryptographicHash hash(QCryptographicHash::Sha256);
  return hash.addData(&file) && hash.result().toHex() == pin;
}

// The planner supplies the content-addressed directory and both artifact
// digests.
inline void file(const char *input, const char *output, const char *directory,
                 const char *part_sha256, const char *runtime_sha256) {
  namespace fs = std::filesystem;
  fs::path root(directory);
  std::error_code ec;
  auto self = fs::read_symlink("/proc/self/exe", ec);
  if (!ec) {
    auto adjacent = self.parent_path() / "json-parts" / part_sha256;
    if (fs::exists(adjacent))
      root = adjacent;
  }
  const auto library = root / "file-part.so", runtime = root / "libjq.so.1";
  if (!verified_file(library, part_sha256) ||
      !verified_file(runtime, runtime_sha256))
    throw std::runtime_error(
        "JSON part or runtime differs from the qualified selection");
  void *module = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!module)
    throw std::runtime_error("Cannot load the qualified JSON file part");
  struct Handle {
    void *value;
    ~Handle() { dlclose(value); }
  } handle{module};
  Dl_info owner{};
  void *parse = dlsym(module, "jv_parse_sized");
  if (!parse || !dladdr(parse, &owner) || !owner.dli_fname ||
      !fs::equivalent(runtime, owner.dli_fname, ec) || ec)
    throw std::runtime_error("The JSON callback loaded an unexpected runtime");
  using File = int (*)(const char *, const char *);
  auto fn = reinterpret_cast<File>(dlsym(module, "unllm_json_file_1"));
  if (!fn || fn(input, output) != 0)
    throw std::runtime_error("JSON file part refused the input or output");
}
} // namespace brick_miner::json_part
