#pragma once
#include "native_file_program.hpp"

namespace v5 {
inline constexpr auto relational_enrollment = "unllm.relational-enrollment/1";
J relational_trial(const J &release,const J &part,const J &contract,const J &observations);
J relational_observation(const J &arguments,const J &value,const J &provenance);
J relational_postgres_trial(const J &release,const J &part,const J &entry,const J &ledger,
                            const J &observations,const J &provenance);
bool relational_file_cases(const J &input,const J &expected,const J &observations);
}
