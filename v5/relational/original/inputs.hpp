#pragma once
#include "profile.hpp"

namespace original_sql {
struct Part {
  std::string key;
  J material, source;
};
struct Study {
  J plan, registry, archive, prior, catalog, overlap;
  std::vector<Part> parts;
  Seeds seeds;
  std::map<std::string,std::set<std::string>> reserved;
  J exclusions;
  Path worker,runtime;
};
Study load_study(const J &plan,const Path &run);
J fixed_names(const Study &study);
std::vector<J> metadata_for(const Part &part,const std::map<std::string,std::vector<J>> &catalog);
std::vector<Profile> select_profiles(const Study &study,const Part &part,const std::vector<J> &metadata);
void increment(J &counts,const std::string &name);
}
