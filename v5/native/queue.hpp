#pragma once
#include "database.hpp"
#include "pilot.hpp"
namespace v5 {
inline constexpr auto tar_alias_probes = "unllm.tar-listing-alias-probes/1";
inline constexpr auto decoded_text_probes = "unllm.decoded-text-probes/1";
struct Job {
  std::string name, source, route, stream;
  unsigned score;
  Strings parents;
};
std::vector<Job> pilot_jobs(const J &registry);
J environment_pins();
J plan_backfill(const J &registry, const Path &package, const std::string &pin,
                const std::string &profile_id);
J plan_unattended(const J &registry, const Path &package, const std::string &pin,
                  const Path &catalog, const std::string &catalog_pin,
                  const Path &gap_batch, const std::string &gap_pin, const Path &producer_root,
                  const std::string &discovery_module, const J &cohort = {});
Path reserve_exploratory_run(const Path &package, const std::string &pin,
                             const Path &catalog, const std::string &catalog_pin);
void prepare_exploratory_queue(const Path &work);
J plan_pickup_update(const Path &work);
std::vector<Job> backfill_jobs(const J &batch, const J &registry);
void qualify_batch_member(const J &batch, const std::string &name, const Path &out);
void qualify_tar_alias(const J &batch, const J &candidate, const Path &out);
void qualify_decoded_text(const J &batch, const J &candidate, const Path &out);
J worker_step(const std::string &name, const Path &work, const Path &out);
Result launch(const Job &job, const Path &work, const Path &out,
              const J &limits);
void initialize_queue(const Path &work, const J &batch = J{});
void check_queue_space(const Path &work, const J &limits);
J queue_status(const Path &work);
J verified_terminal_family_ledger(const Path &work, const J &batch);
void advance(const Path &work, unsigned max_steps);
void cancel_queue(const Path &work);
} // namespace v5
