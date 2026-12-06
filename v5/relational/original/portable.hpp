#pragma once
#include "types.hpp"

#include <memory>

namespace original_sql {
class PortableSql {
  struct Impl;
  std::unique_ptr<Impl> impl_;
public:
  PortableSql();
  ~PortableSql();
  J version() const;
  std::optional<J> evaluate(const std::string &rule,const J &arguments) const;
};
}
