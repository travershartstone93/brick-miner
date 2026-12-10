#pragma once

#include "pilot.hpp"
#include <QLibrary>

namespace v5 {

// This is an independent mathematical reference, enabled only by a pinned
// policy. Applications supply signed descriptions, never dynamic symbols.
class RelationalMath {
public:
  explicit RelationalMath(const Path &library);
  J compare(const J &types, const J &result, std::string_view meaning,
            const J &arguments, const J &observed);
  static std::string semantic_group(std::string_view meaning);

private:
  QLibrary library_;
};

} // namespace v5
