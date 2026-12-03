#pragma once
#include "common.hpp"

namespace v5 {
miner::J admitted_gap_task(const miner::J &gap);
bool relational_file_gap(const miner::J &gap);
miner::J acquisition_receipt(const miner::J &gap);
miner::J binding_review_summary(const miner::Path &package, const miner::J &row,
                                const miner::J &contracts, const miner::J &files = {});
miner::J gap_inventory(const miner::Path &package, const miner::J &task,
                       const miner::J &rows, const miner::J &contracts,
                       const miner::J &ports, const miner::J &files = {});
}
