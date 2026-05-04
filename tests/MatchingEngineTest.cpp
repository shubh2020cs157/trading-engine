// tests/MatchingEngineTest.cpp
#include <gtest/gtest.h>
#include "matching/MatchingEngine.h"

using namespace trading;

class MatchingEngineTest : public ::testing::Test {
protected:
    MatchingEngine engine;

    Command makeNew(const std::string& id, Side side, double price, int32_t qty) {
        return Command{CommandType::NEW, id, side, toTicks(price), qty};
    }
    Command makeCancel(const std::string& id) {
        return Command{CommandType::CANCEL, id};
    }
    Command makeModify(const std::string& id, int32_t qty, double price) {
        return Command{CommandType::MODIFY, id, Side::BUY, toTicks(price), qty};
    }
    Command makeFill(Side side, double price, int32_t qty) {
        return Command{CommandType::FILL, "", side, toTicks(price), qty};
    }
    Command makePrice(double price) {
        return Command{CommandType::PRICE, "", Side::BUY, toTicks(price), 0};
    }
};

TEST_F(MatchingEngineTest, MatchUpdatesPosition) {
    // BUY rests, SELL aggresses → taker is SELL side
    engine.process(makeNew("b1", Side::BUY,  100.0, 100));
    engine.process(makeNew("s1", Side::SELL, 99.0,  100));

    // s1 is taker (SELL side), fill at maker's price (100.0)
    // PositionEngine sees: SELL 100 @ 100 → short 100 @ 100
    EXPECT_EQ(engine.position().netQty(), -100);
    EXPECT_DOUBLE_EQ(engine.position().avgPrice(), 100.0);
}

TEST_F(MatchingEngineTest, ManualFillCommand_UpdatesPosition) {
    engine.process(makeFill(Side::BUY, 100.0, 50));

    EXPECT_EQ(engine.position().netQty(), 50);
    EXPECT_DOUBLE_EQ(engine.position().avgPrice(), 100.0);
}

TEST_F(MatchingEngineTest, PriceCommand_UpdatesUnrealizedPnL) {
    engine.process(makeFill(Side::BUY, 100.0, 100));
    engine.process(makePrice(110.0));

    EXPECT_DOUBLE_EQ(engine.position().unrealizedPnL(), 1000.0);
}

TEST_F(MatchingEngineTest, PrintDoesNotCrash) {
    engine.process(makeNew("b1", Side::BUY,  100.0, 100));
    EXPECT_NO_FATAL_FAILURE(engine.process(Command{CommandType::PRINT}));
}

TEST_F(MatchingEngineTest, CancelViaMatchingEngine) {
    engine.process(makeNew("b1", Side::BUY, 100.0, 100));
    engine.process(makeCancel("b1"));
    // A SELL at 99 should not match anything (b1 was cancelled)
    engine.process(makeNew("s1", Side::SELL, 99.0, 100));
    // s1 rests, no fill → position unchanged
    EXPECT_EQ(engine.position().netQty(), 0);
}

TEST_F(MatchingEngineTest, ModifyViaMatchingEngine) {
    engine.process(makeNew("b1", Side::BUY, 99.0, 100));
    // Modify to cross existing sell — but no sell exists, just verify no crash
    engine.process(makeModify("b1", 100, 101.0));
    // b1 re-inserted at 101 with qty 100
    EXPECT_EQ(engine.position().netQty(), 0);  // no fill occurred
}

TEST_F(MatchingEngineTest, AsyncMode_SubmitAndStop) {
    engine.start();

    // Submit 100 fills via queue
    for (int i = 0; i < 100; ++i) {
        engine.submit(Command{CommandType::FILL, "", Side::BUY, toTicks(100.0), 1});
    }

    engine.stop();  // drains queue then joins thread
    // All 100 fills processed → long 100 @ 100
    EXPECT_EQ(engine.position().netQty(), 100);
}
