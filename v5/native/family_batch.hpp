#pragma once
#include "queue.hpp"

namespace v5 {
inline constexpr auto family_batch_schema = "unllm.scoped-family-batch/1";
inline constexpr auto family_proposal_schema = "unllm.proposed-family-batch/1";
inline constexpr auto frame_metadata_proposal_schema = "unllm.proposed-frame-metadata-qualification/1";
inline constexpr auto frame_execution_schema = "unllm.proposed-frame-metadata-execution/1";
inline constexpr auto frame_dispatch_schema = "unllm.frame-metadata-dispatch/1";
inline constexpr auto family_stage_interface = "unllm.scoped-family-stage/1";
inline constexpr auto family_detached_review = "v5-active-binding-review-XXP3yIW1/report.json";
inline constexpr auto sqlite_lifecycle_form = "sqlite-owned-read-statement-transition";
inline constexpr auto sqlite_dispatch_schema = "unllm.sqlite-family-dispatch/1";
inline constexpr auto sqlite_behavior_policy = "observed-scoped-lifecycle-distinctness/2";
inline constexpr auto sqlite_fixture_member = "fixtures/sqlite-lifecycle-dispatch.hpp";

J freeze_family_batch(const Path &parent, const std::string &pin, const Path &approval,
                      const std::string &revision, const Path &sqlite_control_direction = {});
J validate_family_freeze(const Path &parent, const std::string &pin, const Path &frozen,
                         const std::string &frozen_pin);
J family_release_pin(const J &frozen, const std::string &frozen_pin, bool controls);
J plan_family_batch(const Path &parent, const std::string &pin, const J &frozen,
                    const std::string &frozen_pin, Json::Int64 started, bool controls);
Path reserve_family_batch(const Path &parent, const std::string &pin, const Path &frozen,
                          const std::string &frozen_pin, bool controls);
J preflight_family_batch(const Path &parent, const std::string &pin, const Path &proposal,
                         const std::string &proposal_pin);
J family_launch_registry();
bool standalone_family_dispatch(const J &batch);
J preflight_frame_execution(const Path &parent, const std::string &pin, const Path &proposal,
                            const std::string &proposal_pin);
J prepare_sqlite_proposal(const Path &parent, const std::string &pin, const Path &prior,
                          const std::string &prior_pin, const std::string &revision);
J family_preflight_source(const J &archived_freeze, const std::string &family);
J sqlite_launch_authority(const J &proposal, const Path &file, const std::string &pin);
J plan_sqlite_dispatch(const J &preflight, const Path &parent, const Path &proposal,
                       const J &authority, const J &identity, Json::Int64 start);
void verify_sqlite_dispatch(const J &batch);
J sqlite_dispatch_declarations(const J &source, const J &material, bool development);
J family_queue_limits(const J &batch, const J &defaults);
void verify_family_batch(const J &batch);
std::vector<Job> family_batch_jobs(const J &batch);
void qualify_family_declaration(const J &batch, const std::string &name, const Path &out);
void stage_family_batch(const J &batch, const Path &work, const Path &out);
J verify_family_stage(const Path &package, const J &manifest,
                      const std::string &approved_parent_pin = {});
J verify_scoped_family_stage(const Path &package, const std::string &pin,
                             const std::string &approved_parent_pin);
void rebuild_additive_projections(const Path &package, const Path &reader);
J family_member_bytes(const J &family, const Path &out = {});
void check_scoped_declaration(const J &source, const J &material, const J &candidate, bool controls);
J family_profile(const J &declaration);
J sqlite_lifecycle_reference(const J &fixture);
J sqlite_behavior_baseline(const Path &parent, const std::string &pin, const J &runtime);
J sqlite_observed_behavior(const Path &evidence, const J &result, bool development);
J compare_sqlite_lifecycle(const J &behavior, const J &prior, const J &baseline, bool development);
void verify_sqlite_lifecycle_evidence(const Path &evidence, const J &result);
Path bind_sqlite_family_runtime(const J &source, const J &material, const Path &work);
void verify_family_observation(const J &receipt, const J &profile);
void verify_family_adapter(const J &result, const std::string &implementation);
J family_reference_controls();
} // namespace v5
