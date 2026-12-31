#pragma once

#include "simdjson.h"
#include <mdp/common/Trade.h>
#include <chrono>
#include <cstdint>
#include <string_view>
#include <vector>
#include <mdp/common/Instrument.h>
#include <mdp/common/Metrics.h>

namespace mdp::coinbase{
    inline constexpr std::string_view VENUE = "coinbase";

    enum class Channel : std::uint8_t { Nil, MarketTrades, Heartbeats, Subscriptions };
    enum class Event   : std::uint8_t { NONE, SNAPSHOT, UPDATE };

    struct Envelope {
        std::uint64_t sequence_num;
        std::chrono::sys_time<std::chrono::nanoseconds> ts_sent;
        Channel channel;
        Event event;
    };

    class Parser{
    private:
        simdjson::ondemand::parser parser;
        const InstrumentMap& instrument_map;
        Metrics* metrics;

    public:
        explicit Parser(const InstrumentMap& inst_map, Metrics* metrics = nullptr)
            : instrument_map(inst_map), metrics(metrics) {};
        Envelope decode(std::string_view input, std::vector<Trade>& buffer,
                        std::chrono::sys_time<std::chrono::nanoseconds> ts_recv);
    };
}
