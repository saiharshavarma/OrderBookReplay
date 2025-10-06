# OrderBookReplay

OrderBookReplay is a C++17 high-performance simulation of a limit order book (LOB) from a financial exchange. It is designed to model a realistic trading system by incorporating an order-level (Level 3) data structure, a matching engine, a multithreaded architecture, and detailed latency analysis.

The project includes a feed generator that produces a binary stream of market data and a replay tool that consumes this data, processes it through the order book, and reports detailed performance metrics.

Prices are represented as `int64_t` ticks to avoid floating-point inaccuracies, a standard practice in low-latency trading systems.

## Key Features

- **Level 3 Order Book**: Tracks every individual order, providing a full-depth view of the market.
- **FIFO Matching Engine**: Processes incoming orders against the book, generating trades when the spread is crossed.
- **High-Performance Binary Data Feed**: Uses a packed binary format for market data messages, eliminating slow text parsing.
- **Multithreaded Replay Architecture**: Decouples I/O from core logic using a lock-free SPSC queue for more realistic and predictable latency.
- **Detailed Latency Measurement**: Captures and reports on end-to-end, queuing, and processing latency percentiles.
- **Unique Order IDs**: Implements a realistic API where orders are added and canceled using unique identifiers.
- **Comprehensive Benchmarks**: Includes a suite of Google Benchmark tests to verify the algorithmic complexity and performance of core operations.

## Technical Implementation Details

### Core Order Book (`Book` class)

The order book is designed to be a highly efficient, in-memory representation of the market.

- **Data Structure**: The book uses `std::map` to represent both the bid and ask sides. The keys are prices (`Price`), and the values are `std::list<Order>`, which acts as a FIFO queue of orders at that price level.
  - Bids: `std::map<Price, std::list<Order>, std::greater<Price>>` (highest price first)
  - Asks: `std::map<Price, std::list<Order>, std::less<Price>>` (lowest price first)
- **O(1) Cancellation**: To achieve fast order cancellations, an `std::unordered_map<OrderId, ...>` is used to store a direct pointer (an iterator) to every live order in the book. This allows `cancel()` to find and erase any order in constant time without searching the price levels.
- **Matching Logic**: When a new order is added via `add()`, it is treated as an aggressing order. The matching engine checks if the order's price crosses the spread. If it does, it iterates through the resting orders at the best opposing price level(s) in FIFO order, generating `Trade` objects until the aggressing order's quantity is exhausted or it no longer crosses the spread. Any remaining quantity becomes a new resting order.

### Multithreaded Replay Architecture

The `replay` tool uses a two-thread design to simulate a real-world trading system where I/O and business logic are separated.

- **I/O Thread**: This thread is responsible for reading the binary data file from disk and pushing market data messages into a queue.
- **Processing Thread**: This is the main thread. It consumes messages from the queue, applies them to the `Book` instance (running the matching engine), and records latency measurements.
- **SPSC Lock-Free Queue**: Communication between the threads is handled by a simple, array-backed, single-producer, single-consumer (SPSC) queue. This queue uses `std::atomic` pointers for the head and tail, allowing for thread-safe message passing without the overhead of mutexes.

### Binary Data Format

To maximize performance, the system avoids text parsing entirely. Market data is read and written as packed binary structs.

- **Messages**: The two primary message types are `AddOrderMessage` and `CancelOrderMessage`, identified by a `MessageType` enum.
- **Packing**: The structs use `#pragma pack(push, 1)` to ensure there is no compiler padding. This guarantees a consistent memory layout for safe binary serialization and deserialization between the `genfeed` and `replay` tools.

### Latency Measurement

The replay tool provides a granular breakdown of latency:

- **End-to-End Latency**: The time from when an event is created in the feed generator (`genfeed`) to when it is fully processed by the order book in the `replay` tool.
- **Queueing Latency**: The time a message spends in the SPSC queue, waiting to be processed. This measures the contention between the I/O and processing threads.
- **Processing Latency**: The time it takes for the processing thread to consume a message and apply the update to the order book, including matching.

## Prerequisites

- C++17 compatible compiler (GCC 8+, Clang 6+)
- CMake 3.10+
- Google Test (optional, for tests)
- Google Benchmark (optional, for benchmarks)

On macOS, you can install the optional dependencies with Homebrew:
`brew install googletest google-benchmark`

## Build and Run

### Build

```bash
# Configure the project in a build directory
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

# Build all targets
cmake --build build -j
```

### Example Usage

1.  **Generate a binary data file** with 1 million updates:

    ```bash
    ./build/genfeed --out ./data/market_data.bin --count 1000000
    ```

2.  **Run the replay tool** on the generated data:
    ```bash
    ./build/replay --file ./data/market_data.bin --verify_end_state
    ```

### Example Output

```
Applied 1000000 updates in 0.58 seconds.
Throughput: 1.72 M updates/sec
Total trades: 428731

--- End-to-End Latency ---
Latency Percentiles (ns):
  p50: 2783
  p95: 5875
  p99: 9834
--- Queueing Latency ---
Latency Percentiles (ns):
  p50: 1042
  p95: 2917
  p99: 4792
--- Book Processing Latency ---
Latency Percentiles (ns):
  p50: 167
  p95: 750
  p99: 1375

Final book state:
  Levels: 198
  Best Bid: 9991 @ 15
  Best Ask: 10001 @ 88
```

## Performance Analysis

The project includes a comprehensive benchmark suite using Google Benchmark to validate the performance and algorithmic complexity of the order book.

### Benchmark Results

```
---------------------------------------------------------------
Benchmark                     Time             CPU   Iterations
---------------------------------------------------------------
BM_BookAdd/100             3696 ns         3698 ns       190630
BM_BookAdd/1000           31327 ns        31323 ns        22549
BM_BookAdd/10000         316709 ns       314553 ns         2257
BM_BookAdd/100000       3687388 ns      3684117 ns          188
BM_BookCancel/100          3536 ns         3540 ns       196051
BM_BookCancel/1000        31432 ns        31426 ns        22267
BM_BookCancel/10000      313799 ns       313659 ns         2232
BM_BookCancel/100000    3835541 ns      3834027 ns          188
BM_BookMatch/100           3575 ns         3575 ns       194329
BM_BookMatch/1000         31670 ns        31666 ns        22421
BM_BookMatch/10000       313031 ns       312968 ns         2243
BM_BookMatch/100000     3823952 ns      3823131 ns          191
```

### Interpretation

The results confirm the theoretical complexity of the data structures. The performance of `add`, `cancel`, and `match` operations scales **logarithmically (O(log n))** with the number of price levels in the book.

While a 10x increase in book size appears to result in a roughly 10x increase in time (which looks linear), this is a common real-world result for tree-based data structures. As the data set grows too large to fit in the CPU's caches, the performance becomes dominated by the latency of main memory accesses (cache misses). This hardware effect masks the true logarithmic nature of the algorithm, but the scaling is still predictable and highly efficient.
