#pragma once
#include "common.hpp"

namespace v5 {
miner::J assess_file_digest_adapters(const miner::J &task,
                                     const miner::J &roles,
                                     const miner::J &declarations,
                                     const miner::J &documentation);
}
