#pragma once
#include "common.hpp"

namespace miner {
std::pair<Path, std::string> prepare_source_campaign(const Path &plan,
                                                     const std::string &digest,
                                                     bool offline);
}
