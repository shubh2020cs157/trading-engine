// tests/OrderBookTest.cpp
#include <gtest/gtest.h>
#include "matching/OrderBook.h"

using namespace trading;

class OrderBookTest : public ::testing::Test {
protected:
    std::vector<Fill> fills;
    OrderBook book{[this](const Fill& f){ fills.push_back(f); }};

    void newBuy(const std::string& id, double price, int32_t qty) {
        book.processNew({id, Side::BUY, toTicks(price), qty, qty, 0});
    }
    void newSell(const std::string& id, double price, int32_t qty) {
        book.processNew({id, Side::SELL, toTicks(price), qty, qty, 0});
    }
};

TEST_F(OrderBookTest, BuyOrderRestsInBook) {
    newBuy("b1", 100.0, 100);

    EXPECT_TRUE(book.hasOrder("b1"));
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 100);
    EXPECT_TRUE(fills.empty());
}

TEST_F(OrderBookTest, SellOrderRestsInBook) {
    newSell("s1", 101.0, 200);

    EXPECT_TRUE(book.hasOrder("s1"));
    EXPECT_EQ(book.askQtyAt(toTicks(101.0)), 200);
    EXPECT_TRUE(fills.empty());
}

TEST_F(OrderBookTest, NoPriceOverlap_NoFill) {
    newBuy("b1",  99.0, 100);
    newSell("s1", 101.0, 100);

    EXPECT_TRUE(fills.empty());
    EXPECT_TRUE(book.hasOrder("b1"));
    EXPECT_TRUE(book.hasOrder("s1"));
}

// ── Matching tests ─────────────────────────────────────────────────────────

TEST_F(OrderBookTest, FullFill_ExactPrice) {
    newBuy("b1",  100.0, 100);
    newSell("s1", 100.0, 100);

    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].makerOrderId, "b1");
    EXPECT_EQ(fills[0].takerOrderId, "s1");
    EXPECT_EQ(fills[0].side,         Side::SELL);
    EXPECT_EQ(fills[0].price,        toTicks(100.0));
    EXPECT_EQ(fills[0].quantity,     100);
    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_FALSE(book.hasOrder("s1"));
}

TEST_F(OrderBookTest, PartialFill_AggressorSmaller) {
    newBuy("b1",  100.0, 200);
    newSell("s1", 99.0,  100);  // s1 fills 100 of b1's 200

    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].quantity, 100);
    EXPECT_EQ(fills[0].price, toTicks(100.0));  // maker's price
    EXPECT_TRUE(book.hasOrder("b1"));            // 100 still resting
    EXPECT_FALSE(book.hasOrder("s1"));
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 100);
}

TEST_F(OrderBookTest, PartialFill_RestingSmaller) {
    newBuy("b1", 100.0, 50);
    newSell("s1", 99.0, 200);  // s1 fills all 50 of b1, rests 150

    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].quantity, 50);
    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_TRUE(book.hasOrder("s1"));
    EXPECT_EQ(book.askQtyAt(toTicks(99.0)), 150);
}

TEST_F(OrderBookTest, Sweep_OneBuyFillsMultipleSells_Correct) {
    newSell("s1", 100.0, 50);
    newSell("s2", 101.0, 50);
    newBuy("b1",  102.0, 80);   // fills s1(50) fully, fills s2 partially(30), rests 0

    // b1 remaining after s1: 80-50=30; after s2: 30-30=0 (min(30,50)=30)
    ASSERT_EQ(fills.size(), 2u);
    EXPECT_EQ(fills[0].makerOrderId, "s1");
    EXPECT_EQ(fills[0].quantity,     50);
    EXPECT_EQ(fills[1].makerOrderId, "s2");
    EXPECT_EQ(fills[1].quantity,     30);
    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_FALSE(book.hasOrder("s1"));
    EXPECT_TRUE(book.hasOrder("s2"));
    EXPECT_EQ(book.askQtyAt(toTicks(101.0)), 20);  // 50-30=20 remaining
}

TEST_F(OrderBookTest, PriceTimePriority) {
    newBuy("b1", 100.0, 100);  // submitted first → lower seqNum
    newBuy("b2", 100.0, 100);  // submitted second → higher seqNum
    newSell("s1", 99.0, 100);  // can only fill 100 → must fill b1 first

    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].makerOrderId, "b1");
    EXPECT_EQ(fills[0].quantity,     100);
    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_TRUE(book.hasOrder("b2"));
}

TEST_F(OrderBookTest, EmptyPriceLevelRemovedAfterFill) {
    newBuy("b1",  100.0, 100);
    newSell("s1", 99.0,  100);  // full fill — b1 consumed

    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 0);
    // A new SELL at 99 should NOT match anything
    newSell("s2", 99.0, 100);
    EXPECT_EQ(fills.size(), 1u);  // only original fill, no new match
    EXPECT_TRUE(book.hasOrder("s2"));
}

// ── CANCEL tests ───────────────────────────────────────────────────────────

TEST_F(OrderBookTest, Cancel_RemovesOrder) {
    newBuy("b1", 100.0, 100);
    book.processCancel("b1");

    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 0);
}

TEST_F(OrderBookTest, Cancel_RemovesOnlyTargetOrder) {
    newBuy("b1", 100.0, 100);
    newBuy("b2", 100.0, 200);
    book.processCancel("b1");

    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_TRUE(book.hasOrder("b2"));
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 200);  // b2 intact
}

TEST_F(OrderBookTest, Cancel_EmptyPriceLevelCleaned) {
    newBuy("b1", 100.0, 100);
    book.processCancel("b1");
    // After cancel, price level 100.0 in bids must be gone.
    // A SELL at 99.0 should NOT match anything.
    newSell("s1", 99.0, 50);
    EXPECT_TRUE(fills.empty());
    EXPECT_TRUE(book.hasOrder("s1"));
}

