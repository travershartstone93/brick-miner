#pragma once
#include "common.hpp"

namespace v5 {
miner::J exploratory_batch(const miner::J &registry, const miner::Path &catalog,
                           const std::string &pin, const miner::J &frozen = {},
                           const miner::J &cohort = {}, const miner::J &qualification = {});
miner::J exploratory_replay(const miner::J &batch);
}
