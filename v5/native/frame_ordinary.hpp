#pragma once
#include "pilot.hpp"

namespace v5 {
inline constexpr auto frame_view = "frame_metadata";
inline constexpr auto frame_record = "evidence/frame-metadata/ordinary-review.json";
inline constexpr auto frame_profile = "unllm.frame-metadata-ordinary/1";
J qualify_frame_ordinary(const Path &decision, const std::string &pin, bool preflight);
J frame_ordinary_cases(const J &source, const J &job);
J verify_frame_ordinary_catalog(const Path &package, const J &manifest);
J publish_frame_ordinary(const Path &parent, const Path &work, const J &review);
}
