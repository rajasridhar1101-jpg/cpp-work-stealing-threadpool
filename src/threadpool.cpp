#include "threadpool/threadpool.hpp"
#include <algorithm>

namespace wstpool {

ThreadPool::ThreadPool(size_t num_threads) {
    if (num_threads == 0) {
        num_threads = std::thread::hardware_concurrency();
        if (num_threads == 0) num_threads = 4; // Fallback
    }

    m_workers.reserve(num_threads);
    for (size_t i = 0; i < num_threads; ++i) {
        m_workers.emplace_back(std::make_unique<Worker>(this, i));
    }

    // Start all workers
    for (auto& worker : m_workers) {
        worker->start();
    }
}

ThreadPool::~ThreadPool() {
    m_running.store(false, std::memory_order_release);

    for (auto& worker : m_workers) {
        worker->stop();
    }
    for (auto& worker : m_workers) {
        worker->join();
    }
}

void ThreadPool::submit_detached(std::function<void()> task) {
    size_t idx = select_worker();
    m_workers[idx]->submit(std::move(task));
}

void ThreadPool::wait_idle() {
    // Spin until all deques are empty
    bool all_empty = false;
    while (!all_empty) {
        all_empty = true;
        for (auto& worker : m_workers) {
            if (!worker->deque().empty()) {
                all_empty = false;
                break;
            }
        }
        if (!all_empty) {
            std::this_thread::yield();
        }
    }
    // Give workers time to finish executing their current tasks
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

size_t ThreadPool::select_worker() {
    // Round-robin distribution for even load spreading
    size_t idx = m_next_worker.fetch_add(1, std::memory_order_relaxed);
    return idx % m_workers.size();
}

} // namespace wstpool
