#pragma once
#include "reviewed_batch.hpp"

namespace v5 {
J review_current_run_relation(const Path &handoff, const std::string &pin,
                              NumericStageVerifier &verify_numeric);
}
