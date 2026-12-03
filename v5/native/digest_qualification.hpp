#pragma once
#include "family_batch.hpp"

namespace v5 {
inline constexpr auto digest_proposal_schema = "unllm.proposed-documented-digest-qualification/1";
inline constexpr auto digest_dispatch_schema = "unllm.documented-digest-dispatch/1";
J preflight_digest_qualification(const Path &parent, const std::string &pin,
                                 const Path &proposal, const std::string &proposal_pin);
J plan_digest_qualification(const J &preflight, const Path &parent, const Path &proposal,
                             const J &identity, Json::Int64 start);
void verify_digest_dispatch(const J &batch);
std::vector<Path> digest_qualification_mounts(const J &batch, const Path &work);
void qualify_documented_digest(const J &batch, const std::string &name, const Path &work, const Path &out);
inline constexpr auto digest_ordinary_form = "bounded-binary-span-digest";
J qualify_ordinary_digest_batch(const Path &decision, const std::string &pin);
J select_qualified_record_digest(const Path &package, const std::string &pin,
                                 const std::string &algorithm, unsigned admitted_bound);
void verify_digest_ordinary_member(const Path &evidence, const J &member, const J &grant);
}
