#pragma once

#include <vector>
#include <atomic>
#include <mdp/feedhandler/MarketDataSource.h>
#include <mdp/feedhandler/MarketDataSink.h>

/* MarketFeed is built via aggregation
 * ToDo: Variadic Forwarding Constructor
 * Allows it to create and own its member variables (composition)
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
        try {
            feed.connect();
            while (!stop.load()) {
                trades.clear();
                feed.next(trades);
                if (!trades.empty())
                    downstream.publish(trades);
            }
        } catch (...) {
            feed.close();
            throw;
        }
        feed.close();
    }
};
}


