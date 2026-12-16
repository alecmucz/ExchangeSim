#pragma once

#include <mdp/feedhandler/VenueFeed.h>

namespace mdp::feedhandler{
template <VenueFeed F, typename Downstream>
class MarketFeed{
private:
    F feed;

public:
};
}


