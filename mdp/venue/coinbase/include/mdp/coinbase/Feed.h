#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include <mdp/common/Instrument.h>
#include <mdp/common/Trade.h>
#include <mdp/coinbase/Parser.h>
#include <mdp/coinbase/WebSocketConn.h>
#include <mdp/feedhandler/MarketDataSource.h>

namespace mdp::coinbase{
class Feed{
private:
                 WebSocketConn  conn;
    const        InstrumentMap& instruments;
                 Parser         parser;

public:
    Feed(std::string host, std::uint16_t port, std::string path, const InstrumentMap& instruments):
        conn{std::move(host), port, std::move(path)}, instruments{instruments}, parser{instruments}{}

    void connect();
    void next(std::vector<Trade>& trades);
    void close() noexcept;

};

static_assert(feedhandler::MarketDataSource<Feed>);
}
