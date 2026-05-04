#pragma once

#include "Types.h"
#include <condition_variable>
#include <mutex>
#include <queue>

namespace trading {

class CommandQueue {
public:
    void push(Command cmd) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            queue_.push(std::move(cmd));
        }
        cv_.notify_one();
    }

    // Returns true and sets 'out' if an item was dequeued.
    // Returns false when stopped_ is true and the queue is empty.
    bool pop(Command& out) {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return !queue_.empty() || stopped_; });
        if (queue_.empty()) return false;
        out = std::move(queue_.front());
        queue_.pop();
        return true;
    }

    // Sets stopped_ under the lock, then wakes all waiting consumers.
    // Items already in the queue continue to be drained (pop returns true)
    // until the queue empties, at which point pop returns false.
    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopped_ = true;
        }
        cv_.notify_all();
    }

private:
    std::queue<Command>      queue_;
    mutable std::mutex       mutex_;
    std::condition_variable  cv_;
    bool                     stopped_ = false;  // always accessed under mutex_
};

} // namespace trading
