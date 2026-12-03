#pragma once
#include "common.hpp"

namespace v5 {
using namespace miner;
using NumericStageVerifier = J(const Path &, const std::string &);
Path stage_reviewed_local_batch(const Path &parent, const Path &trial,
                                const Path &selection, const std::string &selection_pin,
                                NumericStageVerifier &verify_numeric);
J verify_reviewed_local_batch(const Path &package, const std::string &pin,
                              const Path &parent, const Path &trial,
                              const Path &selection, const std::string &selection_pin,
                              NumericStageVerifier &verify_numeric);
J stage_reviewed_sibling_catalog(const Path &plan, const std::string &pin,
                                 NumericStageVerifier &verify_numeric);
J verify_reviewed_sibling_catalog(const Path &package, const std::string &pin,
                                  const Path &plan, const std::string &plan_pin,
                                  NumericStageVerifier &verify_numeric);
J current_contract_import_decision(const J &batches, const std::string &selection,
                                   const std::string &scope_pin);
// The ordinary importer supplies a verified preflight from the trusted registry.
Path publish_composed_retained_import(const Path &parent, const J &preflight,
                                      const std::string &registry_bytes, const J &verified_parent_return = {});
J composed_conditional_transfer_disposition(const Path &parent, const std::string &parent_pin,
                                            const Path &package, const std::string &package_pin,
                                            const J &verified_parent_return);
J return_composed_conditional(const Path &parent, const std::string &parent_pin,
                              const Path &package, const std::string &package_pin,
                              const Path &decision, const std::string &decision_pin,
                              NumericStageVerifier &verify_numeric);
Path stage_numeric_additive(const Path &parent, const std::string &parent_pin,
                            const Path &trial, const std::string &trial_pin,
                            NumericStageVerifier &verify_numeric);
J verify_numeric_additive(const Path &package, const std::string &pin,
                          const Path &parent, const std::string &parent_pin,
                          const Path &trial, const std::string &trial_pin,
                          NumericStageVerifier &verify_numeric);
Path stage_reviewed_family_return(const Path &parent, const Path &trial,
                                 const Path &direction, const std::string &direction_pin);
J reviewed_digest_export(const Path &parent, const Path &trial, const std::string &trial_pin,
                         const Path &package = {}, const std::string &pin = {});
J verify_cumulative_digest_catalog(const Path &package, const J &manifest);
J verify_reviewed_family_return(const Path &package, const std::string &pin, const Path &parent,
                               const Path &trial, const Path &direction, const std::string &direction_pin);
std::string prospective_family_export_pin(const J &batch);
J reviewed_family_completion(const Path &work, const J &batch, bool publish, bool terminal);
}
