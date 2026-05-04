// src/common/Types.h
#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <list>
#include <string>

namespace trading {

// ── Price ────────────────────────────────────────────────────────────────────
// Internally prices are int64_t ticks (price × 10000) to avoid floating-point
// map key equality issues. e.g. 100.25 → 1002500.
using Price = int64_t;

inline Price  toTicks(double p)  { return static_cast<Price>(std::round(p * 10000.0)); }
inline double toDouble(Price p)  { return static_cast<double>(p) / 10000.0; }

// ── Sequence number ───────────────────────────────────────────────────────────
// Monotonic counter for time priority. Guaranteed unique; avoids wall-clock
// non-uniqueness under rapid submission.
inline uint64_t nextSeq() {
    static std::atomic<uint64_t> counter{0};
    return counter.fetch_add(1, std::memory_order_relaxed);
}

// ── Side ──────────────────────────────────────────────────────────────────────
enum class Side { BUY, SELL };

// ── Order ─────────────────────────────────────────────────────────────────────
struct Order {
    std::string id;
    Side        side;
    Price       price;
    int32_t     quantity;      // original quantity
    int32_t     remainingQty;  // decremented on fills
    uint64_t    seqNum;        // assigned by OrderBook::processNew
};

// ── Fill ──────────────────────────────────────────────────────────────────────
// Emitted by the matching engine each time orders cross.
// price is always the MAKER (resting) order's price — industry standard.
// side is the TAKER (aggressor) side — used by PositionEngine.
struct Fill {
    std::string makerOrderId;
    std::string takerOrderId;
    Side        side;      // taker's side
    Price       price;     // maker's price (in ticks)
    int32_t     quantity;
};

// ── CommandType ───────────────────────────────────────────────────────────────
enum class CommandType { NEW, CANCEL, MODIFY, PRINT, FILL, PRICE, STOP };

// ── Command ───────────────────────────────────────────────────────────────────
struct Command {
    CommandType type     = CommandType::STOP;
    std::string orderId;
    Side        side     = Side::BUY;
    Price       price    = 0;
    int32_t     quantity = 0;
};

// ── OrderLocation ─────────────────────────────────────────────────────────────
// Stored in the order index for O(1) cancel/modify.
// 'iter' points directly into the std::list at 'price' on 'side'.
struct OrderLocation {
    Side                       side;
    Price                      price;
    std::list<Order>::iterator iter;
};

} // namespace trading
