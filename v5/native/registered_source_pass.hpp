#pragma once
#include "common.hpp"

namespace v5 {
miner::J inspect_unscouted_sources(const miner::J &registry, const miner::Path &catalog,
                                  const miner::J &comparison, const miner::J &grant_review,
                                  const miner::J &frozen = {});
}
