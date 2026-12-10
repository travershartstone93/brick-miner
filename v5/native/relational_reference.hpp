#pragma once

#include "native_file_program.hpp"

namespace v5 {
inline constexpr auto relational_reference_policy = "unllm.relational-standard-reference/1";
J postgres_reference_value(const J &types,const J &result,std::string_view meaning,const J &arguments);
J duckdb_reference_value(const J &types,const J &result,std::string_view kind,
                        std::string_view meaning,const J &arguments);
bool same_reference_value(const J &expected,const J &observed);
std::string relational_documented_family(const J &candidate);
}
