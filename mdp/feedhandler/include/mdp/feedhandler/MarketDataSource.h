#pragma once

#include <vector>
#include <concepts>
#include <mdp/common/Trade.h>

/*
 * Source is an upstream producer of normalized market data within
 * the MarketFeed Data pipeline.
 *
 * connect() establishes an ingestion session. The source is
 * responsible for cleanup upon initialization failure.
 *
 * next() appends normalized trades to the caller-owned buffer.
 *
 * close() releases owned ingestion without propagating exceptions.
 * Connection and ingestion failures propagate as exceptions.
 */

namespace mdp::feedhandler{

template<class S>  // Source
concept MarketDataSource = requires(S& source, std::vector<Trade>& out){
    { source.connect() } -> std::same_as<void>;
    { source.next(out) } -> std::same_as<void>;
    { source.close()   } noexcept -> std::same_as<void>;
};

}
