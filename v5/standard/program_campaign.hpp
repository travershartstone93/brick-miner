#pragma once
#include "common.hpp"

namespace miner {
std::pair<Path, std::string> prepare_source_campaign(const Path &plan,
                                                     const std::string &digest,
                                                     bool offline);
J prepare_relational_from_discovery(const J &request, const J &discovery,
                                    const Path &output);
}
