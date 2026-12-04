#pragma once

#include <cstdint>
#include <string>
#include <chrono>

namespace mdp{
// Modeled after Databento + Coinbase Trade Schemas
// evaluate alignas(64) when Instruments Table is implemented
struct Trade {
    enum class Side : std::uint8_t { NONE, BUY, SELL,};
    std::uint64_t   trade_id;
    std::string    price;      // std::int64_t
    std::string   quantity;   // std::uint64_t
    std::string     product_id; // ToDo: Instrument Table
    Side            side;
    std::chrono::sys_time<std::chrono::nanoseconds> ts_event;
    std::chrono::sys_time<std::chrono::nanoseconds> ts_recv;
};
}