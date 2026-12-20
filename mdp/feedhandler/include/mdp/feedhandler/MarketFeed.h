#pragma once

#include <vector>
#include <atomic>
#include <mdp/feedhandler/VenueFeed.h>

/* MarketFeed is built via aggregation
 * ToDo: Variadic Forwarding Constructor
 * Allows it to create and own its member variables (composition)
 */
namespace mdp::feedhandler{
template <VenueFeed F, typename DS>
class MarketFeed{
private:
    F& feed;
    DS& downstream;
    std::vector<Trade> trades;

public:
    MarketFeed (F& feed, DS& downstream)
        : feed{feed}, downstream{downstream} {}

    void run(const std::atomic<bool>& stop) {
        feed.connect();
        while (!stop) {
            feed.next(trades);
            if (!trades.empty()) downstream.publish(trades);
        }
        feed.close();
    }
};
}


