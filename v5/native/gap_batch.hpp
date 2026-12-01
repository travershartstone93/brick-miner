#pragma once
#include "common.hpp"

namespace v5 {
miner::J plan_gap_nominations(const miner::J &registry, const miner::Path &batch,
                              const std::string &pin, const std::string &discovery_module);
miner::J plan_producer_gap_nominations(const miner::J &registry, const miner::Path &root,
                                      const std::string &discovery_module);
miner::J plan_producer_gap_update(const miner::J &registry, const miner::J &previous);
void attach_gap_comparison_coverage(miner::J &nomination);
void verify_gap_nominations(const miner::J &registry, const miner::J &nomination);
}
