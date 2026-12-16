#pragma once

#include <mdp/feedhandler/VenueFeed.h>

namespace mdp::feedhandler{
template <VenueFeed F, typename DS>
class MarketFeed{
private:
    F feed;
    DS downstream;
    std::vector<Trade> trades;



public:
};
}


