#include <gtest/gtest.h>
#include <mdp/coinbase/Parser.h>

#include <cstdint>
#include <fstream>
#include <format>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace mdp::test{

using namespace std::chrono;
using namespace coinbase;

namespace {
    constexpr auto day = sys_days{year{2026}/December/28};
    constexpr auto session = day + 14h + 30min;
    constexpr auto capture = day + 16h + 1min;
    constexpr sys_time<nanoseconds> ts_recv = day + 16h + 2min;

    constexpr std::string_view frame_time = "2026-12-28T14:30:00.123456789Z";
    constexpr std::string_view trade_time = "2026-12-28T14:30:00.100000001Z";

    std::string load_fixture(std::string_view name){
        std::ifstream file{
            MDP_TEST_FIXTURES_DIR "/coinbase/" + std::string{name}
        };

        if (!file)
            throw std::runtime_error{
                std::format("Cannot load fixture: {}", name)
            };

        return {
            std::istreambuf_iterator<char>{file},
            std::istreambuf_iterator<char>{}
        };
    }

    std::string make_trade(
        std::string_view product,
        std::string_view id,
        std::string_view price,
        std::string_view size,
        std::string_view side = "BUY",
        std::string_view time = trade_time
    ){
        return std::format(
            R"({{"product_id":"{}","trade_id":"{}","price":"{}","size":"{}","time":"{}","side":"{}"}})",
            product, id, price, size, time, side
        );
    }

    std::string make_frame(
        std::initializer_list<std::string> trades,
        std::string_view timestamp = frame_time
    ){
        auto frame = std::format(
            R"({{"channel":"market_trades","timestamp":"{}","sequence_num":42,"events":[{{"type":"update","trades":[)",
            timestamp
        );

        std::string_view separator = "";

        for (const auto& trade : trades){
            frame += separator;
            frame += trade;
            separator = ",";
        }

        return frame + "]}]}";
    }

    void expect_envelope(const Envelope& actual, const Envelope& expected){
        EXPECT_EQ(actual.sequence_num, expected.sequence_num);
        EXPECT_EQ(actual.ts_sent,      expected.ts_sent);
        EXPECT_EQ(actual.channel,      expected.channel);
        EXPECT_EQ(actual.event,        expected.event);
    }

    void expect_trade(const Trade& actual, const Trade& expected){
        EXPECT_EQ(actual.ts_event,      expected.ts_event);
        EXPECT_EQ(actual.ts_recv,       expected.ts_recv);
        EXPECT_EQ(actual.price,         expected.price);
        EXPECT_EQ(actual.size,          expected.size);
        EXPECT_EQ(actual.trade_id,      expected.trade_id);
        EXPECT_EQ(actual.instrument_id, expected.instrument_id);
        EXPECT_EQ(actual.side,          expected.side);
    }
}

class ParserTest : public ::testing::Test {
protected:
    const InstrumentMap instruments{
        {"BTC-USD",  {.instrument_id = 7,  .price_scale = 3,  .size_scale = 9}},
        {"ETH-USD",  {.instrument_id = 12, .price_scale = 2,  .size_scale = 8}},
        {"INT-USD",  {.instrument_id = 20, .price_scale = 0,  .size_scale = 0}},
        {"FINE-USD", {.instrument_id = 21, .price_scale = 18, .size_scale = 18}}
    };

    Parser parser{instruments};
    std::vector<Trade> trades;
};

TEST_F(ParserTest, Decode_ValidTrade){
    const auto envelope = parser.decode(
        load_fixture("single_trade.json"), trades, ts_recv
    );

    expect_envelope(envelope, {
        .sequence_num = 98,
        .ts_sent = capture + 53s + 108704264ns,
        .channel = Channel::MarketTrades,
        .event = Event::UPDATE
    });

    ASSERT_EQ(trades.size(), 1);

    expect_trade(trades.front(), {
        .ts_event = capture + 53s + 16701us,
        .ts_recv = ts_recv,
        .price = 153'890,
        .size = 127'400'000,
        .trade_id = 866400833,
        .instrument_id = 12,
        .side = Trade::Side::SELL
    });
}

