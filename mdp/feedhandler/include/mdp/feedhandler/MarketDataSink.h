#pragma once

#include <span>
#include <mdp/common/Trade.h>

namespace mdp::feedhandler{

template<class S>  // Sink
concept MarketDataSink = requires(S& sink, std::span<const Trade> trades){
    sink.publish(trades);
};

}