#pragma once
#include "family_batch.hpp"

namespace v5 {
Path frame_worker_receipt_path(const std::string &proposal_pin);
J frame_worker_receipt(const Path &proposal, const J &report);
J plan_frame_execution(const J &report, const Path &parent, const Path &proposal,
                       const J &identity, Json::Int64 start);
void materialize_frame_inputs(const J &batch, const Path &root);
void verify_frame_dispatch(const J &batch);
std::vector<Path> frame_qualification_mounts(const J &batch, const Path &work);
void qualify_frame_metadata(const J &batch, const std::string &name, const Path &work, const Path &out);
}
