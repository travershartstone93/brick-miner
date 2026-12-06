#pragma once
#include "common.hpp"

namespace v5 {
using namespace miner;
inline constexpr auto json_program_profile="jq-json-program-file/1";
inline constexpr auto json_program_mount="/opt/brick-json";
J json_program_census(const J &source,const Path &keyring);
std::string json_program_header(const J &candidate);
Path json_program_runtime(const J &candidate);
bool json_program_equal(const J &left,const J &right);
}
