#pragma once
#include "types.hpp"

namespace original_sql {
constexpr unsigned max_rows=36;
struct Profile {
  std::string id,name,kind,factory,selection;
  J part, catalog, source, roles, descriptions;
  std::vector<Type> types;
};
struct Seed {
  J arguments,expected,origin;
  std::string result_type;
  bool upstream=false;
};
using Seeds=std::map<std::string,std::vector<Seed>>;
std::vector<std::string> hold_reasons(const Profile &profile);
bool cheap_domain(const Profile &profile,const J &args);
J grid(const Profile &profile,const std::string &seed,unsigned limit,const std::vector<Seed> &donors,
       const std::set<std::string> &reserved,std::set<std::string> &reserved_skips);
std::optional<J> independent_value(const Profile &profile,const J &args,std::string &law);
std::string argument_key(const J &args);
}