TEST_F(ParserTest, Decode_MultipleTrades){
    const auto envelope = parser.decode(
        load_fixture("multiple_trades.json"), trades, ts_recv
    );

    expect_envelope(envelope, {
        .sequence_num = 74,
        .ts_sent = capture + 47s + 230752937ns,
        .channel = Channel::MarketTrades,
        .event = Event::UPDATE
    });

    struct Expected {
        std::int64_t price;
        std::uint64_t size;
        microseconds offset;
        Trade::Side side;
    };

    constexpr Expected expected[]{
        {48'488'570, 19'273'430, 183473us, Trade::Side::BUY},
        {48'487'560,    209'820, 183473us, Trade::Side::BUY},
        {48'487'370, 63'100'000, 109323us, Trade::Side::SELL},
        {48'486'610,  6'397'980, 104663us, Trade::Side::SELL},
        {48'486'610, 63'100'000, 104663us, Trade::Side::SELL},
        {48'488'310,  3'245'810, 103200us, Trade::Side::BUY}
    };

    ASSERT_EQ(trades.size(), std::size(expected));

    for (std::size_t i = 0; i < std::size(expected); ++i){
        SCOPED_TRACE(i);
        const auto& e = expected[i];

        expect_trade(trades[i], {
            .ts_event = capture + 47s + e.offset,
            .ts_recv = ts_recv,
            .price = e.price,
            .size = e.size,
            .trade_id = 1204429990ULL - i,
            .instrument_id = 7,
            .side = e.side
        });
    }
}

TEST_F(ParserTest, Decode_Snapshot){
    const auto envelope = parser.decode(
        load_fixture("snapshot.json"), trades, ts_recv
    );

    expect_envelope(envelope, {
        .sequence_num = 1,
        .ts_sent = capture + 35s + 172570919ns,
        .channel = Channel::MarketTrades,
        .event = Event::SNAPSHOT
    });

    ASSERT_EQ(trades.size(), 100);

    for (std::size_t i = 0; i < trades.size(); ++i){
        SCOPED_TRACE(i);

        EXPECT_EQ(trades[i].trade_id, 1204429733ULL - i);
        EXPECT_EQ(trades[i].instrument_id, 7);
        EXPECT_EQ(trades[i].ts_recv, ts_recv);
    }

    expect_trade(trades.front(), {
        .ts_event = capture + 35s + 65305us,
        .ts_recv = ts_recv,
        .price = 48'465'450,
        .size = 166'500,
        .trade_id = 1204429733,
        .instrument_id = 7,
        .side = Trade::Side::BUY
    });

    expect_trade(trades.back(), {
        .ts_event = capture + 29s + 506051us,
        .ts_recv = ts_recv,
        .price = 48'467'010,
        .size = 209'820,
        .trade_id = 1204429634,
        .instrument_id = 7,
        .side = Trade::Side::SELL
    });
}

TEST_F(ParserTest, Normalize_FixedPoint){
    const auto frame = make_frame({
        make_trade("BTC-USD", "1", "97000.5", "0.0012"),
        make_trade("ETH-USD", "2", "2310.45", "1.23456789", "SELL"),
        make_trade("INT-USD", "3", "12", "34"),
        make_trade("FINE-USD", "4", "1", "0.000000000000000001")
    });

    const auto envelope = parser.decode(frame, trades, ts_recv);

    expect_envelope(envelope, {
        .sequence_num = 42,
        .ts_sent = session + 123456789ns,
        .channel = Channel::MarketTrades,
        .event = Event::UPDATE
    });

    constexpr Trade expected[]{
        {
            .ts_event = session + 100000001ns,
            .ts_recv = ts_recv,
            .price = 97'000'500,
            .size = 1'200'000,
            .trade_id = 1,
            .instrument_id = 7,
            .side = Trade::Side::SELL
        },
        {
            .ts_event = session + 100000001ns,
            .ts_recv = ts_recv,
            .price = 231'045,
            .size = 123'456'789,
            .trade_id = 2,
            .instrument_id = 12,
            .side = Trade::Side::BUY
        },
        {
            .ts_event = session + 100000001ns,
            .ts_recv = ts_recv,
            .price = 12,
            .size = 34,
            .trade_id = 3,
            .instrument_id = 20,
            .side = Trade::Side::SELL
        },
        {
            .ts_event = session + 100000001ns,
            .ts_recv = ts_recv,
            .price = 1'000'000'000'000'000'000LL,
            .size = 1,
            .trade_id = 4,
            .instrument_id = 21,
            .side = Trade::Side::SELL
        }
    };

    ASSERT_EQ(trades.size(), std::size(expected));

    for (std::size_t i = 0; i < std::size(expected); ++i){
        SCOPED_TRACE(i);
        expect_trade(trades[i], expected[i]);
    }
}

TEST_F(ParserTest, Normalize_InvalidNumeric){
    const std::string oversized(80, '9');
    const std::string padded_overflow(38, '9');

    // Invalid values must not prevent valid neighboring trades from decoding.
    for (const auto& invalid : {
        make_trade("BTC-USD", "2", "1.2345", "1"),
        make_trade("BTC-USD", "2", "1", "0.0000000001"),
        make_trade("BTC-USD", "2", ".", "1"),
        make_trade("BTC-USD", "2", "1", ""),
        make_trade("BTC-USD", "2", "0", "1"),
        make_trade("BTC-USD", "2", "1", "0"),
        make_trade("BTC-USD", "2", "-1", "1"),
        make_trade("BTC-USD", "2", "1", "-1"),
        make_trade("INT-USD", "2", "9223372036854775808", "1"),
        make_trade("INT-USD", "2", "1", "18446744073709551616"),
        make_trade("INT-USD", "18446744073709551616", "1", "1"),
        make_trade("BTC-USD", "bad-id", "1", "1"),
        make_trade("BTC-USD", "2", oversized, "1"),
        make_trade("BTC-USD", "2", "1", oversized),
        make_trade("BTC-USD", "2", padded_overflow, "1"),
        make_trade("BTC-USD", "2", "1", padded_overflow)
    }){
        SCOPED_TRACE(invalid);

        trades.clear();

        parser.decode(make_frame({
            make_trade("BTC-USD", "1", "1", "1"),
            invalid,
            make_trade("BTC-USD", "3", "1", "1")
        }), trades, ts_recv);

        ASSERT_EQ(trades.size(), 2);

        EXPECT_EQ(trades[0].trade_id, 1);
        EXPECT_EQ(trades[1].trade_id, 3);
    }
}

TEST_F(ParserTest, Normalize_StorageBoundaries){
    parser.decode(make_frame({
        make_trade(
            "INT-USD",
            "9223372036854775807",
            "9223372036854775807",
            "9223372036854775807"
        ),
        make_trade("INT-USD", "9223372036854775808", "1", "1"),
        make_trade("INT-USD", "2", "1", "9223372036854775808"),
        make_trade("INT-USD", "3", "1", "1")
    }), trades, ts_recv);

    constexpr auto max = std::numeric_limits<std::int64_t>::max();

    ASSERT_EQ(trades.size(), 2);

    EXPECT_EQ(trades[0].price, max);
    EXPECT_EQ(trades[0].size, static_cast<std::uint64_t>(max));
    EXPECT_EQ(trades[0].trade_id, static_cast<std::uint64_t>(max));
    EXPECT_EQ(trades[1].trade_id, 3);
}

TEST_F(ParserTest, Normalize_InvalidScale){
    for (const std::int16_t scale : {-1, 19}){
        SCOPED_TRACE(scale);

        auto invalid_instruments = instruments;

        invalid_instruments.emplace(
            "BAD-PX", Instrument{30, scale, 0}
        );

        invalid_instruments.emplace(
            "BAD-SZ", Instrument{31, 0, scale}
        );

        // At scale 19, this value would otherwise normalize to 1.
        const std::string_view value =
            scale == 19 ? "0.0000000000000000001" : "1";

        Parser invalid_parser{invalid_instruments};

        trades.clear();

        invalid_parser.decode(make_frame({
            make_trade("BTC-USD", "1", "1", "1"),
            make_trade("BAD-PX", "2", value, "1"),
            make_trade("BAD-SZ", "3", "1", value),
            make_trade("BTC-USD", "4", "1", "1")
        }), trades, ts_recv);

        ASSERT_EQ(trades.size(), 2);

        EXPECT_EQ(trades[0].trade_id, 1);
        EXPECT_EQ(trades[1].trade_id, 4);
    }
}

TEST_F(ParserTest, Decode_UnknownInstrument){
    parser.decode(make_frame({
        make_trade("BTC-USD", "1", "1", "1"),
        make_trade("UNKNOWN", "2", "1", "1"),
        make_trade("ETH-USD", "3", "1", "1")
    }), trades, ts_recv);

    ASSERT_EQ(trades.size(), 2);

    EXPECT_EQ(trades[0].trade_id, 1);
    EXPECT_EQ(trades[0].instrument_id, 7);

    EXPECT_EQ(trades[1].trade_id, 3);
    EXPECT_EQ(trades[1].instrument_id, 12);
}

TEST_F(ParserTest, Metrics_RawTrades){
    Metrics metrics;
    Parser counting_parser{instruments, &metrics};

    const auto frame = make_frame({
        make_trade("BTC-USD",  "1", "1", "1"),
        make_trade("DOGE-USD", "2", "1", "1"),
        make_trade("BTC-USD",  "3", "0", "1"),
        make_trade("ETH-USD",  "4", "1", "1")
    });

    counting_parser.decode(frame, trades, ts_recv);

    EXPECT_EQ(metrics.raw_trades, 4);
    ASSERT_EQ(trades.size(), 2);
    EXPECT_EQ(trades[0].trade_id, 1);
    EXPECT_EQ(trades[1].trade_id, 4);
}

TEST_F(ParserTest, Decode_NonTradeChannels){
    expect_envelope(
        parser.decode(load_fixture("heartbeat.json"), trades, ts_recv),
        {
            .sequence_num = 4,
            .ts_sent = capture + 35s + 804124845ns,
            .channel = Channel::Heartbeats,
            .event = Event::NONE
        }
    );

    EXPECT_TRUE(trades.empty());

    expect_envelope(
        parser.decode(load_fixture("subscriptions.json"), trades, ts_recv),
        {
            .sequence_num = 3,
            .ts_sent = capture + 35s + 172963401ns,
            .channel = Channel::Subscriptions,
            .event = Event::NONE
        }
    );

    EXPECT_TRUE(trades.empty());
}

TEST_F(ParserTest, Decode_Append){
    parser.decode(load_fixture("single_trade.json"), trades, ts_recv);

    ASSERT_EQ(trades.size(), 1);

    const Trade first = trades.front();

    parser.decode(load_fixture("multiple_trades.json"), trades, ts_recv);

    ASSERT_EQ(trades.size(), 7);

    expect_trade(trades.front(), first);

    EXPECT_EQ(trades[1].trade_id, 1204429990);
    EXPECT_EQ(trades.back().trade_id, 1204429985);

    const Trade last = trades.back();

    parser.decode(load_fixture("heartbeat.json"), trades, ts_recv);

    ASSERT_EQ(trades.size(), 7);

    expect_trade(trades.front(), first);
    expect_trade(trades.back(), last);
}

TEST_F(ParserTest, Decode_InvalidFrame){
    for (const std::string_view frame : {
        R"({"channel":)",
        R"({"channel":"heartbeats","sequence_num":1})",
        R"({"channel":"heartbeats","timestamp":123,"sequence_num":1})",
        R"({"channel":"market_trades","timestamp":"2026-12-28T14:30:00Z","sequence_num":1,"events":[{"type":"update","trades":{}}]})"
    }){
        SCOPED_TRACE(frame);

        Parser invalid_parser{instruments};

        EXPECT_THROW(
            invalid_parser.decode(frame, trades, ts_recv),
            simdjson::simdjson_error
        );

        EXPECT_TRUE(trades.empty());
    }
}

TEST_F(ParserTest, Decode_InvalidTimestamp){
    for (const std::string_view time : {
        "not-a-timestamp",
        "2026-13-28T14:30:00Z",
        "2026-12-28T14:30:00Zjunk"
    }){
        SCOPED_TRACE(time);

        const auto frame = make_frame({
            make_trade("BTC-USD", "1", "1", "1")
        }, time);

        Parser invalid_parser{instruments};

        EXPECT_THROW(
            invalid_parser.decode(frame, trades, ts_recv),
            std::runtime_error
        );

        EXPECT_TRUE(trades.empty());

        trades.clear();

        parser.decode(make_frame({
            make_trade("BTC-USD", "1", "1", "1"),
            make_trade("BTC-USD", "2", "1", "1", "BUY", time),
            make_trade("BTC-USD", "3", "1", "1")
        }), trades, ts_recv);

        ASSERT_EQ(trades.size(), 2);

        EXPECT_EQ(trades[0].trade_id, 1);
        EXPECT_EQ(trades[1].trade_id, 3);

        trades.clear();
    }
}

}