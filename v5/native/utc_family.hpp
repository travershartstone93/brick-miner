#pragma once
#include "common.hpp"

namespace v5 {
miner::J prepare_utc_family(const miner::Path &batch, const std::string &batch_pin,
                            const miner::Path &policy, const std::string &policy_pin,
                            const miner::Path &prior_plan = {}, const std::string &prior_pin = {});
miner::J prepare_registered_utc_family(const miner::J &registry, const miner::J &exploration,
                                       const std::string &catalog_pin, const miner::J &frozen = {});
}
