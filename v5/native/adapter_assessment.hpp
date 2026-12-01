#pragma once
#include "common.hpp"

namespace v5 {
struct FlatCPrototype {
  std::string result;
  miner::Strings parameters;
  bool operator==(const FlatCPrototype &) const = default;
};
std::optional<FlatCPrototype> flat_c_prototype(const std::string &signature);

miner::J assess_file_digest_adapters(const miner::J &task,
                                     const miner::J &roles,
                                     const miner::J &declarations,
                                     const miner::J &documentation);
}
