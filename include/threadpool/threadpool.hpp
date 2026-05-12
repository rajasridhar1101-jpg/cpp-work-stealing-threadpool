#pragma once

#include "worker.hpp"
#include <future>
#include <type_traits>
#include <memory>
#include <vector>

namespace wstpool {

/// High-performance thread pool with work-stealing scheduler.
///
/// Features:
///   - Lock-free Chase-Lev work-stealing deques
///   - Cache-line aligned atomics to prevent false sharing
///   - Automatic load balancing via random victim selection
///   - std::future-based task submission
///
class ThreadPool {
public:
    /// Create a thread pool with the specified number of workers.
    /// Defaults to hardware concurrency.
    explicit ThreadPool(size_t num_threads = 0);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    /// Submit a callable and get a future for the result.
    template <typename F, typename... Args>
    auto submit(F&& func, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>>;

    /// Submit a fire-and-forget task (no return value needed).
    void submit_detached(std::function<void()> task);

    /// Get the number of worker threads.
    size_t worker_count() const { return m_workers.size(); }

    /// Get a worker's deque for stealing (used internally by workers).
    Worker& get_worker(size_t index) { return *m_workers[index]; }

    /// Wait for all submitted tasks to complete.
    void wait_idle();

private:
    size_t select_worker();

    std::vector<std::unique_ptr<Worker>> m_workers;
    std::atomic<size_t> m_next_worker{0};
    std::atomic<bool> m_running{true};

    friend class Worker;
};

// --- Template Implementation ---

template <typename F, typename... Args>
auto ThreadPool::submit(F&& func, Args&&... args)
    -> std::future<std::invoke_result_t<F, Args...>>
{
    using ReturnType = std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<ReturnType()>>(
        std::bind(std::forward<F>(func), std::forward<Args>(args)...)
    );

    std::future<ReturnType> future = task->get_future();

    submit_detached([task = std::move(task)]() {
        (*task)();
    });

    return future;
}

} // namespace wstpool
