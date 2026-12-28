#include <gtest/gtest.h>
#include <mdp/common/Trade.h>

#include "mdp/feedhandler/MarketFeed.h"
#include "mocks/FakeSource.h"
#include "mocks/FakeSink.h"

namespace mdp::test{
TEST(MarketFeedTest, SubmitBatch_Single){
    std::atomic<bool> stop{false};

    Trade trade{};
    trade.trade_id = 1;
    trade.price = 1000;
    trade.size  = 5;

    FakeSource source{stop, {{trade}}};
    FakeSink   sink;
    feedhandler::MarketFeed feed{source, sink};

    feed.run(stop);

    ASSERT_EQ(sink.submit_calls, 1);
    ASSERT_EQ(sink.batches.size(),1);
    ASSERT_EQ(sink.batches[0].size(), 1);

    EXPECT_EQ(sink.batches[0][0].trade_id, trade.trade_id);
    EXPECT_EQ(sink.batches[0][0].price, trade.price);
    EXPECT_EQ(sink.batches[0][0].size, trade.size);
}

TEST(MarketFeedTest, SubmitBatch_Multiple){
    std::atomic<bool> stop{false};

    std::vector<std::vector<Trade>> trades{
        {{.price = 1000, .size = 5, .trade_id = 1} },   // batch 1
        {{.price = 2000, .size = 4, .trade_id = 2},     // batch 2
            {.price = 3000, .size = 8, .trade_id = 3},
            {.price = 4000, .size = 2, .trade_id = 4} }
    };

    FakeSource source{stop, trades};
    FakeSink   sink;
    feedhandler::MarketFeed feed{source, sink};

    feed.run(stop);

    ASSERT_EQ(sink.submit_calls, trades.size());
    ASSERT_EQ(sink.batches.size(), trades.size());

    for (std::size_t i = 0; i < trades.size(); ++i){
        SCOPED_TRACE(i);
        ASSERT_EQ(sink.batches[i].size(), trades[i].size());
        for (std::size_t j = 0; j < trades[i].size(); ++j){
            SCOPED_TRACE(j);
            EXPECT_EQ(sink.batches[i][j].trade_id, trades[i][j].trade_id);
            EXPECT_EQ(sink.batches[i][j].price, trades[i][j].price);
            EXPECT_EQ(sink.batches[i][j].size, trades[i][j].size);
        }
    }
}

TEST(MarketFeedTest, SubmitBatch_Empty){
    std::atomic<bool> stop{false};

    FakeSource source{stop, {{}}};
    FakeSink   sink;
    feedhandler::MarketFeed feed{source, sink};

    feed.run(stop);

    ASSERT_EQ(source.next_calls, 1);
    ASSERT_EQ(sink.submit_calls, 0);
    ASSERT_TRUE(sink.batches.empty());
}

TEST(MarketFeedTest, LifeCycle_Normal){
    std::atomic<bool> stop{false};

    std::vector<Trade> trades{
        {.price = 1000, .size = 5, .trade_id = 1},
        {.price = 2000, .size = 4, .trade_id = 2},
        {.price = 3000, .size = 8, .trade_id = 3},
        {.price = 4000, .size = 2, .trade_id = 4}
    };

    FakeSource source{stop, {{trades}}};
    FakeSink   sink;
    feedhandler::MarketFeed feed{source, sink};

    feed.run(stop);

    EXPECT_EQ(source.connect_calls, 1);
    EXPECT_EQ(source.next_calls, 1);
    EXPECT_EQ(source.close_calls, 1);
    EXPECT_TRUE(stop.load());
}

TEST(MarketFeedTest, LifeCycle_ConnectionFailure){
    std::atomic<bool> stop{false};

    FakeSource source{stop, {{Trade{}}}};
    FakeSink   sink;
    feedhandler::MarketFeed feed{source, sink};

    source.fail_connect = true;

    EXPECT_THROW(feed.run(stop), std::runtime_error);

    EXPECT_EQ(source.connect_calls, 1);
    EXPECT_EQ(source.next_calls, 0);
    EXPECT_EQ(source.close_calls, 0);
    EXPECT_EQ(sink.submit_calls, 0);
    EXPECT_TRUE(sink.batches.empty());
}

TEST(MarketFeedTest, Lifecycle_IngestFailure){
    std::atomic<bool> stop{false};

    Trade first{};
    first.trade_id = 1;

    Trade second{};
    second.trade_id = 2;

    FakeSource source{stop, {{first}, {second}, {}}};
    FakeSink   sink;
    feedhandler::MarketFeed feed{source, sink};

    source.fail_on_next = 2;

    EXPECT_THROW(feed.run(stop), std::runtime_error);

    EXPECT_EQ(source.connect_calls, 1);
    EXPECT_EQ(source.next_calls, 2);
    EXPECT_EQ(source.close_calls, 1);
    EXPECT_EQ(sink.submit_calls, 1);

    ASSERT_EQ(sink.batches.size(), 1);
    ASSERT_EQ(sink.batches[0].size(), 1);
    EXPECT_EQ(sink.batches[0][0].trade_id, first.trade_id);
}

TEST(MarketFeedTest, Lifecycle_SubmitFailure){
    std::atomic<bool> stop{false};

    Trade first{};
    first.trade_id = 1;

    Trade second{};
    second.trade_id = 2;

    FakeSource source{stop, {{first}, {second}, {}}};
    FakeSink   sink;
    feedhandler::MarketFeed feed{source, sink};

    sink.fail_on_submit = 2;

    EXPECT_THROW(feed.run(stop), std::runtime_error);

    EXPECT_EQ(source.connect_calls, 1);
    EXPECT_EQ(source.next_calls, 2);
    EXPECT_EQ(source.close_calls, 1);
    EXPECT_EQ(sink.submit_calls, 2);

    ASSERT_EQ(sink.batches.size(), 1);
    ASSERT_EQ(sink.batches[0].size(), 1);
    EXPECT_EQ(sink.batches[0][0].trade_id, first.trade_id);
}

TEST(MarketFeedTest, Lifecycle_Stop){
    std::atomic<bool> stop{true};

    FakeSource source{stop, {}};
    FakeSink   sink;
    feedhandler::MarketFeed feed{source, sink};

    feed.run(stop);

    EXPECT_EQ(source.connect_calls, 1);
    EXPECT_EQ(source.next_calls, 0);
    EXPECT_EQ(source.close_calls, 1);
    EXPECT_EQ(sink.submit_calls, 0);
    EXPECT_TRUE(sink.batches.empty());
}
}
