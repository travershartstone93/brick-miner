#pragma once
#include "common.hpp"

namespace v5 {
using namespace miner;
J qualify_prefix(const Path &extracted, const Path &out);
J prefix_requirement(const J &fixture);
J prefix_argument_controls(const Path &bundle, const Path &dest);
std::string prefix_fingerprint(const J &trial);
void check_prefix_evidence(const Path &package, const J &contract,
                           const J &binding);
class Database;
std::map<std::string, Strings> index_semantic_ports(const Path &, Database &,
                                                    const J &);
void verify_semantic_index(Database &, const J &);
inline Path v5_root() { return root / "v5"; }
inline Path sample_application() {
  return runs / "project-mining-780_n3ro/run-1/application";
}
const inline std::string api = "reverse_record_bytes",
                         direct = "number_option_prefix";
const inline std::string &base_hash = legacy_catalog_sha256;
std::string compact_hash(const J &j);
const inline Strings sequence_keys = {"sort_lines", "reverse_order",
                                      "unique_lines", "adjacent_unique", "nonempty_lines"};
void qualify_sequences(const Path &extracted, const Path &out, J &report);
J sequence_requirements(const J &cases, const std::string &key);
J ordinary_file_probes(const Path &exe, const Path &dest, const J &cases);
void check_sequence_evidence(const Path &pack, const J &c, const J &binding);
Path probe_program(const Path &logical_output);
std::string digest(const Path &file);
J tree_hashes(const Path &base);
Path verified_base();
J sources();
Path tantivy_reference();
J select_binding(const J &rows, const std::string &capability,
                 const std::string &brick, const std::string &input,
                 const std::string &output);
void inventory(const Path &dest, const std::string &selected_source = {});
void extract(const Path &dest, const std::string &route);
void extract_latch(const Path &dest);
J retained_source(const Path &dest, const std::string &id,
                  const std::string &notice);
void extract_fifo(const Path &dest);
void extract_xxhash(const Path &dest);
void qualify_xxhash(const Path &work, const Path &out);
void check_xxhash_witness(const Path &package, const J &port, const J &contract,
                          const J &binding);
void extract_measures(const Path &dest);
void qualify_measures(const Path &extracted, const Path &dest);
inline constexpr auto numeric_sequence_profile = "unllm.numeric-sequence-qualification/1";
bool reviewed_numeric_pilot(const J &source, const J &binding);
J numeric_direct_join(const Path &bundle, const Path &source_receipt,
                      const Path &client, const Path &oracle, const J &binding,
                      const J &standalone);
J apply_numeric_evidence(J contract, const Path &package, const J &binding);
J semantic_ports(const J &contract, const J &binding, const J &annotation);
void check_semantic_ports(const Path &package, const J &ports,
                          const J &contracts, const J &bindings);
void qualify_fifo(const Path &extracted, const Path &dest);
void emit_fifo(const Path &base, const Path &bundle, const Path &dest);
J class_contract(const Path &package);
J class_schema(J common, const J &interface);
void qualify_latch(const Path &extracted, const Path &dest);
void standalone(const Path &extract, const Path &dest,
                const std::string &route);
void qualify_pilot_api(const Path &work, const Path &out);
J integrate_pilot_api(const Path &out, const Path &bundle, const J &row,
                      const J &direct);
J apply_pilot_api_evidence(J contract, const Path &package, const J &row);
J apply_legacy_pilot_api_evidence(J contract, const Path &package, const J &row);
void check_api_input(const J &src, const J &inputs, const J &extraction,
                     const J &rule, const J &implementation);
void check_xxhash_pilot_evidence(const Path &package, const J &source, const J &direct,
                               const J &standalone, const J &integration);
J pilot_api_join(const Path &bundle, const J &row, const J &standalone);
bool reviewed_pilot_api(const J &source);
inline constexpr auto shared_pilot_api = "unllm.pilot-api-qualification/2";
void integrate(const Path &extract, const Path &dest);
void assemble(const Path &work, const Path &dest);
void validate(const J &c, const J &schema);
J verify(const Path &package, const std::string &hash);
J verify_intake_inventory(const Path &package, const std::string &hash);
J review_projected_contracts(const Path &package, const Path &work);
} // namespace v5
