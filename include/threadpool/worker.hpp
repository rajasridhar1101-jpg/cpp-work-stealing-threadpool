#pragma once

#include "task_queue.hpp"
#include <thread>
#include <atomic>
#include <random>

namespace wstpool {

class ThreadPool;

/// A worker thread that owns a local deque and can steal from others.
class Worker {
public:
    Worker(ThreadPool* pool, size_t id);
    ~Worker();

    Worker(const Worker&) = delete;
    Worker& operator=(const Worker&) = delete;

    /// Start the worker thread.
    void start();

    /// Signal the worker to stop.
    void stop();

    /// Wait for the worker thread to join.
    void join();

    /// Push a task into this worker's local queue.
    void submit(WorkStealingDeque::Task task);

    /// Get the worker's deque (for stealing).
    WorkStealingDeque& deque();

    /// Get worker ID.
    size_t id() const { return m_id; }

private:
    void run();
    std::optional<WorkStealingDeque::Task> find_task();

    ThreadPool* m_pool;
    size_t m_id;
    WorkStealingDeque m_deque;
    std::thread m_thread;
    std::atomic<bool> m_running{false};
    std::mt19937 m_rng;
};

} // namespace wstpool
