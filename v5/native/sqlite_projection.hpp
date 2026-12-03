#pragma once
#include "family_batch.hpp"

namespace v5 {
inline constexpr auto sqlite_projection_form = "sqlite-typed-row-projection";
inline constexpr auto sqlite_projection_dispatch = "unllm.sqlite-projection-dispatch/1";
inline constexpr auto sqlite_projection_profile = "unllm.sqlite-projection-qualification/1";
inline constexpr auto typed_rows_job = "standalone_typed_rows";
inline constexpr auto typed_emission_job = "ordinary_emission_and_exact_removal";

Path pinned_projection_input(const J &ref, std::uintmax_t max_bytes = 1024 * 1024);
J verify_projection_emission(const J &handoff, const J &candidate, const J &demand);
void verify_projection_link(const Path &exe);
void validate_projection_cases(const J &plan, const J &scope, unsigned total);
J preflight_sqlite_projection(const Path &parent, const std::string &pin,
                              const Path &proposal, const std::string &proposal_pin);
J plan_sqlite_projection(const J &report, const Path &parent, const Path &proposal,
                         const J &identity, Json::Int64 start);
void verify_sqlite_projection(const J &batch);
std::vector<Path> sqlite_projection_mounts(const J &batch, const Path &work, const std::string &job);
void qualify_sqlite_projection(const J &batch, const std::string &name,
                               const Path &work, const Path &out);
} // namespace v5
