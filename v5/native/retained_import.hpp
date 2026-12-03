#pragma once
#include "pilot.hpp"

namespace v5 {
inline constexpr auto retained_import_manifest = "evidence/retained-parent-manifest.json";
inline constexpr auto retained_import_archive = "evidence/retained-binding";
inline constexpr auto retained_import_record = "evidence/retained-import.json";
inline constexpr auto current_import_record = "evidence/current-contract-import/receipt.json";

struct RetainedImport {
  J parent_manifest;
  J record;
  J contract;
  J ports;
};

J retained_import_interface(bool batch = false);
J retained_import_items(const J &record);
J approved_source_entry(const J &registry, const J &id);
std::string retained_import_path(const J &binding);
RetainedImport describe_retained_import(const Path &package, const std::string &parent_pin,
                                        const std::string &detached_pin,
                                        const std::string &archive_path = retained_import_archive);
void verify_retained_import(const Path &package, J manifest, J contracts);
void rebuild_review_projections(const Path &package, const Path &reader);
} // namespace v5
