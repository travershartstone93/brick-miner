#pragma once
#include "family_batch.hpp"
#include "bundle.hpp"

namespace v5 {
inline constexpr auto bulk_dispatch = "unllm.bulk-qualification-dispatch/1";
inline constexpr auto bulk_view = "bulk_qualification";
inline constexpr auto bulk_successor_view = "bulk_qualification_successor";
inline constexpr auto bulk_record = "evidence/bulk-qualification/return.json";
inline constexpr auto bulk_union_view = "bulk_frame_union";
J publish_bulk_frame_union(const Path &proposal,const std::string &pin);
J verify_bulk_frame_union(const Path &package,const J &manifest);
J reviewed_bulk_discovery(const Path &discovery,const std::string &pin);
J gmp_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin);
std::string gmp_candidate_header(const J &candidate,const J &runtime);
J mpfr_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin);
std::string mpfr_candidate_header(const J &candidate,const J &runtime,const J &gmp);
J review_bulk_eligibility(const Path &catalog,const std::string &pin,const Path &inventory,const std::string &inventory_pin);
J native_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin);
std::string native_candidate_header(const J &candidate,const J &runtime,bool validation = false);
J native_mismatches(const J &test,const J &observed);
inline constexpr auto stdlib_bulk_profile = "stdlib-conformance-batch";
J stdlib_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin);
J stdlib_sequence_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin);
std::string stdlib_candidate_header(const J &candidate,bool validation = false);
inline constexpr auto gsl_bulk_profile = "gsl-scalar-batch";
J gsl_dispatch_preflight(const J &authority,const Path &inventory,const std::string &inventory_pin);
std::string gsl_candidate_header(const J &candidate,const J &runtime);
inline constexpr auto corpus_plan_schema = "unllm.corpus-mining-plan/1";
inline constexpr auto corpus_program_profile = "program-source-text";
J corpus_discovery_preflight(const Path &file,const std::string &plan_pin);
J corpus_preflight_envelope(const Path &file,const std::string &plan_pin);
J source_campaign_decision(const J &plan,const J &campaign);
std::string corpus_program_header(const J &candidate);
Files corpus_archive_members(const Path &path,const std::set<std::string> &wanted,
                             std::size_t max_member=512*1024);
J prepare_bulk_gmp(const Path &catalog,const std::string &catalog_pin,const Path &handoff,
                   const std::string &handoff_pin,const Path &gir_handoff = {},const std::string &gir_pin = {});
J bulk_preflight(const Path &approval, const std::string &pin, const Path &discovery, const std::string &discovery_pin);
Path reserve_bulk_qualification(const Path &approval, const std::string &pin, const Path &discovery,
                                const std::string &discovery_pin);
J bulk_queue_batch(const J &preflight, const J &identity, Json::Int64 started, const J &recovery = {});
inline std::set<Path> bulk_runtime_files(const J &runtimes) {
  check(runtimes.isObject(),"Bulk runtime registry must be an object");
  std::set<Path> files;
  for (const auto &entry : runtimes) {
    const Path path=entry["path"].asString();
    check(path.is_absolute() && fs::is_regular_file(path),"Missing frozen bulk runtime "+path.string());
    files.insert(path);
  }
  return files;
}
void verify_bulk_dispatch(const J &batch, const Path &work);
void qualify_bulk_member(const J &batch, const std::string &job, const Path &work, const Path &out);
J finish_bulk_qualification(const Path &work);
J export_measured_bulk(const Path &work,const Path &worker);
J publish_bulk_catalog(const Path &work,const J &summary,const J &batch);
J verify_bulk_catalog(const Path &package,const J &manifest);
}
