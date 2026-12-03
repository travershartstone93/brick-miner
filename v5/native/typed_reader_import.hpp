#pragma once
#include "pilot.hpp"

namespace v5 {
J stage_reviewed_typed_reader(const Path &decision, const std::string &pin);
J lookup_reviewed_typed_reader(const Path &package, const std::string &pin, const J &query);
}
