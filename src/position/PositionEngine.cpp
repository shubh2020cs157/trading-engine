// src/position/PositionEngine.cpp
#include "position/PositionEngine.h"
#include <iomanip>
#include <iostream>

namespace trading {

void PositionEngine::onFill(const Fill& fill) {
    double  price = toDouble(fill.price);
    int32_t qty   = fill.quantity;

    if (fill.side == Side::BUY) {
        if (netQty_ >= 0) {
            // Flat or long → extend long
            avgPrice_ = (netQty_ * avgPrice_ + qty * price) /
                        static_cast<double>(netQty_ + qty);
            netQty_  += qty;
        } else {
            // Short → covering
            int32_t closeQty = std::min(qty, -netQty_);
            realizedPnL_ += (avgPrice_ - price) * closeQty;
            netQty_      += qty;
            if (netQty_ > 0) {
                avgPrice_ = price;   // flipped to long
            } else if (netQty_ == 0) {
                avgPrice_ = 0.0;     // flat
            }
            // netQty_ < 0: still short, avgPrice_ unchanged
        }
    } else {  // SELL
        if (netQty_ <= 0) {
            // Flat or short → extend short
            int32_t absQty = -netQty_;
            avgPrice_ = (absQty * avgPrice_ + qty * price) /
                        static_cast<double>(absQty + qty);
            netQty_  -= qty;
        } else {
            // Long → closing
            int32_t closeQty = std::min(qty, netQty_);
            realizedPnL_ += (price - avgPrice_) * closeQty;
            netQty_      -= qty;
            if (netQty_ < 0) {
                avgPrice_ = price;   // flipped to short
            } else if (netQty_ == 0) {
                avgPrice_ = 0.0;     // flat
            }
            // netQty_ > 0: still long, avgPrice_ unchanged
        }
    }

    // Recalculate unrealized with current market price
    unrealizedPnL_ = (marketPrice_ - avgPrice_) * static_cast<double>(netQty_);
}

void PositionEngine::onPrice(double marketPrice) {
    marketPrice_   = marketPrice;
    unrealizedPnL_ = (marketPrice_ - avgPrice_) * static_cast<double>(netQty_);
}

void PositionEngine::print() const {
    std::cout << "=== POSITION ===\n"
              << std::fixed << std::setprecision(4)
              << "Net Quantity   : " << std::setw(10) << netQty_        << "\n"
              << "Avg Price      : " << std::setw(10) << avgPrice_       << "\n"
              << "Market Price   : " << std::setw(10) << marketPrice_    << "\n"
              << "Realized PnL   : " << std::setw(10) << realizedPnL_   << "\n"
              << "Unrealized PnL : " << std::setw(10) << unrealizedPnL_ << "\n"
              << "Total PnL      : " << std::setw(10) << totalPnL()     << "\n";
}

} // namespace trading
