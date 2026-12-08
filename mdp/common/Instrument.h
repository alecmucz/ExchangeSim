#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace mdp{
// One row of the secmaster instruments table, keyed by raw_symbol in InstrumentMap
struct Instrument {
    std::int32_t    instrument_id;
    std::int16_t    price_scale;
    std::int16_t    size_scale;
};

using InstrumentMap = std::unordered_map<std::string, Instrument>;
}
