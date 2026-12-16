#pragma once

#include <vector>
#include <mdp/common/Trade.h>

namespace mdp::feedhandler{

template<class F>
concept VenueFeed = requires(F f, std::vector<Trade>& out){
    f.connect();
    f.next(out);
    f.close();
};
}