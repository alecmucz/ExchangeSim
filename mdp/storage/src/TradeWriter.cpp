#include <mdp/storage/TradeWriter.h>

#include <chrono>
#include <utility>
#include <string_view>
#include <cstdint>
#include <stdexcept>

namespace mdp::storage {

    TradeWriter::TradeWriter(pqxx::connection conn, Metrics* metrics)
        : connection{std::move(conn)}, metrics{metrics}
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

        if (!metrics){
            write(trades);
            return;
        }

        ++metrics->submitted_batches;
        metrics->submitted_trades += trades.size();

        try {
            const auto t2 = std::chrono::steady_clock::now();
            const auto inserted = write(trades);
            const auto t3 = std::chrono::steady_clock::now();

            ++metrics->committed_batches;
            metrics->inserted_trades += inserted;
            metrics->conflict_trades += trades.size() - inserted;

            if (!metrics->samples.empty()){
                auto& sample = metrics->samples.back();
                sample.persist = t3 - t2;
                sample.total   = t3 - sample.t0;
            }
        } catch (const pqxx::in_doubt_error&) {
            ++metrics->uncertain_batches;
            throw;
        } catch (...) {
            ++metrics->failed_batches;
            throw;
        }
    }

    // Commits the batch, returning the rows inserted (counted only when metrics are enabled)
    std::uint64_t TradeWriter::write(std::span<const Trade> trades){
        std::uint64_t inserted = 0;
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

            const auto result = tx.exec(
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
            if (metrics) inserted += static_cast<std::uint64_t>(result.affected_rows());
        }

        tx.commit();
        return inserted;
    }
}