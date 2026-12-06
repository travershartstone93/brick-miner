#pragma once
#include "evidence.hpp"

namespace miner::program {
struct FormulaParameter {std::string kind,name;bool optional=false;};
struct FormulaStandard {
  std::string section,summary,syntax,result;
  unsigned line=0;
  std::vector<FormulaParameter> parameters;
};
std::map<std::string,FormulaStandard> openformula(const Path &standard);
J formula_arguments(const FormulaStandard &standard,std::string_view abi);
J formula_manifest(const J &packet,const std::string &packet_sha,const J &partition,
                   std::string_view phase,const Path &scratch);
J boxed_selection(const J &manifest,const std::string &pin);
}
