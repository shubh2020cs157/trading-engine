#include <gtest/gtest.h>
#include "position/PositionEngine.h"

using namespace trading;

class PositionEngineTest : public ::testing::Test {
protected:
    PositionEngine pos;

    void fillBuy(double price, int32_t qty) {
        pos.onFill(Fill{"", "", Side::BUY, toTicks(price), qty});
    }
    void fillSell(double price, int32_t qty) {
        pos.onFill(Fill{"", "", Side::SELL, toTicks(price), qty});
    }
};

TEST_F(PositionEngineTest, OpenLong_AvgPriceIsFirstFill) {
    fillBuy(100.0, 100);

    EXPECT_EQ(pos.netQty(),  100);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 100.0);
    EXPECT_DOUBLE_EQ(pos.realizedPnL(), 0.0);
}

TEST_F(PositionEngineTest, AddToLong_WeightedAvgPrice) {
    fillBuy(100.0, 100);
    fillBuy(110.0, 100);  // avg = (100*100 + 110*100) / 200 = 105.0

    EXPECT_EQ(pos.netQty(), 200);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 105.0);
}

TEST_F(PositionEngineTest, PartialCloseLong_RealizedPnL) {
    fillBuy(100.0, 200);
    fillSell(110.0, 100);  // close 100 @ 110, realize (110-100)*100 = 1000

    EXPECT_EQ(pos.netQty(), 100);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 100.0);  // avgPrice unchanged
    EXPECT_DOUBLE_EQ(pos.realizedPnL(), 1000.0);
}

TEST_F(PositionEngineTest, FullCloseLong_FlatPosition) {
    fillBuy(100.0, 100);
    fillSell(120.0, 100);  // realize (120-100)*100 = 2000

    EXPECT_EQ(pos.netQty(), 0);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 0.0);   // reset when flat
    EXPECT_DOUBLE_EQ(pos.realizedPnL(), 2000.0);
}

TEST_F(PositionEngineTest, UnrealizedPnL_Long) {
    fillBuy(100.0, 100);
    pos.onPrice(105.0);

    EXPECT_DOUBLE_EQ(pos.unrealizedPnL(), 500.0);  // (105-100)*100
    EXPECT_DOUBLE_EQ(pos.totalPnL(), 500.0);
}

TEST_F(PositionEngineTest, OpenShort_AvgPriceIsFirstFill) {
    fillSell(100.0, 100);

    EXPECT_EQ(pos.netQty(), -100);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 100.0);
}

TEST_F(PositionEngineTest, AddToShort_WeightedAvgPrice) {
    fillSell(100.0, 100);
    fillSell( 90.0, 100);  // avg = (100*100 + 90*100) / 200 = 95.0

    EXPECT_EQ(pos.netQty(), -200);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 95.0);
}

TEST_F(PositionEngineTest, PartialCoverShort_RealizedPnL) {
    fillSell(100.0, 200);
    fillBuy(90.0, 100);   // cover 100 @ 90, realize (100-90)*100 = 1000

    EXPECT_EQ(pos.netQty(), -100);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 100.0);  // avgPrice unchanged
    EXPECT_DOUBLE_EQ(pos.realizedPnL(), 1000.0);
}

TEST_F(PositionEngineTest, FullCoverShort_FlatPosition) {
    fillSell(100.0, 100);
    fillBuy(80.0, 100);   // realize (100-80)*100 = 2000

    EXPECT_EQ(pos.netQty(), 0);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 0.0);
    EXPECT_DOUBLE_EQ(pos.realizedPnL(), 2000.0);
}

TEST_F(PositionEngineTest, FlipLongToShort) {
    fillBuy(100.0, 100);   // long 100 @ 100
    fillSell(110.0, 150);  // close 100 (realize 1000), then open short 50 @ 110

    EXPECT_EQ(pos.netQty(), -50);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 110.0);
    EXPECT_DOUBLE_EQ(pos.realizedPnL(), 1000.0);
}

TEST_F(PositionEngineTest, FlipShortToLong) {
    fillSell(100.0, 100);  // short 100 @ 100
    fillBuy(90.0, 150);    // cover 100 (realize 1000), then open long 50 @ 90

    EXPECT_EQ(pos.netQty(), 50);
    EXPECT_DOUBLE_EQ(pos.avgPrice(), 90.0);
    EXPECT_DOUBLE_EQ(pos.realizedPnL(), 1000.0);
}

TEST_F(PositionEngineTest, UnrealizedPnL_Short) {
    fillSell(100.0, 100);
    pos.onPrice(95.0);  // price dropped → profit for short

    EXPECT_DOUBLE_EQ(pos.unrealizedPnL(), 500.0);   // (95-100)*(-100) = 500
    EXPECT_DOUBLE_EQ(pos.totalPnL(), 500.0);
}

TEST_F(PositionEngineTest, UnrealizedPnL_UpdatesOnNewPrice) {
    fillBuy(100.0, 100);
    pos.onPrice(105.0);
    EXPECT_DOUBLE_EQ(pos.unrealizedPnL(), 500.0);
    pos.onPrice(95.0);
    EXPECT_DOUBLE_EQ(pos.unrealizedPnL(), -500.0);
}

TEST_F(PositionEngineTest, Print_DoesNotCrash) {
    fillBuy(100.0, 100);
    pos.onPrice(105.0);
    EXPECT_NO_FATAL_FAILURE(pos.print());
}
