#pragma once
#include "reviewed_batch.hpp"

namespace v5 {
J review_current_run_relation(const Path &handoff, const std::string &pin,
                              NumericStageVerifier &verify_numeric);
J verify_current_run_relation_evidence(const Path &review, const std::string &pin,
                                       const Path &package, const std::string &package_pin,
                                       const std::string &selection, NumericStageVerifier &verify_numeric,
                                       J *verified_parent_return = nullptr);
}
