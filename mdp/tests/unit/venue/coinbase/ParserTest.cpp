#include <gtest/gtest.h>
#include <mdp/coinbase/Parser.h>

namespace mdp::test{

using namespace std::chrono;
using namespace coinbase;

TEST(ParserTest, Decode_ValidTrade){
    const InstrumentMap instruments{
        {"BTC-USD", {
            .instrument_id = 7,
            .price_scale   = 3,
            .size_scale    = 6
        }}
    };

    Parser parser{instruments};
    std::vector<Trade> trades;

    constexpr std::string_view frame = R"({
        "channel": "market_trades",
        "timestamp": "2026-12-28T14:30:00.123456789Z",
        "sequence_num": 42,
        "events": [{
            "type": "update",
            "trades": [{
                "product_id": "BTC-USD",
                "trade_id": "101",
                "price": "97000.5",
                "size": "0.0012",
                "time": "2026-12-28T14:30:00.100000001Z",
                "side": "BUY"   }]
            }]
        })";

    constexpr auto day = sys_days{year{2026}/December/28};
    constexpr auto session_time = day + 14h + 30min;
    constexpr sys_time<nanoseconds> ts_recv = session_time + 125ms;

    constexpr Envelope expected_envelope{
        .sequence_num = 42,
        .ts_sent      = session_time + 123456789ns,
        .channel      = Channel::MarketTrades,
        .event        = Event::UPDATE
    };

    constexpr Trade expected_trade{
        .ts_event      = session_time + 100000001ns,
        .ts_recv       = ts_recv,
        .price         = 97'000'500,
        .size          = 1'200,
        .trade_id      = 101,
        .instrument_id = 7,
        .side          = Trade::Side::SELL
    };

    const auto envelope = parser.decode(frame, trades, ts_recv);

    EXPECT_EQ(envelope.sequence_num, expected_envelope.sequence_num);
    EXPECT_EQ(envelope.ts_sent,      expected_envelope.ts_sent);
    EXPECT_EQ(envelope.channel,      expected_envelope.channel);
    EXPECT_EQ(envelope.event,        expected_envelope.event);

    ASSERT_EQ(trades.size(), 1);

    const auto& trade = trades.front();

    EXPECT_EQ(trade.ts_event,      expected_trade.ts_event);
    EXPECT_EQ(trade.ts_recv,       expected_trade.ts_recv);
    EXPECT_EQ(trade.price,         expected_trade.price);
    EXPECT_EQ(trade.size,          expected_trade.size);
    EXPECT_EQ(trade.trade_id,      expected_trade.trade_id);
    EXPECT_EQ(trade.instrument_id, expected_trade.instrument_id);
    EXPECT_EQ(trade.side,          expected_trade.side);
}
}