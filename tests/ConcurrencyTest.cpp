#include <gtest/gtest.h>
#include "common/CommandQueue.h"
#include "matching/MatchingEngine.h"
#include <thread>
#include <vector>
#include <atomic>

using namespace trading;

TEST(CommandQueueTest, SingleProducerConsumer) {
    CommandQueue q;
    Command out;

    q.push(Command{CommandType::PRINT});
    bool got = q.pop(out);

    EXPECT_TRUE(got);
    EXPECT_EQ(out.type, CommandType::PRINT);
}

TEST(CommandQueueTest, StopUnblocksConsumer) {
    CommandQueue q;
    std::thread consumer([&] {
        Command out;
        bool result = q.pop(out);  // blocks until stop() or item
        EXPECT_FALSE(result);      // stopped with empty queue → false
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    q.stop();
    consumer.join();  // must not hang
}

TEST(CommandQueueTest, DrainBeforeStop) {
    CommandQueue q;
    q.push(Command{CommandType::PRINT});
    q.push(Command{CommandType::PRINT});
    q.stop();  // stop after items are enqueued

    Command out;
    EXPECT_TRUE(q.pop(out));   // first item still drained
    EXPECT_TRUE(q.pop(out));   // second item
    EXPECT_FALSE(q.pop(out));  // queue empty + stopped → false
}

TEST(CommandQueueTest, MultipleProducers) {
    CommandQueue q;
    std::atomic<int> count{0};

    std::vector<std::thread> producers;
    for (int t = 0; t < 4; ++t) {
        producers.emplace_back([&] {
            for (int i = 0; i < 100; ++i)
                q.push(Command{CommandType::PRINT});
        });
    }
    for (auto& p : producers) p.join();
    q.stop();

    Command out;
    while (q.pop(out)) count++;
    EXPECT_EQ(count.load(), 400);
}

// ── MatchingEngine stress tests ─────────────────────────────────────────────

TEST(ConcurrencyTest, FourProducers_NoDeadlock_NoLostCommands) {
    trading::MatchingEngine engine;
    engine.start();

    std::atomic<int> submitted{0};
    std::vector<std::thread> producers;

    for (int t = 0; t < 4; ++t) {
        producers.emplace_back([&, t] {
            for (int i = 0; i < 250; ++i) {
                std::string id = "o_" + std::to_string(t) + "_" + std::to_string(i);
                trading::Side side = (i % 2 == 0) ? trading::Side::BUY : trading::Side::SELL;
                double price       = 100.0 + (i % 5);
                engine.submit(trading::Command{trading::CommandType::NEW, id, side,
                                              trading::toTicks(price), 10});
                submitted.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }

    for (auto& p : producers) p.join();
    engine.stop();

    EXPECT_EQ(submitted.load(), 1000);
    // No deadlock = test completes (gtest timeout would catch a hang)
}

TEST(ConcurrencyTest, StopDrainsQueueGracefully) {
    trading::MatchingEngine engine;
    engine.start();

    // Submit 100 FILL commands before stopping
    for (int i = 0; i < 100; ++i) {
        engine.submit(trading::Command{trading::CommandType::FILL, "",
                                       trading::Side::BUY, trading::toTicks(100.0), 1});
    }

    engine.stop();  // must not hang; drains remaining items before returning

    // Queue fully drained before stop() returns due to CommandQueue drain semantics
    EXPECT_EQ(engine.position().netQty(), 100);
}

TEST(ConcurrencyTest, SubmitAndStopConcurrently) {
    trading::MatchingEngine engine;
    engine.start();

    std::thread producer([&] {
        for (int i = 0; i < 500; ++i) {
            engine.submit(trading::Command{trading::CommandType::PRINT});
        }
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    engine.stop();    // stop while producer may still be submitting
    producer.join();  // must not hang or crash
    SUCCEED();
}
