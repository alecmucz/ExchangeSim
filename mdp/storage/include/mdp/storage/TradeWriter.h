#pragma once

#include <cstdint>
#include <span>
#include <pqxx/pqxx>
#include <mdp/common/Metrics.h>
#include <mdp/common/Trade.h>

namespace mdp::storage{

class TradeWriter{
private:
    pqxx::connection connection;
    Metrics* metrics;

    std::uint64_t write(std::span<const Trade> trades);

public:
    explicit TradeWriter(pqxx::connection conn, Metrics* metrics = nullptr);
    void submit(std::span<const Trade> trades);
};
}
