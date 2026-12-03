#pragma once
#include "family_batch.hpp"

namespace v5 {
inline constexpr auto png_proposal_schema = "unllm.proposed-png-header-qualification/1";
inline constexpr auto png_dispatch_schema = "unllm.png-header-dispatch/1";
Path png_worker_receipt_path(const std::string &pin);
J png_worker_receipt(const Path &proposal, const J &report);
J preflight_png_qualification(const Path &parent, const std::string &pin,
                              const Path &proposal, const std::string &proposal_pin);
J plan_png_qualification(const J &report, const Path &parent, const Path &proposal,
                         const J &identity, Json::Int64 start);
void materialize_png_inputs(const J &batch, const Path &directory);
void verify_png_dispatch(const J &batch);
std::vector<Path> png_qualification_mounts(const J &batch, const Path &work);
void qualify_png_dimensions(const J &batch, const std::string &name, const Path &work, const Path &out);
}
