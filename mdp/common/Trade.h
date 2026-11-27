#pragma once

#include <cstdint>
#include <string>
#include <chrono>

// Modeled after Databento + Coinbase Trade Schemas
// struct alignas(64) when Instruments Table is implemented ( 80 bytes -> 48 bytes or 56 on mac)
struct Trade {
    enum class Side : std::uint8_t { BUY, SELL,};
    std::uint64_t   trade_id;
    std::int64_t    price;
    std::uint64_t   quantity;
    std::string     product_id; // ToDo: Instrument Table
    Side            aggressor;
    std::chrono::sys_time<std::chrono::nanoseconds> ts_event;
    std::chrono::sys_time<std::chrono::nanoseconds> ts_recv;
};
