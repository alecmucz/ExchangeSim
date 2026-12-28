#pragma once

#include <atomic>
#include <utility>
#include <vector>
#include <optional>
#include <stdexcept>
#include <cstddef>
#include <mdp/feedhandler/MarketDataSource.h>

namespace mdp::test {

class FakeSource {

public:
    std::atomic<bool>& stop;
    std::vector<std::vector<Trade>> batches;

    std::size_t connect_calls{};
    std::size_t next_calls{};
    std::size_t close_calls{};
    bool fail_connect{false};
    std::optional<std::size_t> fail_on_next;


    FakeSource(std::atomic<bool>& stop, std::vector<std::vector<Trade>> batches)
                            : stop{stop}, batches{std::move(batches)} {}

    void connect()
    {
        ++connect_calls;
        if (fail_connect) throw std::runtime_error{"Connection Failure"};
    }

    void next(std::vector<Trade>& out) {
        const auto& batch = batches.at(next_calls++);
        out.insert(out.end(), batch.begin(), batch.end());
        if (fail_on_next == next_calls) throw std::runtime_error{"Ingestion Error"};
        if (next_calls == batches.size()) stop.store(true);
    }

    void close() noexcept { ++close_calls; }
};

static_assert(feedhandler::MarketDataSource<FakeSource>);
}