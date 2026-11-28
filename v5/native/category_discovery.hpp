#pragma once
#include "pilot.hpp"

namespace v5 {
bool category_discovery_member(const std::string &path);
J category_discovery_interface(bool include_classes = true);
void build_category_discovery(const Path &package, const std::vector<Strings> &bindings,
                              const std::vector<Strings> &facets, const J &classes);
void verify_category_discovery(const Path &package, const std::vector<Strings> &bindings,
                               const std::vector<Strings> &facets, const J &classes,
                               bool include_classes);
J review_category_discovery(const Path &package, const Path &work);
} // namespace v5
