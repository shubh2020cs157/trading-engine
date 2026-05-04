# Trading Engine

In-memory order matching engine with position and PnL tracking, built in C++17.

Implements price-time priority matching, partial fills, CANCEL/MODIFY with correct priority semantics, and a producer-consumer concurrency model for the command pipeline.

## Build

**Prerequisites:** CMake 3.16+, C++17 compiler (AppleClang 13+, GCC 9+, or Clang 10+), internet access (GoogleTest 1.14.0 downloaded automatically via FetchContent).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

## Run Tests

```bash
./build/tests/trading_engine_tests
```

50 tests across 4 suites: OrderBook (22), PositionEngine (14), MatchingEngine (7), CommandQueue+Concurrency (7).

## Run the CLI

```bash
./build/src/trading_engine
```

Reads commands from stdin. Type `EXIT` to quit.

## Command Reference

### Order Matching

| Command | Format | Example |
|---|---|---|
| `NEW` | `NEW <id> <BUY\|SELL> <qty> <price>` | `NEW order1 BUY 100 100.50` |
| `CANCEL` | `CANCEL <id>` | `CANCEL order1` |
| `MODIFY` | `MODIFY <id> <qty> <price>` | `MODIFY order1 50 101.00` |
| `PRINT` | `PRINT` | Displays order book + position |

### Position & PnL

| Command | Format | Example |
|---|---|---|
| `FILL` | `FILL <BUY\|SELL> <qty> <price>` | `FILL BUY 100 100.50` |
| `PRICE` | `PRICE <price>` | `PRICE 102.00` |

### Example Session

```
NEW b1 BUY 200 100.00
NEW b2 BUY 100 99.50
NEW s1 SELL 100 100.00
PRICE 101.00
PRINT
MODIFY b2 150 99.50
CANCEL b1
EXIT
```

## Architecture

```
stdin ──► producerLoop ──► CommandQueue ──► consumer thread ──► dispatch()
                                                                    │
                                                         ┌──────────┴──────────┐
                                                         ▼                     ▼
                                                      OrderBook          PositionEngine
                                                         │
                                                  FillCallback
                                                         │
                                                         └──────────────► PositionEngine::onFill
```

The matching engine is intentionally **single-threaded** on the consumer side. All commands (NEW, CANCEL, MODIFY, FILL, PRICE, PRINT) are dispatched sequentially by one consumer thread. This eliminates locking on the hot path — the order book and position state are never accessed from more than one thread simultaneously. Multiple producers submit to a thread-safe `CommandQueue` (mutex + condvar).

This is the **LMAX Disruptor** pattern used by CME Globex and NSE: the critical path is free of contention.

## Design Decisions

### Integer Ticks for Prices

Prices are stored as `int64_t` (`price × 10000`) internally. Using `double` as a `std::map` key is broken: floating-point parsing of the same string can produce slightly different bit patterns, placing the same price at two different map entries. Integer ticks eliminate this entirely. All external I/O converts at the boundary via `toTicks()` / `toDouble()`.

### Sequence Numbers for Time Priority

Time priority uses a global atomic monotonic counter (`nextSeq()`), not a wall-clock timestamp. Two orders submitted in the same microsecond would get identical timestamps, breaking deterministic ordering. Sequence numbers are guaranteed unique and fast (single atomic increment with `memory_order_relaxed`). Within a price level, orders are stored in insertion order in a `std::list` — FIFO, which is equivalent to time priority without needing to sort.

### `std::list` + Iterator Index for O(1) CANCEL

Each price level stores orders in a `std::list<Order>`. The order index maps `order_id → {side, price, std::list::iterator}`. Cancel and modify are O(1) list erase (iterator is cached at insertion). The overall CANCEL complexity is O(log n) due to the `unordered_map` lookup dominating.

Compare to `std::deque`: deque gives O(n) middle erase. For a book with deep levels, the `std::list` + iterator index is the industry-standard approach.

### MODIFY Priority Rules

| Change type | Priority effect | Reason |
|---|---|---|
| Quantity decrease | **Preserved** | Standard exchange rule — rewarding passive liquidity |
| Quantity increase | **Reset** | Prevents queue-jumping via inflate-then-shrink |
| Price change | **Reset** | Economically equivalent to a new order |

Implemented by: qty decrease → in-place update (seqNum unchanged); qty increase or price change → cancel + re-insert via `processNew` (new seqNum assigned).

### Position Tracking: Taker Perspective

The `PositionEngine` tracks the **taker's** (aggressor's) side. When a BUY aggressor matches a resting SELL, the fill is recorded as `side=BUY`, opening a long. This is consistent with how prime brokers and clearing systems track P&L — you took the trade, you bear the position.

Manual `FILL` commands follow the same convention, enabling standalone use of the PnL engine without the matching engine.

### Unrealized PnL

`unrealizedPnL = (marketPrice - avgPrice) × netQty`

Works correctly for both long (positive `netQty`) and short (negative `netQty`) positions. Updated on every `onFill` (using the last known market price) and on every `PRICE` command. Requires a `PRICE` command to be meaningful — until then, `marketPrice = 0`.

## Known Limitations

- **Single symbol** — no instrument multiplexing
- **Limit orders only** — no market orders, no IOC/FOK/GTC flags  
- **In-memory only** — no persistence, no recovery after restart
- **No self-trade prevention** — an order can match against itself if submitted from different sides with the same account
- **Price precision** — up to 4 decimal places (tick = 0.0001); prices requiring more precision will be silently truncated

## File Map

| File | Responsibility |
|---|---|
| `src/common/Types.h` | `Price`, `Side`, `Order`, `Fill`, `Command`, `OrderLocation`, `nextSeq()` |
| `src/common/CommandQueue.h` | Thread-safe queue: mutex + condvar, header-only |
| `src/matching/OrderBook.h/.cpp` | Price-time priority matching, CANCEL, MODIFY, PRINT |
| `src/matching/MatchingEngine.h/.cpp` | Owns OrderBook + PositionEngine, wires fill callback, manages consumer thread |
| `src/position/PositionEngine.h/.cpp` | Long/short tracking, weighted avg price, realized/unrealized PnL |
| `src/main.cpp` | Stdin parser → `MatchingEngine::submit()`, thread lifecycle |
| `tests/OrderBookTest.cpp` | 22 OrderBook unit tests |
| `tests/MatchingEngineTest.cpp` | 7 integration tests (fill → position update, async mode) |
| `tests/PositionEngineTest.cpp` | 14 PositionEngine unit tests |
| `tests/ConcurrencyTest.cpp` | 7 producer-consumer stress tests |
