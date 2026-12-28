#include <mdp/storage/TradeWriter.h>

#include <utility>
#include <string_view>
#include <cstdint>
#include <stdexcept>

namespace mdp::storage {

    TradeWriter::TradeWriter(pqxx::connection conn)
        : connection{std::move(conn)}
    {
        connection.prepare("insert_trade", R"sql(
        INSERT INTO trades (
            ts_event,
            ts_recv,
            instrument_id,
            trade_id,
            price,
            size,
            side
        )
        VALUES ($1, $2, $3, $4, $5, $6, $7::side)
        ON CONFLICT DO NOTHING
    )sql");
    }

    void TradeWriter::submit(std::span<const Trade> trades){
        if (trades.empty()) return;

        pqxx::work tx{connection};

        for (const auto& trade : trades){
            if (trade.price <= 0 || trade.size == 0 ||
                !std::in_range<std::int64_t>(trade.size) ||
                !std::in_range<std::int64_t>(trade.trade_id))
                throw std::out_of_range{"Trade outside storage numeric domain"};

            const std::string_view side =
                trade.side == Trade::Side::BUY  ? "buy" :
                trade.side == Trade::Side::SELL ? "sell" :
                                                  "unknown";

            tx.exec(
                pqxx::prepped{"insert_trade"},
                pqxx::params{
                    trade.ts_event.time_since_epoch().count(),
                    trade.ts_recv.time_since_epoch().count(),
                    trade.instrument_id,
                    static_cast<std::int64_t>(trade.trade_id),
                    trade.price,
                    static_cast<std::int64_t>(trade.size),
                    side
                }
            );
        }

        tx.commit();
    }
}