#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace mdp{
struct Instrument {
    std::int32_t    instrument_id;
    std::int16_t    price_scale;
    std::int16_t    size_scale;
};
/* ToDo: Heterogeneous Lookup via Transparent Function Objects
 * Essentially provide a Hash and KeyEqual (Comparator) to allow
 * string_view key to be used and skip a possible heap allocation.
 * Determine the necessity of this optimization as
 * std::string raw_symbol should always be small enough for
 * Small String Optimization (15 chars in libstdc++).            */

using InstrumentMap = std::unordered_map<std::string, Instrument>;
}
