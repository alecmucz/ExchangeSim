#pragma once

#include <cstdint>
#include <string>
#include <chrono>

namespace mdp{
// Modeled after Databento + Coinbase Trade Schemas
// evaluate alignas(64) when Instruments Table is implemented
struct Trade {
    enum class Side : std::uint8_t { NONE, BUY, SELL,};
    enum class Action : std::uint8_t { NONE, ADD, MODIFY, CANCEL, CLEAR, TRADE, FILL };
    std::uint64_t   trade_id;
    std::int64_t    price;
    std::uint64_t   quantity;
    std::string     product_id; // ToDo: Instrument Table
    Side            side;
    std::chrono::sys_time<std::chrono::nanoseconds> ts_event;
    std::chrono::sys_time<std::chrono::nanoseconds> ts_recv;
};
}