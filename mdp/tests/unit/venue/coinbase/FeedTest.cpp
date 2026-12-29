#include <gtest/gtest.h>
#include <mdp/coinbase/Feed.h>

#include <cstdint>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>
#include <vector>

namespace mdp::test{

using namespace coinbase;

namespace {
    void observe_all(SequenceTracker& tracker, std::initializer_list<std::uint64_t> sequences){
        for (auto sequence : sequences)
            tracker.observe({
                .sequence_num = sequence,
                .ts_sent = {},
                .channel = Channel::MarketTrades,
                .event = Event::UPDATE
            });
    }

    void expect_counts(const SequenceTracker& tracker, std::uint64_t gaps,
                       std::uint64_t skipped, std::uint64_t out_of_order){
        EXPECT_EQ(tracker.gaps,         gaps);
        EXPECT_EQ(tracker.skipped,      skipped);
        EXPECT_EQ(tracker.out_of_order, out_of_order);
    }
}

TEST(SequenceTrackerTest, Observe_Consecutive){
    SequenceTracker tracker;
    EXPECT_FALSE(tracker.last_received);

    observe_all(tracker, {42, 43, 44});

    expect_counts(tracker, 0, 0, 0);
    EXPECT_EQ(tracker.highest_sequence, 44);
}

TEST(SequenceTrackerTest, Observe_ForwardGap){
    SequenceTracker tracker;

    observe_all(tracker, {0, 1, 5, 6, 8});

    expect_counts(tracker, 2, 4, 0);
    EXPECT_EQ(tracker.highest_sequence, 8);
}

TEST(SequenceTrackerTest, Observe_RepeatedOrDecreasing){
    SequenceTracker tracker;

    observe_all(tracker, {10, 11, 11, 9});

    expect_counts(tracker, 0, 0, 2);
    EXPECT_EQ(tracker.highest_sequence, 11);
    ASSERT_TRUE(tracker.last_received);
    EXPECT_EQ(tracker.last_received->sequence_num, 9);

    observe_all(tracker, {12});

    expect_counts(tracker, 0, 0, 2);
    EXPECT_EQ(tracker.highest_sequence, 12);
}

TEST(SequenceTrackerTest, Reset_NewSession){
    SequenceTracker tracker;
    observe_all(tracker, {100, 105, 104});

    tracker = {};
    EXPECT_FALSE(tracker.last_received);

    observe_all(tracker, {0, 1});

    expect_counts(tracker, 0, 0, 0);
    EXPECT_EQ(tracker.highest_sequence, 1);
}

TEST(SequenceTrackerTest, Observe_AcrossChannels){
    const InstrumentMap instruments{
        {"BTC-USD", {.instrument_id = 7, .price_scale = 3, .size_scale = 9}}
    };

    Parser parser{instruments};
    std::vector<Trade> trades;
    SequenceTracker tracker;

    const auto observe_fixture = [&](const std::string& name){
        std::ifstream file{MDP_TEST_FIXTURES_DIR "/coinbase/" + name};
        const std::string frame{std::istreambuf_iterator<char>{file}, {}};
        tracker.observe(parser.decode(frame, trades, {}));
    };

    observe_fixture("snapshot.json");
    ASSERT_TRUE(tracker.last_received);
    EXPECT_EQ(tracker.last_received->channel, Channel::MarketTrades);
    EXPECT_EQ(tracker.last_received->event, Event::SNAPSHOT);

    observe_fixture("subscriptions.json");
    expect_counts(tracker, 1, 1, 0);

    observe_fixture("heartbeat.json");
    expect_counts(tracker, 1, 1, 0);
    EXPECT_EQ(tracker.last_received->channel, Channel::Heartbeats);
    EXPECT_EQ(tracker.highest_sequence, 4);
}
}
