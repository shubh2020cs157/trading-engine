// src/matching/MatchingEngine.h
#pragma once

#include "matching/OrderBook.h"
#include "position/PositionEngine.h"
#include "common/CommandQueue.h"
#include <thread>

namespace trading {

class MatchingEngine {
public:
    MatchingEngine();
    ~MatchingEngine();

    // Non-copyable, non-movable (owns a thread and queue)
    MatchingEngine(const MatchingEngine&)            = delete;
    MatchingEngine& operator=(const MatchingEngine&) = delete;

    // Single-threaded dispatch — used in tests and inline mode
    void process(const Command& cmd);

    // Async mode: start consumer thread, submit commands from producers
    void start();
    void stop();
    void submit(Command cmd);

    const PositionEngine& position() const { return position_; }

private:
    void dispatch(const Command& cmd);
    void run();

    OrderBook      book_;
    PositionEngine position_;
    CommandQueue   queue_;
    std::thread    consumer_;
};

} // namespace trading
