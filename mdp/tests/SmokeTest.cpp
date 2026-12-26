#include <gtest/gtest.h>
#include <mdp/coinbase/Parser.h>
#include <mdp/feedhandler/MarketFeed.h>

TEST(SmokeTest, TestInfrastructureWorks) {
    EXPECT_EQ(mdp::coinbase::VENUE, "coinbase");
}
