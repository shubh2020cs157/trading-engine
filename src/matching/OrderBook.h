// src/matching/OrderBook.h
#pragma once

#include "common/Types.h"
#include <functional>
#include <list>
#include <map>
#include <string>
#include <unordered_map>

namespace trading {

class OrderBook {
public:
    using FillCallback = std::function<void(const Fill&)>;

    explicit OrderBook(FillCallback onFill = nullptr);

    void processNew(Order order);
    void processCancel(const std::string& orderId);
    void processModify(const std::string& orderId, int32_t newQty, Price newPrice);
    void print() const;

    // Test helpers — return total remaining qty at a price level
    int32_t bidQtyAt(Price p) const;
    int32_t askQtyAt(Price p) const;
    bool    hasOrder(const std::string& id) const;

private:
    using PriceLevel = std::list<Order>;

    void tryMatch(Order& aggressor);
    void insertOrder(Order order);
    void removeFromBook(const OrderLocation& loc);
    void emitFill(const std::string& makerId, const std::string& takerId,
                  Side takerSide, Price price, int32_t qty);

    std::map<Price, PriceLevel, std::greater<Price>> bids_;  // highest first
    std::map<Price, PriceLevel, std::less<Price>>    asks_;  // lowest first
    std::unordered_map<std::string, OrderLocation>   index_;
    FillCallback                                     onFill_;
};

} // namespace trading
