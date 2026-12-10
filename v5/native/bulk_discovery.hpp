#pragma once
#include "queue.hpp"

namespace v5 {
Path reserve_bulk_discovery(const Path &parent, const std::string &parent_pin,
                            const Path &comparison, const std::string &comparison_pin,
                            const Path &batch, const std::string &pin);
bool is_bulk_discovery(const Path &work);
J bulk_discovery_status(const Path &work);
void advance_bulk_discovery(const Path &work, unsigned pages, bool resume);
void cancel_bulk_discovery(const Path &work);
}
