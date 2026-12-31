#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

namespace mdp{
struct LatencySample {
    std::chrono::sys_time<std::chrono::nanoseconds> ts_recv;
    std::chrono::steady_clock::time_point           t0;
    std::uint64_t                                   trades{};
    std::chrono::nanoseconds                        parse{};    // T1 - T0
    std::optional<std::chrono::nanoseconds>         persist;    // T3 - T2
    std::optional<std::chrono::nanoseconds>         total;      // T3 - T0
};

struct Metrics {
    std::uint64_t messages{};
    std::uint64_t market_trades{};
    std::uint64_t heartbeats{};
    std::uint64_t subscriptions{};
    std::uint64_t other_messages{};
    std::uint64_t snapshots{};
    std::uint64_t updates{};

    std::uint64_t raw_trades{};
    std::uint64_t normalized_trades{};

    std::uint64_t submitted_batches{};
    std::uint64_t submitted_trades{};
    std::uint64_t committed_batches{};
    std::uint64_t failed_batches{};
    std::uint64_t uncertain_batches{};
    std::uint64_t inserted_trades{};
    std::uint64_t conflict_trades{};

    std::vector<LatencySample> samples;
};
}
