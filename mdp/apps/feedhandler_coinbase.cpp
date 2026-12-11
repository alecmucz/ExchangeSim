#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <pqxx/pqxx>

#include <mdp/common/Instrument.h>
#include <mdp/feedhandler/WebSocketConn.h>
#include <mdp/coinbase/Parser.h>

namespace {
    std::atomic<bool> stop_requested{false};
    static_assert(std::atomic<bool>::is_always_lock_free);
    void on_signal(int) { stop_requested.store(true, std::memory_order_relaxed); }
}

int main() {
    std::signal(SIGINT, on_signal);   // Ctrl-C
    std::signal(SIGTERM, on_signal);  // docker stop / kill

    std::vector<mdp::Trade> buffer;

    try {
        const char* dsn = std::getenv("MARKETDATA_DSN");
        if (dsn == nullptr) {
            std::cerr << "feedhandler error: MARKETDATA_DSN is not set\n";
            return 1;
        }

        mdp::InstrumentMap instruments;
        std::string product_ids;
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
                product_ids += product_ids.empty() ? "\"" : ",\"";
                product_ids += raw_symbol;
                product_ids += '"';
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
        // Snapshot trades are replayed on every (re)subscribe; ON CONFLICT DO NOTHING drops the overlap
        db.prepare("insert_trade", R"(
            INSERT INTO trades (ts_event, ts_recv, instrument_id, trade_id, price, size, side)
            VALUES ($1, $2, $3, $4, $5, $6, $7::side)
            ON CONFLICT DO NOTHING)");
        mdp::coinbase::Parser parser{instruments};
        mdp::feedhandler::WebSocketConn conn{"advanced-trade-ws.coinbase.com", 443, "/"};
        conn.connect();
        conn.send(R"({"type":"subscribe","product_ids":[)" + product_ids + R"(],"channel":"heartbeats"})");
        conn.send(R"({"type":"subscribe","product_ids":[)" + product_ids + R"(],"channel":"market_trades"})");
        while (!stop_requested) {
            std::string frame = conn.next();
            auto t0 = std::chrono::steady_clock::now();
            auto ts_recv = std::chrono::time_point_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now());
            auto env = parser.decode(frame, buffer, ts_recv);
            std::cout << "seq=" << env.sequence_num << " ts_sent=" << env.ts_sent
                      << " trades=" << buffer.size() << '\n';
            for (const auto& t : buffer)
                for (const auto& [symbol, inst] : instruments)
                    if (inst.instrument_id == t.instrument_id) {
                        std::int64_t pd = 1;  for (int i = 0; i < inst.price_scale; ++i) pd *= 10;
                        std::uint64_t sd = 1; for (int i = 0; i < inst.size_scale;  ++i) sd *= 10;
                        std::cout << "  " << symbol << ' ' << t.trade_id << ' ' << t.ts_event << ' '
                            << t.price / pd << '.' << std::setw(inst.price_scale) << std::setfill('0') << t.price % pd << ' '
                            << t.size / sd  << '.' << std::setw(inst.size_scale)  << std::setfill('0') << t.size % sd  << '\n';
                    }
            // ToDo: batch per frame (unnest / COPY) and move off the read loop (queue + writer thread)
            if (!buffer.empty()) {
                pqxx::work tx{db};
                for (const auto& t : buffer) {
                    std::string_view side = t.side == mdp::Trade::Side::BUY  ? "buy"
                                          : t.side == mdp::Trade::Side::SELL ? "sell"
                                          :                                    "unknown";
                    tx.exec(pqxx::prepped{"insert_trade"},
                            pqxx::params{t.ts_event.time_since_epoch().count(), t.ts_recv.time_since_epoch().count(),
                                         t.instrument_id, static_cast<std::int64_t>(t.trade_id),
                                         t.price, static_cast<std::int64_t>(t.size), side});
                }
                tx.commit();
                auto t1 = std::chrono::steady_clock::now();
                std::cout << "  latency_us=" << std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()
                          << " trades=" << buffer.size() << '\n';
            }
        }
        conn.close();
        std::cout << "FeedHandler Shutdown" << '\n';
    } catch (const std::exception& e) {
        std::cerr << "feedhandler error: " << e.what() << '\n';
        return 1;
    }
}