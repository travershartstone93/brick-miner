#pragma once
#include "pilot.hpp"

namespace v5 {
inline const Strings qualified_archives = {"archive_members", "archive_members_zip",
                                           "archive_files", "archive_files_zip"};
inline constexpr auto qualified_records = "qualified-bindings.json";
inline constexpr auto qualified_registry = "evidence/qualified-bindings-registry.json";
inline constexpr auto qualified_parent = "evidence/qualified-bindings-parent-manifest.json";
inline constexpr auto qualified_prior_db = "evidence/qualified-bindings-compatibility.sqlite";
inline constexpr auto qualified_coverage_parent = "evidence/qualified-category-parent.json";
inline constexpr auto qualified_compatibility_coverage = "coverage-compatibility.json";

J qualified_binding_interface();
J reviewed_import_members(const J &batches, const std::string &selection);
J qualified_binding_entry(const Path &package, const J &reviewed, const std::string &regular_pin);
J verify_qualified_binding_evidence(const Path &package, const Path &archive, const Path &registry,
                                    const J &reviewed, const std::string &regular_pin);
J build_qualified_projections(const Path &package, const Path &scratch, const J &document);
J review_qualified_projections(const Path &package, const Path &scratch);
J verify_qualified_bindings(const Path &package, const J &manifest);
J qualified_category_interface(bool historical = false);
void build_qualified_categories(const Path &package, const J &records);
void verify_qualified_categories(const Path &package, const J &parent, const J &records,
                                 const J &category, const J &discovery);
Path stage_qualified_categories(const Path &parent, const std::string &pin);
} // namespace v5
