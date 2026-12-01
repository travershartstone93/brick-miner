#pragma once
#include "common.hpp"

namespace v5 {
inline constexpr auto legacy_measurement_screen_schema = "brick-miner.measured-api-screen/1";
inline constexpr auto measurement_screen_schema = "brick-miner.measured-api-screen/2";
miner::J measurement_request(const miner::J &task, const miner::J &vocabulary,
                             const std::string &vocabulary_pin);
miner::J screen_measurements(const miner::J &request, const miner::J &declarations,
                            const std::map<std::string, std::string> &headers,
                            const std::string &scope, const miner::J &pins, unsigned raw_matches,
                            std::string_view schema);
void verify_measurement_screen(const miner::J &request, const miner::Path &archive,
                              const miner::J &report, std::string_view schema);
}
