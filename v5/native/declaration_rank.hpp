#pragma once
#include "common.hpp"

namespace v5 {
miner::J rank_upstream_declarations(const miner::Path &policy, const std::string &policy_pin,
                                   const miner::Path &demand, const std::string &demand_pin);
void verify_declaration_ranking(const miner::Path &policy, const std::string &policy_pin,
                                const miner::Path &demand, const std::string &demand_pin,
                                const miner::J &report);
}
