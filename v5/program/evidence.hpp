#pragma once
#include "common.hpp"
#include <string_view>

namespace miner::program {
struct Source {
  J registration;
  std::map<std::string,std::string> files;
  J location(const std::string &member,unsigned line=0) const;
  const std::string &read(const std::string &member) const;
};
Path verify_pin(const J &pin,unsigned limit_mib=64);
J pinned_json(const J &pin,unsigned limit_mib=64);
Source materialize(const J &entry);
J evidence(const J &registry,const std::string &pin,const J &partition,const std::string &partition_pin,
           std::string_view phase);
J literal_comparisons(const Source &source,const std::set<std::string> &programs);
void add_literal_tables(const Source &source,const std::set<std::string> &programs,J &results);
J registered_media_modules(const Source &source);
J discover_programs(const J &scope,const std::string &pin,unsigned quota,bool interpreters=false);
}
