#pragma once
#include "pilot.hpp"

namespace v5 {
J reviewed_release_decision(const Path &path, const std::string &pin, const char *route, const char *schema);
J publish_regular_release_candidate(const Path &decision, const std::string &pin);
J verify_regular_release_catalog(const Path &package, const J &manifest);
}
