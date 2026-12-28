#pragma once

#include <vector>
#include <atomic>
#include <mdp/feedhandler/MarketDataSource.h>
#include <mdp/feedhandler/MarketDataSink.h>

/*
 * MarketFeed orchestrates a single market data pipeline/session
 * between a Source and a downstream Sink.
 *
 * Holds non-owning references to both the source and sink (ie, aggregation);
 * callers must ensure both outlive this instance.
 * ToDo: Consider a Variadic Forwarding Constructor for in-place ownership (ie, composition)
 *
 * Reuses an internal trade buffer across polling iterations
 * to avoid per-batch heap allocations on the hot path.
 *
 * Stop requests are observed between iterations, allowing in-flight
 * batches to be submitted before termination.
 *
 * Ingestion and submission exceptions propagate after cleanup.
 * The source is responsible for initialization cleanup and
 * venue-specific connection management.
 */

namespace mdp::feedhandler{
template <MarketDataSource Source, MarketDataSink Sink>
class MarketFeed{
private:
    Source& feed;
    Sink&   downstream;
    std::vector<Trade> trades;

public:
    MarketFeed (Source& feed, Sink& downstream)
        : feed{feed}, downstream{downstream} {}

    void run(const std::atomic<bool>& stop) {
        feed.connect();
        try {
            while (!stop.load()) {
                trades.clear();
                feed.next(trades);
                if (!trades.empty())
                    downstream.submit(trades);
            }
        } catch (...) {
            feed.close();
            throw;
        }
        feed.close();
    }
};
}
