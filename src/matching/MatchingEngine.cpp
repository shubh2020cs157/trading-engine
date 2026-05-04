// src/matching/MatchingEngine.cpp
#include "matching/MatchingEngine.h"

namespace trading {

MatchingEngine::MatchingEngine()
    : book_([this](const Fill& f) { position_.onFill(f); }) {}

MatchingEngine::~MatchingEngine() {
    // Ensure consumer thread is joined on destruction even if stop() was not called
    if (consumer_.joinable()) {
        queue_.stop();
        consumer_.join();
    }
}

void MatchingEngine::process(const Command& cmd) {
    dispatch(cmd);
}

void MatchingEngine::submit(Command cmd) {
    queue_.push(std::move(cmd));
}

void MatchingEngine::start() {
    // Guard against double-start: assigning to a joinable thread calls std::terminate
    if (consumer_.joinable()) return;
    consumer_ = std::thread([this] { run(); });
}

void MatchingEngine::stop() {
    queue_.stop();
    if (consumer_.joinable()) consumer_.join();
}

void MatchingEngine::run() {
    Command cmd;
    while (queue_.pop(cmd)) {
        dispatch(cmd);
    }
}

void MatchingEngine::dispatch(const Command& cmd) {
    switch (cmd.type) {
        case CommandType::NEW:
            book_.processNew({cmd.orderId, cmd.side, cmd.price,
                              cmd.quantity, cmd.quantity, 0});
            break;
        case CommandType::CANCEL:
            book_.processCancel(cmd.orderId);
            break;
        case CommandType::MODIFY:
            book_.processModify(cmd.orderId, cmd.quantity, cmd.price);
            break;
        case CommandType::FILL:
            position_.onFill(Fill{"", "", cmd.side, cmd.price, cmd.quantity});
            break;
        case CommandType::PRICE:
            position_.onPrice(toDouble(cmd.price));
            break;
        case CommandType::PRINT:
            book_.print();
            position_.print();
            break;
        case CommandType::STOP:
            break;
    }
}

} // namespace trading
