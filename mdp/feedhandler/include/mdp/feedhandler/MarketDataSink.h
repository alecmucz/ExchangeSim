#pragma once

#include <span>
#include <concepts>
#include <mdp/common/Trade.h>

/*
 * Sink is a downstream consumer of normalized market data within
 * the MarketFeed Data pipeline.
 *
 * Successful submit() guarantees acceptance of the entire batch,
 * not delivery or persistence (sink's responsibility).
 * Failures propagate as exceptions.
 */

namespace mdp::feedhandler{

template<class S>  // Sink
concept MarketDataSink = requires(S& sink, std::span<const Trade> trades){
    { sink.submit(trades) } -> std::same_as<void>;
};

}
