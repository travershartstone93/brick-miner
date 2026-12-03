#pragma once
#include "common.hpp"

namespace v5 {
std::map<std::string, std::string> packaged_evidence_members(const miner::Path &archive,
                                                           const std::set<std::string> &members);
miner::J packaged_callable_documentation(const miner::Path &archive,
                                         const miner::J &archive_pin,
                                         const miner::J &ranked);
bool one_shot_digest_shape(const miner::J &decl);
miner::J documented_digest_shape(const miner::J &decl, const miner::J &manual,
                                const std::string &header);
miner::J documented_digest_variant(const miner::J &decl, const miner::J &manual);
}
