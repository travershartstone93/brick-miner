#pragma once
#include "common.hpp"

namespace v5 {
miner::J retained_binding_job(const miner::Path &registry, const std::string &target,
                              const std::string &registry_pin = {});
std::string archive_member(const miner::J &source, const std::string &name);
miner::Path arch_keyring(const miner::Path &stage);
std::string signed_build_info(const miner::J &src, const miner::Path &recipe,
                              const miner::Path &ring);
std::string package_info(const miner::J &src, const std::string &name);
miner::J runtime_files(const miner::Path &bundle, const miner::Path &base,
                       const miner::Strings &files);
miner::Strings duckdb_sandbox(const miner::Path &exe,
                              const miner::Path &directory,
                              const miner::Path &bundle);
void retain_adapter(const miner::Path &stage, const miner::Path &bundle,
                    const miner::Path &origin, const miner::J &src,
                    const miner::J &binding, const miner::J &provenance,
                    const std::string &git_adapter);
void retain_provider_abi(const miner::Path &stage, const miner::Path &bundle,
                         const miner::J &src);
std::string verified_runtime_package(const miner::Path &work,
                                     const miner::J &source);
miner::J complete_file_plan(const miner::Path &bundle, const miner::Path &out,
                            const miner::J &spec, const miner::J &expected);
miner::Path finish_file_stage(const miner::Path &work,
                              const miner::Path &package,
                              const std::string &pin, const std::string &id,
                              const std::string &schema);
miner::Path qualify_archive_names(const miner::Path &package,
                                  const std::string &pin,
                                  const miner::Path &registry,
                                  const std::string &registry_pin);
miner::Path qualify_archive_members(const miner::Path &package,
                                     const std::string &pin,
                                     const miner::Path &registry,
                                     const std::string &registry_pin);
miner::Path qualify_zip_records(const miner::Path &package,
                                const std::string &pin,
                                const miner::Path &registry,
                                const std::string &registry_pin);
miner::Path qualify_tree_records(const miner::Path &package,
                                 const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::Path qualify_json_records(const miner::Path &package,
                                 const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::Path qualify_filter_extension(const miner::Path &package,
                                     const std::string &pin,
                                     const miner::Path &registry,
                                     const std::string &registry_pin);
miner::Path qualify_matching_lines(const miner::Path &package,
                                   const std::string &pin,
                                   const miner::Path &registry,
                                   const std::string &registry_pin);
miner::Path qualify_json_writer(const miner::Path &package,
                                const std::string &pin,
                                const miner::Path &registry,
                                const std::string &registry_pin);
miner::Path qualify_numeric_writer(const miner::Path &package, const std::string &pin,
                                    const miner::Path &registry, const std::string &registry_pin);
miner::J sequence_writer_identities(const miner::Path &package);
miner::J file_binding_identity(const miner::J &row, const miner::Path &bundle);
miner::Path binding_header(const miner::Path &bundle, const std::string &name);
void project_binding_records(const miner::Path &stage);
void verify_binding_records(const miner::Path &stage, const miner::J &bindings);
void add_exact_binding_table(const miner::Path &database, const miner::J &bindings);
void verify_exact_binding_table(const miner::Path &database, const miner::J &bindings);
miner::J file_contract(const miner::Path &stage, const miner::Path &package,
                       const miner::J &record, const miner::J &source,
                       const miner::Path &registry);
miner::Path seal_file_qualification(const miner::Path &work,
                                    const miner::Path &package,
                                    const std::string &pin, miner::J bindings,
                                    Json::ArrayIndex selected,
                                    const miner::J &contract);
miner::J file_qualification_tools();
enum class JsonFileProbe { direct_reader, direct_writer, emitted };
void apply_probe_file_limit(miner::Strings &argv, const std::string &fault);
void verify_signed_json_records(const miner::J &records);
miner::J observe_removed_json_sink(const miner::Path &bundle, const miner::Path &out,
                                  const miner::J &spec, const miner::J &binding);
miner::J observe_json_file(const miner::Path &exe, const miner::Path &dir,
                            const miner::J &test, JsonFileProbe probe, bool existing = false,
                            const std::string &input = {});
miner::J emit_json_file_suite(const miner::Path &work, const miner::Path &catalog,
                               const std::string &name, const miner::J &spec,
                               const miner::J &chain, const miner::J &tests);
miner::J run_planned_json_file_suite(const miner::Path &directory, const miner::Path &executable,
                                     const miner::J &provider, const miner::J &chain, const miner::J &tests);
miner::J archive_file_value_cases(const miner::Path &archive, const miner::Path &work);
std::string file_value_reader_route(const miner::J &ports, bool needs_parameters);
miner::Path replay_file_values(const miner::Path &package, const std::string &pin,
                              const miner::Path &regular);
miner::Path replay_integer_file_values(const miner::Path &package, const std::string &pin,
    const miner::Path &regular, const miner::Path &writer_manifest, const std::string &writer_pin);
miner::Path qualify_retained_file_values(const miner::Path &package, const miner::Path &regular,
    const miner::Path &packet, const miner::Path &approval, const std::string &approval_pin,
    const miner::Path &integer_writer, const miner::Path &prior_receipt = {},
    const std::string &prior_pin = {});
miner::J pending_file_value_admission(const miner::Path &package, const std::string &pin,
    const miner::Path &regular, const miner::Path &inventory, const std::string &inventory_pin,
    const miner::Path &registry, const std::string &registry_pin, const miner::Path &review,
    const miner::J &manifest, const std::string &git_leads_pin);
miner::Path review_file_value_admission(const miner::Path &package, const std::string &pin,
    const miner::Path &regular, const miner::Path &inventory, const std::string &inventory_pin,
    const miner::Path &registry, const std::string &registry_pin, const miner::Path &input,
    const std::string &input_pin, const std::string &git_leads_pin);
void make_directory_case(const miner::Path &dir, const miner::J &fixture);
miner::J observe_directory_cases(const miner::Path &exe, const miner::Path &work,
                                 const miner::J &cases);
miner::Path qualify_schedule(const miner::Path &package, const std::string &pin,
                              const miner::Path &registry, const std::string &registry_pin);
miner::Path qualify_nested_writer(const miner::Path &package, const std::string &pin,
                                   const miner::Path &registry,
                                   const std::string &registry_pin);
miner::Path qualify_named_writer(const miner::Path &package, const std::string &pin,
                                  const miner::Path &registry, const std::string &registry_pin);
miner::Path qualify_named_sets_writer(const miner::Path &package, const std::string &pin,
                                       const miner::Path &registry, const std::string &registry_pin);
miner::Path qualify_xml_attributes(const miner::Path &package, const std::string &pin,
                                    const miner::Path &registry,
                                    const std::string &registry_pin);
miner::Path qualify_xml_text(const miner::Path &package, const std::string &pin,
                              const miner::Path &registry, const std::string &registry_pin);
miner::Path qualify_xml_names(const miner::Path &package, const std::string &pin,
                               const miner::Path &registry, const std::string &registry_pin);
miner::Path qualify_xml_paths(const miner::Path &package, const std::string &pin,
                               const miner::Path &registry, const std::string &registry_pin);
miner::Path qualify_text_column(const miner::Path &package, const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::J path_client_environment(const miner::Path &exe, miner::J tools);
miner::Path qualify_parent_paths(const miner::Path &package,
                               const std::string &pin,
                               const miner::Path &registry,
                               const std::string &registry_pin);
miner::Path qualify_nested_lists(const miner::Path &package,
                                const std::string &pin,
                                const miner::Path &registry,
                                const std::string &registry_pin);
miner::Path qualify_named_lists(const miner::Path &package,
                                const std::string &pin,
                                const miner::Path &registry,
                                const std::string &registry_pin);
miner::Path qualify_named_sets(const miner::Path &package, const std::string &pin,
                               const miner::Path &registry,
                               const std::string &registry_pin);
miner::Path qualify_basenames(const miner::Path &package, const std::string &pin,
                             const miner::Path &registry,
                             const std::string &registry_pin);
void save_file_registry(const miner::Path &stage, const miner::J &source,
                        const miner::Path &registry, const std::string &pin);
miner::Path qualify_recursive_files(const miner::Path &package,
                                    const std::string &pin,
                                    const miner::Path &registry,
                                    const std::string &registry_pin);
miner::Path qualify_uri_reader_at(const miner::Path &package,
                                  const std::string &pin,
                                  const miner::Path &registry,
                                  const std::string &registry_pin,
                                  const miner::Path &destination);
miner::Path qualify_uri_reader(const miner::Path &package,
                               const std::string &pin,
                               const miner::Path &registry,
                               const std::string &registry_pin);
miner::Path qualify_writer(const miner::Path &package, const std::string &pin);
miner::Path qualify_line_reader(const miner::Path &package, const std::string &pin,
                                const miner::Path &registry,
                                const std::string &registry_pin);
miner::Path qualify_tsv_writer(const miner::Path &package,
                               const std::string &pin,
                               const miner::Path &registry,
                               const std::string &registry_pin);
miner::J replay_binding_usage(const miner::Path &snapshot,
                              const std::string &pin);
miner::J rank_supplied_usage(const miner::Path &audit, const std::string &audit_pin,
                            const miner::Path &snapshot, const std::string &ledger_pin);
miner::J rank_job_usage(const miner::J &job);
miner::J select_ranked_scope(const miner::Path &package, const std::string &pin,
                            const miner::J &priority, const miner::J &job);
miner::J review_ranked_stages(const miner::Path &package, const std::string &pin,
                             const std::string &target,
                             const miner::Strings &manifests);
miner::J review_binding_stage(const miner::Path &package, const std::string &pin,
                              const miner::J &scope, const miner::J &binding);
miner::J review_scoped_file_registration(const miner::J &registry, const miner::J &scope);
miner::J detached_manifest(const miner::Path &stage, const std::string &pin,
                            const std::string &parent, const std::string &schema);
void check_test_receipt(const miner::Path &stage, const miner::J &files);
miner::J review_scoped_json_writer(const miner::Path &package, const std::string &pin,
                                   const miner::J &scope);
void verify_scoped_json_records(const miner::J &records, const miner::J &writer);
miner::J review_read_alias(const miner::Path &package, const std::string &pin,
                            const miner::J &alias, const miner::J &raw);
miner::Path audit_named_lists_alias(const miner::Path &package, const std::string &pin,
                                    const miner::Path &registry, const std::string &registry_pin);
miner::Path qualify_named_sets_alias(const miner::Path &package, const std::string &pin,
                                    const miner::Path &registry,
                                    const std::string &registry_pin);
miner::Path qualify_nested_lists_alias(const miner::Path &package, const std::string &pin,
                                       const miner::Path &registry,
                                       const std::string &registry_pin);
miner::Path qualify_reverse_groups(const miner::Path &package, const std::string &pin,
                                    const miner::Path &registry, const std::string &registry_pin);
miner::Path qualify_object_keys(const miner::Path &package, const std::string &pin,
                                 const miner::Path &registry, const std::string &registry_pin);
miner::J reconcile_active_bindings(const miner::Path &package, const std::string &pin,
                                  const miner::Path &registry,
                                  const std::string &registry_pin);
miner::Path review_staged_bindings(const miner::Path &package, const std::string &pin,
                                   const miner::Path &registry,
                                   const std::string &registry_pin,
                                   const miner::Path &parent = {});
struct CurrentContractImportReview {
  miner::Path file;
  std::string pin;
  miner::J (*verify_numeric)(const miner::Path &, const std::string &) = nullptr;
};
miner::J preflight_reviewed_bindings(const miner::Path &parent, const std::string &pin,
                                     const miner::Path &registry, const std::string &registry_pin,
                                     const std::string &selection, bool batch,
                                     const CurrentContractImportReview &review = {});
miner::Path stage_reviewed_bindings(const miner::Path &parent, const std::string &pin,
                                    const miner::Path &registry, const std::string &registry_pin,
                                    const std::string &selection, bool batch,
                                    const CurrentContractImportReview &review = {});
miner::Path stage_qualified_archives(const miner::Path &parent, const std::string &pin,
                                    const miner::Path &regular, const miner::Path &registry,
                                    const std::string &registry_pin);
miner::Path prepare_qualified_batch(const miner::Path &package, const std::string &pin,
                                    const miner::Path &regular, const miner::Path &registry,
                                    const std::string &registry_pin, const std::string &selection);
miner::J review_xpath_matrix(const miner::Path &bundle, const miner::Path &archive,
                              const miner::Path &work, const miner::J &binding,
                              const miner::J &raw, const miner::J &member, const miner::J &approval,
                              const miner::J &runtime, const std::string &runtime_info_pin,
                              const miner::J &writer);
miner::Path stage_qualified_batch(const miner::Path &parent, const std::string &pin,
                                  const miner::Path &regular, const miner::Path &registry,
                                  const std::string &registry_pin, const std::string &selection);
miner::Path dispatch_active_inventory(const miner::Path &package, const std::string &pin,
                                      const miner::Path &regular, const miner::Path &inventory,
                                      const std::string &inventory_pin, const miner::Path &registry,
                                      const std::string &registry_pin);
miner::J verified_active_cohort(const miner::Path &package, const std::string &pin,
                                const miner::Path &regular, const miner::Path &inventory,
                                const std::string &inventory_pin, const miner::Path &registry,
                                const std::string &registry_pin);
miner::Path discover_pending_sources(const miner::Path &package, const std::string &pin,
                                     const miner::Path &regular, const miner::Path &inventory,
                                     const std::string &inventory_pin, const miner::Path &registry,
                                     const std::string &registry_pin);
miner::Path prepare_pending_source_review(const miner::Path &package, const std::string &pin,
                                           const miner::Path &regular, const miner::Path &inventory,
                                           const std::string &inventory_pin, const miner::Path &registry,
                                           const std::string &registry_pin, const miner::Path &git_leads,
                                           const std::string &git_leads_pin);
miner::Path qualify_filter_records(const miner::Path &package,
                                   const std::string &pin,
                                   const miner::Path &registry,
                                   const std::string &registry_pin);
miner::Path qualify_report_fields(const miner::Path &package,
                                 const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::Path qualify_group_rows(const miner::Path &package,
                               const std::string &pin,
                               const miner::Path &registry,
                               const std::string &registry_pin);
miner::Path qualify_column(const miner::Path &package, const std::string &pin,
                            const miner::Path &registry,
                            const std::string &registry_pin);
miner::Path qualify_select_group_row(const miner::Path &package,
                                     const std::string &pin,
                                     const miner::Path &registry,
                                     const std::string &registry_pin);
miner::Path qualify_tab_records(const miner::Path &package, const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::Path qualify_aggregate_groups(const miner::Path &package,
                                     const std::string &pin,
                                     const miner::Path &registry,
                                     const std::string &registry_pin);
miner::Path qualify_annotate_group_measure(const miner::Path &package,
                                           const std::string &pin,
                                           const miner::Path &registry,
                                           const std::string &registry_pin);
miner::Path qualify_derive_integer(const miner::Path &package,
                                   const std::string &pin,
                                   const miner::Path &registry,
                                   const std::string &registry_pin);
miner::Path qualify_order_records(const miner::Path &package,
                                   const std::string &pin,
                                   const miner::Path &registry,
                                   const std::string &registry_pin);
miner::Path qualify_rank_records(const miner::Path &package,
                                  const std::string &pin,
                                  const miner::Path &registry,
                                  const std::string &registry_pin);
miner::Path qualify_previous_field(const miner::Path &package,
                                    const std::string &pin,
                                    const miner::Path &registry,
                                    const std::string &registry_pin);
miner::Path qualify_running_total(const miner::Path &package,
                                    const std::string &pin,
                                    const miner::Path &registry,
                                    const std::string &registry_pin);
miner::Path qualify_first_items(const miner::Path &package,
                                 const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::Path qualify_last_items(const miner::Path &package,
                               const std::string &pin,
                               const miner::Path &registry,
                               const std::string &registry_pin);
miner::Path qualify_filter_membership(const miner::Path &package,
                                      const std::string &pin,
                                      const miner::Path &registry,
                                      const std::string &registry_pin);
miner::Path qualify_detached_row(const std::string &target,
                                 const miner::Path &package,
                                 const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin,
                                 const miner::Path &work);
miner::Path qualify_first_matching_field(const miner::Path &package,
                                         const std::string &pin,
                                         const miner::Path &registry,
                                         const std::string &registry_pin);
miner::Path qualify_csv_records(const miner::Path &package,
                                 const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::Path qualify_uri_records(const miner::Path &package,
                                 const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::Path qualify_sqlite_records(const miner::Path &package,
                                    const std::string &pin,
                                    const miner::Path &registry,
                                    const std::string &registry_pin);
miner::Path qualify_xml_records(const miner::Path &package,
                                 const std::string &pin,
                                 const miner::Path &registry,
                                 const std::string &registry_pin);
miner::J file_argument_scope(const miner::J &arguments,
                              const miner::J &parameters);
miner::Path binding_identity_fixture(const miner::Path &package,
                                     const std::string &pin);
} // namespace v5
