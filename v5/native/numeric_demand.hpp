#pragma once
#include "common.hpp"

namespace v5 {
using namespace miner;
J observe_numeric_sequence(const Path &bundle, const Path &program,
                           const Path &client, const Path &oracle, const J &row,
                           const Path &dependencies);
J qualify_json_file_reader(const Path &work, const Path &program, const Path &client,
                           const J &binding, const J &cases, const Path &dependencies);
J verify_linked_library(const Path &program, const Path &library, const J &pin);
Path qualify_numeric_demand(const Path &parent, const std::string &pin,
                            const Path &handoff, const Path &screen);
J verify_numeric_demand(const Path &package, const std::string &pin);
Path stage_numeric_additive(const Path &parent, const std::string &parent_pin,
                            const Path &trial, const std::string &trial_pin);
J verify_numeric_additive(const Path &package, const std::string &pin,
                          const Path &parent, const std::string &parent_pin,
                          const Path &trial, const std::string &trial_pin);
}
