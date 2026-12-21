#pragma once

#include <vector>
#include <mdp/common/Trade.h>

namespace mdp::feedhandler{

template<class S>  // Source
concept MarketDataSource = requires(S& source, std::vector<Trade>& out){
    source.connect();
    source.next(out);
    source.close();
};

}