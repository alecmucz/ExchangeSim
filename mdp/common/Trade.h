#pragma once

#include <cstdint>
#include <string>
#include <chrono>

namespace mdp{
// Modeled after Databento + Coinbase Trade Schemas
// ToDo: evaluate alignas(64)
struct Trade {
    enum class Side : std::uint8_t { NONE, BUY, SELL,};
    std::chrono::sys_time<std::chrono::nanoseconds> ts_event;
    std::chrono::sys_time<std::chrono::nanoseconds> ts_recv;
    std::int64_t  price;
    std::uint64_t size;
    std::uint64_t trade_id;
    std::int32_t  instrument_id;
    Side          side;
};
}