#pragma once

#include <cstddef>
#include <vector>
#include <span>
#include <optional>
#include <stdexcept>
#include <mdp/feedhandler/MarketDataSink.h>

namespace mdp::test{

class FakeSink{
public:
    std::vector<std::vector<Trade>> batches;
    std::size_t submit_calls{};
    std::optional<std::size_t> fail_on_submit;

    void submit(std::span<const Trade> trades){
        ++submit_calls;
        if (fail_on_submit == submit_calls)
            throw std::runtime_error{"Submission failure"};
        batches.emplace_back(trades.begin(), trades.end());
    }
};

static_assert(feedhandler::MarketDataSink<FakeSink>);
}