#include "threadpool/threadpool.hpp"
#include <iostream>
#include <chrono>
#include <numeric>
#include <vector>
#include <future>
#include <functional>
#include <cmath>

using namespace std::chrono;
using Clock = high_resolution_clock;

// Simulate CPU-bound work
volatile double sink = 0;
void cpu_work(int iterations = 1000) {
    double result = 1.0;
    for (int i = 1; i <= iterations; ++i) {
        result += std::sin(static_cast<double>(i)) * std::cos(static_cast<double>(i));
    }
    sink = result;
}

// Benchmark helper
struct BenchResult {
    double avg_ms;
    double min_ms;
    double max_ms;
    double throughput; // tasks per second
};

template <typename Fn>
BenchResult benchmark(const std::string& name, int num_tasks, int runs, Fn&& fn) {
    std::vector<double> times;
    times.reserve(runs);

    for (int r = 0; r < runs; ++r) {
        auto start = Clock::now();
        fn(num_tasks);
        auto end = Clock::now();
        times.push_back(duration_cast<microseconds>(end - start).count() / 1000.0);
    }

    double avg = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
    double min_t = *std::min_element(times.begin(), times.end());
    double max_t = *std::max_element(times.begin(), times.end());
    double throughput = (num_tasks / avg) * 1000.0;

    return {avg, min_t, max_t, throughput};
}

void print_result(const std::string& name, const BenchResult& r) {
    std::cout << "  " << name << ":\n"
              << "    Avg: " << r.avg_ms << " ms | "
              << "Min: " << r.min_ms << " ms | "
              << "Max: " << r.max_ms << " ms | "
              << "Throughput: " << static_cast<int>(r.throughput) << " tasks/sec\n";
}

// ===== Benchmark: Work-Stealing Thread Pool =====
void bench_threadpool(int num_tasks) {
    wstpool::ThreadPool pool;
    std::vector<std::future<void>> futures;
    futures.reserve(num_tasks);

    for (int i = 0; i < num_tasks; ++i) {
        futures.push_back(pool.submit(cpu_work, 500));
    }

    for (auto& f : futures) {
        f.get();
    }
}

// ===== Benchmark: std::async (system thread pool / new threads) =====
void bench_std_async(int num_tasks) {
    std::vector<std::future<void>> futures;
    futures.reserve(num_tasks);

    for (int i = 0; i < num_tasks; ++i) {
        futures.push_back(std::async(std::launch::async, cpu_work, 500));
    }

    for (auto& f : futures) {
        f.get();
    }
}

// ===== Benchmark: Single-threaded baseline =====
void bench_single_thread(int num_tasks) {
    for (int i = 0; i < num_tasks; ++i) {
        cpu_work(500);
    }
}

// ===== Benchmark: Fine-grained tasks (high contention) =====
void bench_fine_grained(int num_tasks) {
    wstpool::ThreadPool pool;
    std::atomic<int> counter{0};
    std::vector<std::future<void>> futures;
    futures.reserve(num_tasks);

    for (int i = 0; i < num_tasks; ++i) {
        futures.push_back(pool.submit([&counter]() {
            counter.fetch_add(1, std::memory_order_relaxed);
        }));
    }

    for (auto& f : futures) {
        f.get();
    }
}

int main() {
    std::cout << "=== Work-Stealing Thread Pool Benchmark ===\n";
    std::cout << "Hardware threads: " << std::thread::hardware_concurrency() << "\n\n";

    constexpr int RUNS = 5;

    // --- CPU-bound tasks ---
    std::cout << "[1] CPU-Bound Tasks (1000 tasks, 500 iterations each)\n";
    {
        auto r1 = benchmark("ThreadPool", 1000, RUNS, [](int n) { bench_threadpool(n); });
        auto r2 = benchmark("std::async", 1000, RUNS, [](int n) { bench_std_async(n); });
        auto r3 = benchmark("SingleThread", 1000, RUNS, [](int n) { bench_single_thread(n); });
        print_result("Work-Stealing Pool", r1);
        print_result("std::async", r2);
        print_result("Single Thread", r3);
        std::cout << "    Speedup vs single-thread: " << (r3.avg_ms / r1.avg_ms) << "x\n";
        std::cout << "    Speedup vs std::async:    " << (r2.avg_ms / r1.avg_ms) << "x\n\n";
    }

    // --- High-volume fine-grained tasks ---
    std::cout << "[2] Fine-Grained Tasks (100000 trivial tasks)\n";
    {
        auto r1 = benchmark("ThreadPool", 100000, RUNS, [](int n) { bench_fine_grained(n); });
        print_result("Work-Stealing Pool", r1);
        std::cout << "\n";
    }

    // --- Scaling test ---
    std::cout << "[3] Scaling Test (varying task counts)\n";
    for (int num_tasks : {100, 1000, 10000, 50000}) {
        auto r = benchmark("ThreadPool", num_tasks, RUNS, [](int n) { bench_threadpool(n); });
        std::cout << "    " << num_tasks << " tasks: "
                  << r.avg_ms << " ms ("
                  << static_cast<int>(r.throughput) << " tasks/sec)\n";
    }

    std::cout << "\n=== Benchmark Complete ===\n";
    return 0;
}
