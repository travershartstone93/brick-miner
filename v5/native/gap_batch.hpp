#pragma once
#include "common.hpp"

namespace v5 {
miner::J plan_gap_nominations(const miner::J &registry, const miner::Path &batch,
                              const std::string &pin);
void verify_gap_nominations(const miner::J &registry, const miner::J &nomination);
}
