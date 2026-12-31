#include <benchmark/benchmark.h>
#include <mdp/coinbase/Feed.h>
#include <mdp/feedhandler/MarketFeed.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <span>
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

    class ReplaySource{
    private:
        const std::vector<std::string>& messages;
        std::atomic<bool>& stop;
        Parser parser;
        SequenceTracker tracker;
        std::size_t position{};

    public:
        ReplaySource(const std::vector<std::string>& messages, const InstrumentMap& instruments,
                     std::atomic<bool>& stop)
            : messages{messages}, stop{stop}, parser{instruments} {}

        void connect(){
            tracker = {};
            position = 0;
            stop.store(false);
        }

        void next(std::vector<Trade>& trades){
            auto envelope = parser.decode(messages[position++], trades, ts_recv);
            benchmark::DoNotOptimize(envelope);
            tracker.observe(envelope);
            if (position == messages.size()) stop.store(true);
        }

        void close() noexcept {}

        const SequenceTracker& sequence() const { return tracker; }
    };

    struct CountingSink{
        std::size_t batches{};
        std::size_t trades{};

        void submit(std::span<const Trade> batch){
            ++batches;
            trades += batch.size();
            benchmark::DoNotOptimize(batch.data());
            benchmark::ClobberMemory();
        }
    };

    struct InstrumentSink{
        std::size_t btc{};
        std::size_t eth{};

        void submit(std::span<const Trade> batch){
            btc += std::ranges::count(batch, 1, &Trade::instrument_id);
            eth += std::ranges::count(batch, 2, &Trade::instrument_id);
        }
    };
}

void MarketFeedReplay_MarketTrades(benchmark::State& state){
    const InstrumentMap instruments{
        {"BTC-USD", {.instrument_id = 1, .price_scale = 3, .size_scale = 9}},
        {"ETH-USD", {.instrument_id = 2, .price_scale = 3, .size_scale = 9}}
    };
    const auto messages = load_messages();
    if (messages.size() != 290){
        state.SkipWithError("Fixture missing or unexpected message count");
        return;
    }

    std::atomic<bool> stop{false};
    ReplaySource source{messages, instruments, stop};
    const auto& sequence = source.sequence();

    InstrumentSink split;
    feedhandler::MarketFeed{source, split}.run(stop);

    CountingSink sink;
    feedhandler::MarketFeed feed{source, sink};
    feed.run(stop);  // warm-up

    if (split.btc != 783 || split.eth != 145 || sink.batches != 290 || sink.trades != 928 ||
        sequence.highest_sequence != 292 || sequence.gaps != 0 || sequence.out_of_order != 0){
        state.SkipWithError("Unexpected fixture workload");
        return;
    }

    sink = {};
    for (auto _ : state)
        feed.run(stop);

    const auto runs = static_cast<std::size_t>(state.iterations());
    if (sink.batches != runs * 290 || sink.trades != runs * 928 ||
        sequence.highest_sequence != 292 || sequence.gaps != 0 || sequence.out_of_order != 0){
        state.SkipWithError("Replay dropped or duplicated work");
        return;
    }

    std::size_t bytes = 0;
    for (const auto& message : messages)
        bytes += message.size();

    using benchmark::Counter;
    const auto message_count = static_cast<double>(messages.size());
    state.counters["messages/s"] = Counter(message_count, Counter::kIsIterationInvariantRate);
    state.counters["trades/s"]   = Counter(static_cast<double>(split.btc + split.eth), Counter::kIsIterationInvariantRate);
    state.counters["avg_cpu_seconds/message"] =
        Counter(message_count, Counter::kIsIterationInvariantRate | Counter::kInvert);
    state.SetBytesProcessed(state.iterations() * static_cast<benchmark::IterationCount>(bytes));
}
BENCHMARK(MarketFeedReplay_MarketTrades)->Unit(benchmark::kMicrosecond);

}
