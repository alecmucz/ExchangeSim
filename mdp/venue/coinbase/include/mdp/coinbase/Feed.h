#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <mdp/common/Instrument.h>
#include <mdp/common/Metrics.h>
#include <mdp/common/Trade.h>
#include <mdp/coinbase/Parser.h>
#include <mdp/coinbase/WebSocketConn.h>
#include <mdp/feedhandler/MarketDataSource.h>

namespace mdp::coinbase{

struct SequenceTracker{
    std::optional<Envelope> last_received;
    std::uint64_t highest_sequence{};
    std::uint64_t gaps{};
    std::uint64_t skipped{};
    std::uint64_t out_of_order{};

    void observe(const Envelope& envelope);
};

class Feed{
private:
    WebSocketConn   conn;
    const InstrumentMap& instruments;
    Parser parser;
    SequenceTracker tracker;
    Metrics* metrics;

    void record(const Envelope& envelope, std::size_t trades,
                std::chrono::sys_time<std::chrono::nanoseconds> ts_recv,
                std::chrono::steady_clock::time_point t0,
                std::chrono::steady_clock::time_point t1);

public:
    Feed(std::string host, std::uint16_t port, std::string path, const InstrumentMap& instruments,
         Metrics* metrics = nullptr):
        conn{std::move(host), port, std::move(path)}, instruments{instruments},
        parser{instruments, metrics}, metrics{metrics}{}

    void connect();
    void next(std::vector<Trade>& trades);
    void close() noexcept;

    const SequenceTracker& sequence() const { return tracker; }

};

static_assert(feedhandler::MarketDataSource<Feed>);
}
