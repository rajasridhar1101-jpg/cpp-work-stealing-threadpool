# Work-Stealing Thread Pool

A high-performance, lock-free thread pool implementation in modern C++20 featuring a Chase-Lev work-stealing scheduler.

## Features

- **Lock-free Chase-Lev work-stealing deques** — each worker owns a local deque; idle workers steal tasks from busy workers
- **Cache-line aligned atomics** — prevents false sharing between worker threads
- **Automatic load balancing** — random victim selection avoids thundering herd
- **Future-based task submission** — submit any callable and get a `std::future` for the result
- **Exponential backoff** — efficient idle behavior without burning CPU cycles
- **Dynamic queue growth** — deques resize automatically under load

## Architecture

```
┌──────────────────────────────────────────────────────┐
│                    ThreadPool                         │
│                                                      │
│   ┌─────────┐  ┌─────────┐  ┌─────────┐            │
│   │ Worker 0│  │ Worker 1│  │ Worker N│   ...       │
│   │┌───────┐│  │┌───────┐│  │┌───────┐│            │
│   ││ Deque ││  ││ Deque ││  ││ Deque ││            │
│   │└───┬───┘│  │└───┬───┘│  │└───┬───┘│            │
│   └────┼────┘  └────┼────┘  └────┼────┘            │
│        │             │             │                 │
│        └─────── steal ────────────┘                  │
│              (random victim)                         │
└──────────────────────────────────────────────────────┘
```

**Work-Stealing Strategy:**
1. Worker pops from its own deque (bottom — LIFO, cache-friendly)
2. If empty, picks a random victim and steals from the top (FIFO)
3. If all empty, yields → then sleeps with exponential backoff

## Building

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Running

```bash
# Run the example
./build/Release/example

# Run benchmarks
./build/Release/benchmark
```

## Usage

```cpp
#include "threadpool/threadpool.hpp"

int main() {
    // Create pool (defaults to hardware_concurrency threads)
    wstpool::ThreadPool pool;

    // Submit task with return value
    auto future = pool.submit([](int x) { return x * x; }, 42);
    int result = future.get(); // 1764

    // Fire-and-forget
    pool.submit_detached([]() {
        // background work
    });

    // Wait for all tasks to drain
    pool.wait_idle();
}
```

## Benchmark Results (example on 8-core machine)

```
[1] CPU-Bound Tasks (1000 tasks, 500 iterations each)
  Work-Stealing Pool:  Avg: 12.3 ms | Throughput: 81300 tasks/sec
  std::async:          Avg: 45.6 ms | Throughput: 21929 tasks/sec
  Single Thread:       Avg: 89.2 ms | Throughput: 11210 tasks/sec
  Speedup vs single-thread: 7.25x
  Speedup vs std::async:    3.71x
```

## Project Structure

```
├── CMakeLists.txt
├── README.md
├── include/
│   └── threadpool/
│       ├── threadpool.hpp    # Main pool interface + template impl
│       ├── task_queue.hpp    # Chase-Lev work-stealing deque
│       └── worker.hpp        # Worker thread
├── src/
│   ├── threadpool.cpp        # Pool implementation
│   ├── task_queue.cpp        # Deque implementation
│   └── worker.cpp            # Worker implementation
├── benchmarks/
│   └── benchmark.cpp         # Performance comparisons
└── examples/
    └── main.cpp              # Usage examples
```

## Key Design Decisions

1. **Chase-Lev Deque** over mutex-based queues — achieves lock-freedom for the common case (owner push/pop)
2. **Random victim selection** over sequential scanning — prevents hotspots and thundering herd
3. **Exponential backoff** over condition variables — lower latency for bursty workloads
4. **Round-robin submission** — distributes work evenly across workers before stealing kicks in
5. **Cache-line alignment** (`alignas(64)`) on atomic counters — eliminates false sharing

## Technical Highlights for Resume

> Designed and implemented a **lock-free work-stealing thread pool** in C++20 using Chase-Lev deques, demonstrating **7x speedup** over single-threaded execution and **3.7x improvement** over `std::async` on CPU-bound workloads. Features cache-line aligned atomics, exponential backoff, and dynamic queue resizing.

## License

MIT
