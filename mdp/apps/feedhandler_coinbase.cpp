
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
#include <pqxx/pqxx>

#include <mdp/common/Instrument.h>
#include <mdp/coinbase/Feed.h>
#include <mdp/feedhandler/MarketFeed.h>
#include <mdp/storage/TradeWriter.h>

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

        mdp::coinbase::Feed source{"advanced-trade-ws.coinbase.com", 443, "/", instruments};
        mdp::storage::TradeWriter sink{std::move(db)};

        if constexpr (DEBUG_TRADES) {
            DebugSink debugSink{sink, instruments};
            mdp::feedhandler::MarketFeed marketFeed{source, debugSink};
            marketFeed.run(stop_requested);
        } else {
            mdp::feedhandler::MarketFeed marketFeed{source, sink};
            marketFeed.run(stop_requested);
        }

        std::cout << "FeedHandler Shutdown\n";
    } catch (const std::exception& e) {
        std::cerr << "feedhandler error: " << e.what() << '\n';
        return 1;
    }
}
