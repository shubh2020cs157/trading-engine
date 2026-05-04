// src/matching/OrderBook.cpp
#include "matching/OrderBook.h"
#include <algorithm>
#include <cassert>
#include <iomanip>
#include <iostream>

namespace trading {

OrderBook::OrderBook(FillCallback onFill) : onFill_(std::move(onFill)) {}

void OrderBook::processNew(Order order) {
    order.seqNum = nextSeq();
    tryMatch(order);
    if (order.remainingQty > 0) {
        insertOrder(std::move(order));
    }
}

void OrderBook::tryMatch(Order& aggressor) {
    if (aggressor.side == Side::BUY) {
        while (!asks_.empty() && aggressor.remainingQty > 0) {
            auto levelIt = asks_.begin();          // lowest ask price
            if (aggressor.price < levelIt->first)  // aggressor price < best ask → no match
                break;

            Order& resting           = levelIt->second.front();
            const std::string restId = resting.id;  // capture before pop_front invalidates ref
            int32_t fillQty          = std::min(aggressor.remainingQty, resting.remainingQty);

            emitFill(restId, aggressor.id, Side::BUY, levelIt->first, fillQty);
            aggressor.remainingQty -= fillQty;
            resting.remainingQty   -= fillQty;

            if (resting.remainingQty == 0) {
                index_.erase(restId);
                levelIt->second.pop_front();
                if (levelIt->second.empty())
                    asks_.erase(levelIt);
            }
        }
    } else {  // SELL
        while (!bids_.empty() && aggressor.remainingQty > 0) {
            auto levelIt = bids_.begin();          // highest bid price
            if (aggressor.price > levelIt->first)  // aggressor price > best bid → no match
                break;

            Order& resting           = levelIt->second.front();
            const std::string restId = resting.id;  // capture before pop_front invalidates ref
            int32_t fillQty          = std::min(aggressor.remainingQty, resting.remainingQty);

            emitFill(restId, aggressor.id, Side::SELL, levelIt->first, fillQty);
            aggressor.remainingQty -= fillQty;
            resting.remainingQty   -= fillQty;

            if (resting.remainingQty == 0) {
                index_.erase(restId);
                levelIt->second.pop_front();
                if (levelIt->second.empty())
                    bids_.erase(levelIt);
            }
        }
    }
}

void OrderBook::insertOrder(Order order) {
    const std::string id    = order.id;
    const Price       price = order.price;
    const Side        side  = order.side;

    if (side == Side::BUY) {
        auto& level = bids_[price];
        level.push_back(std::move(order));
        index_[id] = {Side::BUY, price, std::prev(level.end())};
    } else {
        auto& level = asks_[price];
        level.push_back(std::move(order));
        index_[id] = {Side::SELL, price, std::prev(level.end())};
    }
}

void OrderBook::removeFromBook(const OrderLocation& loc) {
    if (loc.side == Side::BUY) {
        auto levelIt = bids_.find(loc.price);
        assert(levelIt != bids_.end());
        levelIt->second.erase(loc.iter);
        if (levelIt->second.empty()) bids_.erase(levelIt);
    } else {
        auto levelIt = asks_.find(loc.price);
        assert(levelIt != asks_.end());
        levelIt->second.erase(loc.iter);
        if (levelIt->second.empty()) asks_.erase(levelIt);
    }
}

void OrderBook::emitFill(const std::string& makerId, const std::string& takerId,
                          Side takerSide, Price price, int32_t qty) {
    if (onFill_) {
        onFill_(Fill{makerId, takerId, takerSide, price, qty});
    }
}

void OrderBook::processCancel(const std::string& orderId) {
    auto it = index_.find(orderId);
    if (it == index_.end()) {
        std::cerr << "[WARN] CANCEL: unknown order id '" << orderId << "'\n";
        return;
    }
    removeFromBook(it->second);
    index_.erase(it);
}

void OrderBook::processModify(const std::string& orderId,
                               int32_t newQty, Price newPrice) {
    auto it = index_.find(orderId);
    if (it == index_.end()) {
        std::cerr << "[WARN] MODIFY: unknown order id '" << orderId << "'\n";
        return;
    }

    // Extract needed fields before any mutation invalidates references
    const std::string oid   = it->second.iter->id;
    const Side        side  = it->second.iter->side;
    const Price       curPx = it->second.iter->price;
    const int32_t     curRq = it->second.iter->remainingQty;

    bool priceChanged = (newPrice != curPx);
    // Compare against remainingQty: a modify to more than what's currently
    // resting is an increase, triggering a priority reset regardless of
    // the original order quantity.
    bool qtyIncreased = (newQty > curRq);

    if (priceChanged || qtyIncreased) {
        // Cancel existing, re-insert with new seqNum (priority reset)
        Order rebuilt;
        rebuilt.id           = oid;
        rebuilt.side         = side;
        rebuilt.price        = newPrice;
        rebuilt.quantity     = newQty;
        rebuilt.remainingQty = newQty;
        rebuilt.seqNum       = 0;  // processNew unconditionally overwrites this

        removeFromBook(it->second);  // it->second (loc) valid until erase
        index_.erase(it);            // it invalid after this line
        processNew(std::move(rebuilt));  // may immediately match
    } else {
        // Qty decrease only — update in place, seqNum unchanged (preserves priority)
        if (newQty <= 0) {
            // Zero-qty modify is treated as a cancel to avoid resting a dead order
            removeFromBook(it->second);
            index_.erase(it);
            return;
        }
        it->second.iter->remainingQty = newQty;
        it->second.iter->quantity     = newQty;
    }
}

void OrderBook::print() const {
    std::cout << "=== ORDER BOOK ===\n";

    // SELL side: display highest price first (far asks at top, best ask at bottom)
    std::cout << "SELL:\n";
    for (auto it = asks_.rbegin(); it != asks_.rend(); ++it) {
        for (const auto& o : it->second) {
            std::cout << "  " << std::fixed << std::setprecision(4)
                      << std::setw(10) << toDouble(it->first)
                      << "  x  " << std::setw(6) << o.remainingQty
                      << "  [" << o.id << "]\n";
        }
    }

    // BUY side: highest price first (best bid at top)
    std::cout << "BUY:\n";
    for (const auto& [price, level] : bids_) {
        for (const auto& o : level) {
            std::cout << "  " << std::fixed << std::setprecision(4)
                      << std::setw(10) << toDouble(price)
                      << "  x  " << std::setw(6) << o.remainingQty
                      << "  [" << o.id << "]\n";
        }
    }

    if (!bids_.empty() && !asks_.empty()) {
        double bid    = toDouble(bids_.begin()->first);
        double ask    = toDouble(asks_.begin()->first);
        double spread = ask - bid;
        std::cout << std::fixed << std::setprecision(4)
                  << "Best Bid: " << bid
                  << " | Best Ask: " << ask
                  << " | Spread: "  << spread << "\n";
    }
}

int32_t OrderBook::bidQtyAt(Price p) const {
    auto it = bids_.find(p);
    if (it == bids_.end()) return 0;
    int32_t total = 0;
    for (const auto& o : it->second) total += o.remainingQty;
    return total;
}

int32_t OrderBook::askQtyAt(Price p) const {
    auto it = asks_.find(p);
    if (it == asks_.end()) return 0;
    int32_t total = 0;
    for (const auto& o : it->second) total += o.remainingQty;
    return total;
}

bool OrderBook::hasOrder(const std::string& id) const {
    return index_.count(id) > 0;
}

} // namespace trading
