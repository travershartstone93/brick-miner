#pragma once
#include "common.hpp"
#include "measurement_discovery.hpp"

namespace v5 {
struct DiscoveryModule {
  std::string name;
  miner::J registration, source;
  miner::Path policy;
};
DiscoveryModule registered_module(const miner::J &registry, const std::string &name);
miner::J scan_public_callables(const DiscoveryModule &module);
void verify_public_callable_source(const DiscoveryModule &module, const miner::J &packet);
miner::J declaration_sites(const miner::J &source, const miner::J &rows);

miner::J rank_upstream_declarations(const miner::Path &policy, const std::string &policy_pin,
                                   const miner::Path &demand, const std::string &demand_pin,
                                   const miner::J &measurement = {},
                                   std::string_view measurement_schema = measurement_screen_schema);
void verify_declaration_ranking(const miner::Path &policy, const std::string &policy_pin,
                                const miner::Path &demand, const std::string &demand_pin,
                                const miner::J &report, const miner::J &measurement = {},
                                std::string_view measurement_schema = measurement_screen_schema);
}
