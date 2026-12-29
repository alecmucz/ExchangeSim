#include <benchmark/benchmark.h>
#include <mdp/coinbase/Parser.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <string>
#include <vector>

namespace mdp::bench{

using namespace std::chrono;
using namespace coinbase;

namespace {
    constexpr sys_time<nanoseconds> ts_recv = sys_days{year{2026}/December/28} + 16h + 2min;

    std::vector<std::string> load_messages(){
        std::ifstream file{MDP_BENCHMARK_FIXTURES_DIR "/coinbase/market_trades.jsonl"};
        std::vector<std::string> messages;
        for (std::string line; std::getline(file, line);)
            messages.push_back(line);
        return messages;
    }
}

void ParserDecode_MarketTrades(benchmark::State& state){
    const InstrumentMap instruments{
        {"BTC-USD", {.instrument_id = 1, .price_scale = 3, .size_scale = 9}},
        {"ETH-USD", {.instrument_id = 2, .price_scale = 3, .size_scale = 9}}
    };
    const auto messages = load_messages();
    Parser parser{instruments};
    std::vector<Trade> trades;

    std::size_t bytes = 0, btc = 0, eth = 0;
    for (const auto& message : messages){
        trades.clear();
        parser.decode(message, trades, ts_recv);
        bytes += message.size();
        btc += std::ranges::count(trades, 1, &Trade::instrument_id);
        eth += std::ranges::count(trades, 2, &Trade::instrument_id);
    }
    if (messages.size() != 290 || btc != 783 || eth != 145){
        state.SkipWithError("Unexpected fixture workload");
        return;
    }

    for (auto _ : state){
        for (const auto& message : messages){
            trades.clear();
            auto envelope = parser.decode(message, trades, ts_recv);
            benchmark::DoNotOptimize(envelope);
            benchmark::DoNotOptimize(trades.data());
            benchmark::ClobberMemory();
        }
    }

    using benchmark::Counter;
    const auto message_count = static_cast<double>(messages.size());
    state.counters["messages/s"] = Counter(message_count, Counter::kIsIterationInvariantRate);
    state.counters["trades/s"]   = Counter(static_cast<double>(btc + eth), Counter::kIsIterationInvariantRate);
    state.counters["avg_cpu_seconds/message"] =
        Counter(message_count, Counter::kIsIterationInvariantRate | Counter::kInvert);
    state.SetBytesProcessed(state.iterations() * static_cast<benchmark::IterationCount>(bytes));
}
BENCHMARK(ParserDecode_MarketTrades)->Unit(benchmark::kMicrosecond);

}
