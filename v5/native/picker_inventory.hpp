#pragma once
#include "common.hpp"

namespace v5 {
struct PickerCardInventory {
  miner::J row, payloads, provenance, donors;
  std::string payload_sha256, donor_sha256, implementation_sha256;
};

struct PickerInventory {
  std::map<std::string, std::string> documents;
  std::vector<PickerCardInventory> cards;
};

PickerInventory read_picker_inventory(const miner::Path &library, const miner::Path &corpus,
                                      const miner::J &document_pins, bool frozen_blocks = false);
} // namespace v5