TEST_F(OrderBookTest, Cancel_UnknownId_NoOp) {
    newBuy("b1", 100.0, 100);
    testing::internal::CaptureStderr();
    EXPECT_NO_FATAL_FAILURE(book.processCancel("nonexistent"));
    std::string warn = testing::internal::GetCapturedStderr();
    EXPECT_TRUE(book.hasOrder("b1"));
    EXPECT_NE(warn.find("nonexistent"), std::string::npos);
}

TEST_F(OrderBookTest, Cancel_PartiallyFilledOrder) {
    newBuy("b1",  100.0, 200);
    newSell("s1", 99.0,  100);  // fills 100 of b1

    ASSERT_EQ(fills.size(), 1u);
    ASSERT_TRUE(book.hasOrder("b1"));            // 100 remaining
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 100);

    book.processCancel("b1");
    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 0);
}

// ── MODIFY tests ───────────────────────────────────────────────────────────

TEST_F(OrderBookTest, Modify_QtyDecrease_PreservesPriority) {
    newBuy("b1", 100.0, 100);
    newBuy("b2", 100.0, 100);  // b2 is later → lower priority

    // Decrease b1's qty — priority must be preserved (b1 still first)
    book.processModify("b1", 50, toTicks(100.0));
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 150);  // 50 + 100

    // A SELL of 50 should fill b1 (b1 was first, still first after qty decrease)
    newSell("s1", 99.0, 50);
    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].makerOrderId, "b1");
    EXPECT_EQ(fills[0].quantity, 50);
    EXPECT_FALSE(book.hasOrder("b1"));  // b1 fully filled
    EXPECT_TRUE(book.hasOrder("b2"));
}

TEST_F(OrderBookTest, Modify_QtyIncrease_ResetsPriority) {
    newBuy("b1", 100.0, 100);
    newBuy("b2", 100.0, 100);  // b2 submitted after b1

    // Increase b1's qty → priority reset (b1 goes behind b2)
    book.processModify("b1", 200, toTicks(100.0));
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 300);  // 200 + 100

    // A SELL of 100 should fill b2 first (b2 now has earlier position than reset b1)
    newSell("s1", 99.0, 100);
    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].makerOrderId, "b2");
    EXPECT_FALSE(book.hasOrder("b2"));
    EXPECT_TRUE(book.hasOrder("b1"));  // b1 (200) still resting
}

TEST_F(OrderBookTest, Modify_PriceChange_MovesOrderToNewLevel) {
    newBuy("b1", 99.0, 100);
    book.processModify("b1", 100, toTicks(101.0));

    EXPECT_TRUE(book.hasOrder("b1"));
    EXPECT_EQ(book.bidQtyAt(toTicks(99.0)),  0);    // gone from old price
    EXPECT_EQ(book.bidQtyAt(toTicks(101.0)), 100);  // at new price
}

TEST_F(OrderBookTest, Modify_PriceChange_CanTriggerMatch) {
    newSell("s1", 100.0, 100);
    newBuy("b1",  99.0,  100);  // no match initially

    // Modify b1 to price 101 → now crosses s1@100
    book.processModify("b1", 100, toTicks(101.0));

    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].makerOrderId, "s1");
    EXPECT_EQ(fills[0].quantity, 100);
    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_FALSE(book.hasOrder("s1"));
}

TEST_F(OrderBookTest, Modify_UnknownId_NoOp) {
    testing::internal::CaptureStderr();
    EXPECT_NO_FATAL_FAILURE(
        book.processModify("nonexistent", 100, toTicks(100.0))
    );
    std::string warn = testing::internal::GetCapturedStderr();
    EXPECT_NE(warn.find("nonexistent"), std::string::npos);
}

TEST_F(OrderBookTest, Modify_ZeroQty_ActsAsCancel) {
    newBuy("b1", 100.0, 100);
    book.processModify("b1", 0, toTicks(100.0));

    EXPECT_FALSE(book.hasOrder("b1"));
    EXPECT_EQ(book.bidQtyAt(toTicks(100.0)), 0);
    // A SELL should not match anything (price level gone)
    newSell("s1", 99.0, 50);
    EXPECT_TRUE(fills.empty());
}

// ── PRINT tests ────────────────────────────────────────────────────────────

TEST_F(OrderBookTest, Print_ContainsOrdersAndSpread) {
    newSell("s1", 102.0, 200);
    newSell("s2", 101.0, 100);
    newBuy("b1",  100.0, 150);
    newBuy("b2",   99.5, 300);

    testing::internal::CaptureStdout();
    book.print();
    std::string out = testing::internal::GetCapturedStdout();

    EXPECT_NE(out.find("SELL:"),    std::string::npos);
    EXPECT_NE(out.find("BUY:"),     std::string::npos);
    EXPECT_NE(out.find("102."),     std::string::npos);  // far ask
    EXPECT_NE(out.find("101."),     std::string::npos);  // best ask
    EXPECT_NE(out.find("100."),     std::string::npos);  // best bid
    EXPECT_NE(out.find("Best Bid"), std::string::npos);
    EXPECT_NE(out.find("Best Ask"), std::string::npos);
    EXPECT_NE(out.find("Spread"),   std::string::npos);
}

TEST_F(OrderBookTest, Print_EmptyBook) {
    testing::internal::CaptureStdout();
    book.print();
    std::string out = testing::internal::GetCapturedStdout();

    EXPECT_NE(out.find("ORDER BOOK"), std::string::npos);
    EXPECT_EQ(out.find("Spread"),     std::string::npos);  // no spread when empty
}
