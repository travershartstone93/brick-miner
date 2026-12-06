#pragma once

#include "bundle.hpp"

namespace v5 {
using namespace miner;
inline constexpr auto native_file_profile="standard-program-file/1";
inline constexpr auto native_file_header="standard_program_service.h";
inline constexpr auto native_file_call="unllm::standard_program::invoke";

std::string native_file_header_bytes();
std::string native_file_transport_bytes();
Path native_file_header_stage(const J &pin);
Files native_file_artifacts(const J &candidate);
Strings native_file_link(const J &candidate);
void bind_native_file(Strings &command,const J &candidate);
J native_file_dependencies(const Path &executable,const J &candidate);
J native_file_task(const J &candidate);
}
