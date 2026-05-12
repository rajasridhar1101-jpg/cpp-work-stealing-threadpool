#include "threadpool/worker.hpp"
#include "threadpool/threadpool.hpp"
#include <chrono>

namespace wstpool {

Worker::Worker(ThreadPool* pool, size_t id)
    : m_pool(pool)
    , m_id(id)
    , m_deque(4096)
    , m_rng(static_cast<unsigned>(id * 7919 + 104729))
{
}

Worker::~Worker() {
    stop();
    if (m_thread.joinable()) {
        m_thread.join();
    }
}

void Worker::start() {
    m_running.store(true, std::memory_order_relaxed);
    m_thread = std::thread(&Worker::run, this);
}

void Worker::stop() {
    m_running.store(false, std::memory_order_release);
}

void Worker::join() {
    if (m_thread.joinable()) {
        m_thread.join();
    }
}

void Worker::submit(WorkStealingDeque::Task task) {
    m_deque.push(std::move(task));
}

WorkStealingDeque& Worker::deque() {
    return m_deque;
}

void Worker::run() {
    size_t idle_spins = 0;
    constexpr size_t MAX_IDLE_SPINS = 64;

    while (m_running.load(std::memory_order_acquire)) {
        auto task = find_task();

        if (task.has_value()) {
            idle_spins = 0;
            task.value()();
        } else {
            // Exponential backoff when idle
            ++idle_spins;
            if (idle_spins < MAX_IDLE_SPINS) {
                // Spin — good for low-latency when tasks arrive quickly
                std::this_thread::yield();
            } else {
                // Sleep briefly to avoid burning CPU when truly idle
                std::this_thread::sleep_for(std::chrono::microseconds(50));
            }
        }
    }

    // Drain remaining tasks before exiting
    while (auto task = m_deque.pop()) {
        task.value()();
    }
}

std::optional<WorkStealingDeque::Task> Worker::find_task() {
    // 1. Try local deque first (fastest, no contention)
    if (auto task = m_deque.pop()) {
        return task;
    }

    // 2. Try stealing from a random victim
    size_t num_workers = m_pool->worker_count();
    if (num_workers <= 1) {
        return std::nullopt;
    }

    // Random victim selection — avoids thundering herd
    std::uniform_int_distribution<size_t> dist(0, num_workers - 1);
    size_t attempts = num_workers; // Try stealing from each worker at most once

    for (size_t i = 0; i < attempts; ++i) {
        size_t victim = dist(m_rng);
        if (victim == m_id) continue;

        if (auto task = m_pool->get_worker(victim).deque().steal()) {
            return task;
        }
    }

    return std::nullopt;
}

} // namespace wstpool
