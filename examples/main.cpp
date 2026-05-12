#include "threadpool/threadpool.hpp"
#include <iostream>
#include <vector>
#include <numeric>
#include <cmath>

int main() {
    std::cout << "=== Work-Stealing Thread Pool Demo ===\n\n";

    // Create pool with default thread count (hardware concurrency)
    wstpool::ThreadPool pool;
    std::cout << "Pool created with " << pool.worker_count() << " workers\n\n";

    // Example 1: Submit tasks with return values
    std::cout << "[1] Computing squares in parallel...\n";
    {
        std::vector<std::future<int>> futures;
        for (int i = 0; i < 20; ++i) {
            futures.push_back(pool.submit([i]() {
                return i * i;
            }));
        }

        for (int i = 0; i < 20; ++i) {
            std::cout << "  " << i << "^2 = " << futures[i].get() << "\n";
        }
    }

    // Example 2: Parallel reduction (sum of array)
    std::cout << "\n[2] Parallel sum of 1..1000000\n";
    {
        constexpr int N = 1000000;
        std::vector<int> data(N);
        std::iota(data.begin(), data.end(), 1);

        // Split into chunks
        size_t num_chunks = pool.worker_count();
        size_t chunk_size = N / num_chunks;

        std::vector<std::future<long long>> partial_sums;
        for (size_t c = 0; c < num_chunks; ++c) {
            size_t start = c * chunk_size;
            size_t end = (c == num_chunks - 1) ? N : start + chunk_size;

            partial_sums.push_back(pool.submit([&data, start, end]() {
                long long sum = 0;
                for (size_t i = start; i < end; ++i) {
                    sum += data[i];
                }
                return sum;
            }));
        }

        long long total = 0;
        for (auto& f : partial_sums) {
            total += f.get();
        }
        std::cout << "  Sum = " << total << " (expected: "
                  << (static_cast<long long>(N) * (N + 1) / 2) << ")\n";
    }

    // Example 3: Fire-and-forget tasks
    std::cout << "\n[3] Fire-and-forget logging tasks...\n";
    {
        for (int i = 0; i < 5; ++i) {
            pool.submit_detached([i]() {
                // Simulate some I/O work
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            });
        }
        pool.wait_idle();
        std::cout << "  All background tasks completed.\n";
    }

    // Example 4: Nested task submission (recursive parallelism)
    std::cout << "\n[4] Parallel Fibonacci (recursive task spawning)...\n";
    {
        std::function<std::future<int>(wstpool::ThreadPool&, int)> par_fib;
        par_fib = [&par_fib](wstpool::ThreadPool& p, int n) -> std::future<int> {
            if (n <= 1) {
                std::promise<int> prom;
                prom.set_value(n);
                return prom.get_future();
            }
            if (n < 15) {
                // Below threshold, compute sequentially
                return p.submit([n]() {
                    std::function<int(int)> seq_fib = [&seq_fib](int x) -> int {
                        if (x <= 1) return x;
                        return seq_fib(x - 1) + seq_fib(x - 2);
                    };
                    return seq_fib(n);
                });
            }

            auto f1 = par_fib(p, n - 1);
            auto f2 = par_fib(p, n - 2);
            return p.submit([f1 = std::move(f1), f2 = std::move(f2)]() mutable {
                return f1.get() + f2.get();
            });
        };

        auto result = par_fib(pool, 30);
        std::cout << "  Fib(30) = " << result.get() << "\n";
    }

    std::cout << "\n=== Demo Complete ===\n";
    return 0;
}
