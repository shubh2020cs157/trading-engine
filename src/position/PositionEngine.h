// src/position/PositionEngine.h
#pragma once

#include "common/Types.h"

namespace trading {

class PositionEngine {
public:
    void onFill(const Fill& fill);
    void onPrice(double marketPrice);
    void print() const;

    int32_t netQty()        const { return netQty_; }
    double  avgPrice()      const { return avgPrice_; }
    double  realizedPnL()   const { return realizedPnL_; }
    double  unrealizedPnL() const { return unrealizedPnL_; }
    double  totalPnL()      const { return realizedPnL_ + unrealizedPnL_; }

private:
    int32_t netQty_        = 0;
    double  avgPrice_      = 0.0;
    double  realizedPnL_   = 0.0;
    double  unrealizedPnL_ = 0.0;
    double  marketPrice_   = 0.0;
};

} // namespace trading
