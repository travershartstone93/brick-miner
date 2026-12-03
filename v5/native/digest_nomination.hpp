#pragma once
#include "common.hpp"

namespace v5 {
miner::J discover_digest_family(const miner::Path &policy, const std::string &pin);
miner::J discovery_source(const miner::J &registry, const miner::J &id);
miner::J plan_discovery_families(const miner::J &registry, const std::string &catalog_pin);
void verify_pending_families(const miner::J &registry, const miner::J &nomination);
miner::J prepare_exploratory_digest_references(const miner::J &registry, const miner::J &exploration,
                                               const miner::J &frozen = {});
miner::J prepare_documented_digest_batch(const miner::J &registry, const miner::J &exploration,
                                         const miner::J &frozen = {});
miner::Path prepare_digest_qualification(const miner::Path &queue, const std::string &batch_pin,
                                         const std::string &runtime_member, const std::string &notice_member);
}
