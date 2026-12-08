#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include <pqxx/pqxx>

#include <Instrument.h>
#include <feedhandler/WebSocketConn.h>
#include <coinbase/Parser.h>

namespace {
    std::atomic<bool> stop_requested{false};
    static_assert(std::atomic<bool>::is_always_lock_free);
    void on_signal(int) { stop_requested.store(true, std::memory_order_relaxed); }
}

int main() {
    std::signal(SIGINT, on_signal);   // Ctrl-C
    std::signal(SIGTERM, on_signal);  // docker stop / kill

    mdp::coinbase::Parser parser;
    std::vector<mdp::Trade> buffer;

    try {
        const char* dsn = std::getenv("MARKETDATA_DSN");
        if (dsn == nullptr) {
            std::cerr << "feedhandler error: MARKETDATA_DSN is not set\n";
            return 1;
        }

        // Subscribed and active instruments for this venue
        mdp::InstrumentMap instruments;
        std::string product_ids;
        std::string loaded;
        {
            pqxx::connection db{dsn};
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

        mdp::feedhandler::WebSocketConn conn{"advanced-trade-ws.coinbase.com", 443, "/"};
        conn.connect();
        conn.send(R"({"type":"subscribe","product_ids":[)" + product_ids + R"(],"channel":"heartbeats"})");
        conn.send(R"({"type":"subscribe","product_ids":[)" + product_ids + R"(],"channel":"market_trades"})");
        while (!stop_requested) {
            auto env = parser.decode(conn.next(), buffer);
            std::cout << "seq=" << env.sequence_num << " ts_sent=" << env.ts_sent
                      << " trades=" << buffer.size() << '\n';
            for (const auto& t : buffer)
                std::cout << "  " << t.product_id << " " << t.trade_id << " " << t.ts_event << " "
                << t.price << " " << t.quantity << " " << static_cast<int>(t.side) << '\n';
        }
        conn.close();
        std::cout << "FeedHandler Shutdown" << '\n';
    } catch (const std::exception& e) {
        std::cerr << "feedhandler error: " << e.what() << '\n';
        return 1;
    }
}