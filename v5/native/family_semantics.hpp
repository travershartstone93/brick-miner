#pragma once
#include "pilot.hpp"

namespace v5 {
inline constexpr auto reviewed_family_semantics = "evidence/reviewed-family-semantics.json";
inline constexpr auto family_semantics_version = "unllm.family-semantic-observations/1";
J derive_family_semantics(const Path &evidence);
void extend_family_vocabulary(J &vocabulary, const J &facts);
J family_semantic_ports(const J &contract, const J &raw, const J &facts, const std::string &citation = {});
void verify_family_semantic_port(const Path &package, const J &port, const J &contract, const J &raw);
}
