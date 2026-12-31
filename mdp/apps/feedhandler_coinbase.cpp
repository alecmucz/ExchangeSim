
#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <format>
#include <iostream>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include <unistd.h>
#include <pqxx/pqxx>

#include <mdp/common/Instrument.h>
#include <mdp/common/Metrics.h>
#include <mdp/coinbase/Feed.h>
#include <mdp/feedhandler/MarketFeed.h>
#include <mdp/storage/TradeWriter.h>

#include "MetricsReport.h"

namespace {
    constexpr bool DEBUG_TRADES = false; // ToDo: Handle as Arg

    std::atomic<bool> stop_requested{false};
    static_assert(std::atomic<bool>::is_always_lock_free);
    void on_signal(int) { stop_requested.store(true, std::memory_order_relaxed); }

    struct DebugSink {
        mdp::storage::TradeWriter& writer;
        const mdp::InstrumentMap& instruments;

        void submit(std::span<const mdp::Trade> trades) {
            std::cout << "\nTrades: " << trades.size() << '\n';

            for (const auto& t : trades) {
                for (const auto& [symbol, inst] : instruments) {
                    if (inst.instrument_id != t.instrument_id)
                        continue;

                    std::int64_t  pd = 1;
                    std::uint64_t sd = 1;
                    for (int i = 0; i < inst.price_scale; ++i) pd *= 10;
                    for (int i = 0; i < inst.size_scale;  ++i) sd *= 10;

                    std::cout << std::format(
                        "  {:<10} | ID: {} | Time: {} | Price: {}.{:0{}} | Size: {}.{:0{}}\n",
                        symbol, t.trade_id, t.ts_event,
                        t.price / pd, t.price % pd, inst.price_scale,
                        t.size  / sd, t.size  % sd, inst.size_scale);
                    break;
                }
            }

            writer.submit(trades);
        }
    };

    // Async-signal-safe only: the last checkpoint is already on disk, and the
    // missing end record marks the run as incomplete.
    void on_stall(int) {
        constexpr char message[] = "feedhandler error: no progress within the stall timeout\n";
        [[maybe_unused]] const auto written = write(STDERR_FILENO, message, sizeof(message) - 1);
        _exit(3);
    }

    // Checkpoints between messages and restarts the stall timer, which covers
    // the read, the decode and the submission that follows.
    struct MeasuredSource {
        mdp::coinbase::Feed& feed;
        mdp::MetricsReport& report;

        static void restart_timer() { alarm(static_cast<unsigned>(mdp::STALL_TIMEOUT.count())); }

        void connect() {
            restart_timer();
            feed.connect();
        }

        void next(std::vector<mdp::Trade>& trades) {
            restart_timer();
            report.checkpoint_if_due();
            feed.next(trades);
        }

        // The timer stays armed, since closing can also block
        void close() noexcept { feed.close(); }
    };

    static_assert(mdp::feedhandler::MarketDataSource<MeasuredSource>);
}

int main() {
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    try {
        const char* dsn = std::getenv("MARKETDATA_DSN");
        if (dsn == nullptr) {
            std::cerr << "feedhandler error: MARKETDATA_DSN is not set\n";
            return 1;
        }

        mdp::InstrumentMap instruments;
        std::string loaded;
        pqxx::connection db{dsn};

        {
            pqxx::read_transaction tx{db};
            for (auto [raw_symbol, id, price_scale, size_scale] :
                 tx.query<std::string, std::int32_t, std::int16_t, std::int16_t>(R"(
                    SELECT i.raw_symbol, i.instrument_id, i.price_scale, i.size_scale
                    FROM instruments i
                    JOIN subscriptions s USING (venue, base_asset, quote_asset)
                    WHERE i.venue = $1 AND s.enabled AND i.status = 'active'
                    ORDER BY i.raw_symbol)", pqxx::params{mdp::coinbase::VENUE})) {
                loaded += ' ' + raw_symbol + '=' + std::to_string(id);
                instruments.emplace(std::move(raw_symbol), mdp::Instrument{id, price_scale, size_scale});
            }
        }

        if (instruments.empty()) {
            std::cerr << "feedhandler error: no enabled, active " << mdp::coinbase::VENUE
                      << " instruments; add a subscription and run the secmaster loader\n";
            return 1;
        }

        std::cout << "loaded " << instruments.size() << " instruments:" << loaded << '\n';

        {
            pqxx::work tx{db};
            tx.exec("SET statement_timeout = '5s'");
            tx.commit();
        }

        const char* report_prefix = std::getenv("MDP_METRICS_REPORT");
        mdp::Metrics metrics;
        mdp::Metrics* enabled = report_prefix ? &metrics : nullptr;

        mdp::coinbase::Feed source{"advanced-trade-ws.coinbase.com", 443, "/", instruments, enabled};
        mdp::storage::TradeWriter sink{std::move(db), enabled};

        const auto run = [&](auto& feed) {
            if constexpr (DEBUG_TRADES) {
                DebugSink debugSink{sink, instruments};
                mdp::feedhandler::MarketFeed marketFeed{feed, debugSink};
                marketFeed.run(stop_requested);
            } else {
                mdp::feedhandler::MarketFeed marketFeed{feed, sink};
                marketFeed.run(stop_requested);
            }
        };

        if (report_prefix == nullptr) {
            run(source);
        } else {
            mdp::MetricsReport report{report_prefix, metrics, instruments, source.sequence()};
            MeasuredSource measured{source, report};
            std::signal(SIGALRM, on_stall);

            try {
                run(measured);
            } catch (const std::exception& e) {
                try {
                    report.finish("failed", e.what());
                } catch (const std::exception& report_error) {
                    std::cerr << "metrics error: " << report_error.what() << '\n';
                }
                alarm(0);
                throw;
            }
            report.finish("stopped");
            alarm(0);
        }

        std::cout << "FeedHandler Shutdown\n";
    } catch (const std::exception& e) {
        std::cerr << "feedhandler error: " << e.what() << '\n';
        return 1;
    }
}
