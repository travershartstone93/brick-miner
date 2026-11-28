#pragma once
#include "common.hpp"

namespace v5 {
inline bool inventory_hex_pin(const miner::J &value, std::size_t length) {
  if (!value.isString())
    return false;
  const auto pin = value.asString();
  return pin.size() == length && pin.find_first_not_of("0123456789abcdef") == pin.npos;
}

inline void check_inventory_relative(const std::string &name) {
  const miner::Path path(name);
  miner::check(!name.empty() && name.find('\0') == name.npos && path.is_relative() &&
                   path.lexically_normal() == path && path.filename() != "." && !path.filename().empty(),
               "Invalid inventory relative path: " + name);
  for (const auto &part : path)
    miner::check(part != "..", "Invalid inventory relative path: " + name);
}

inline miner::Path inventory_asset(const miner::Path &root, const std::string &name, const std::string &context) {
  check_inventory_relative(name);
  miner::check(miner::fs::is_regular_file(miner::fs::symlink_status(root / name)),
               "Missing " + context + ": " + (root / name).string());
  return miner::project_file(root, name);
}

miner::J inventory_checksums(const std::string &raw);
} // namespace v5
