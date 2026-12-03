#pragma once
#include "common.hpp"

namespace v5 {
using namespace miner;
Path stage_reviewed_local_batch(const Path &parent, const Path &trial,
                                const Path &selection, const std::string &selection_pin);
J verify_reviewed_local_batch(const Path &package, const std::string &pin,
                              const Path &parent, const Path &trial,
                              const Path &selection, const std::string &selection_pin);
Path stage_reviewed_family_return(const Path &parent, const Path &trial,
                                 const Path &direction, const std::string &direction_pin);
J verify_reviewed_family_return(const Path &package, const std::string &pin, const Path &parent,
                               const Path &trial, const Path &direction, const std::string &direction_pin);
}
