#pragma once

#include <span>
#include <pqxx/pqxx>
#include <mdp/common/Trade.h>

namespace mdp::storage{

class TradeWriter{
private:
    pqxx::connection connection;

public:
    explicit TradeWriter(pqxx::connection conn);
    void submit(std::span<const Trade> trades);
};
}
