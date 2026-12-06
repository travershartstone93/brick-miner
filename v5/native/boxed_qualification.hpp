#pragma once
#include "common.hpp"

namespace v5 {
using namespace miner;
inline constexpr auto boxed_profile="openformula-boxed-file/1";
inline constexpr auto boxed_mount="/opt/brick-boxed";
std::string boxed_candidate_header(const J &candidate);
J boxed_mismatches(const J &expected,const J &actual);
Path boxed_runtime_directory(const J &runtime);
J boxed_candidate(const J &passive,const J &declaration,const J &source);
J exercise_boxed_development(const J &candidate,const J &runtime,const Path &parent,const Path &out);
J boxed_development(const Path &decision,const std::string &pin);
}
