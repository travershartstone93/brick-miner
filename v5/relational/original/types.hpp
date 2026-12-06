#pragma once
#include "common.hpp"

#include <optional>

namespace original_sql {
using namespace miner;
struct Type {
  std::string base;
  unsigned size=0, scale=0;
  std::vector<Type> child;
  std::string sql() const;
  bool operator==(const Type &) const = default;
};
std::optional<Type> read_type(const std::string &text);
bool concrete(const Type &type);
Type instantiate(Type type,const Type &generic,unsigned array_size);
std::string uppercase(std::string text);
std::string lowercase(std::string text);
bool callable_name(std::string_view name);
bool number_like(const Type &type);
std::optional<Type> natural_type(const J &value,unsigned depth=0);
bool bounded(const J &value,unsigned depth=0);
J wire_array(const std::string &tag,const J &items);
}
