#pragma once
#include "common.hpp"

namespace v5 {
miner::J review_relational_file_gap(const miner::Path &gap_file, const std::string &pin,
                                    const miner::Path &origin);
miner::J preflight_relational_gap_batch(const miner::J &registry, const miner::Path &batch,
                                        const std::string &pin, const miner::Path &prepared = {},
                                        const std::string &prepared_pin = {});
miner::J plan_gap_nominations(const miner::J &registry, const miner::Path &batch,
                              const std::string &pin, const std::string &discovery_module);
miner::J plan_producer_gap_nominations(const miner::J &registry, const miner::Path &root,
                                      const std::string &discovery_module,
                                      const miner::Path &comparison, const std::string &comparison_pin);
miner::J plan_producer_gap_update(const miner::J &registry, const miner::J &previous);
bool has_recorded_desktop_v1_verifier(const miner::J &registry, const miner::J &nomination);
miner::J revalidate_desktop_v1_nominations(const miner::J &registry, const miner::J &previous);
void attach_gap_comparison_coverage(miner::J &nomination);
void verify_gap_nominations(const miner::J &registry, const miner::J &nomination);
}
