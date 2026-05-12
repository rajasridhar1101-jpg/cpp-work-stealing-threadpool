#include "threadpool/task_queue.hpp"
#include <cassert>
#include <thread>

namespace wstpool {

WorkStealingDeque::WorkStealingDeque(size_t capacity) {
    m_buffer.store(new CircularBuffer(capacity), std::memory_order_relaxed);
}

WorkStealingDeque::~WorkStealingDeque() {
    delete m_buffer.load(std::memory_order_relaxed);
    for (auto* buf : m_garbage) {
        delete buf;
    }
}

void WorkStealingDeque::push(Task task) {
    int64_t bottom = m_bottom.load(std::memory_order_relaxed);
    int64_t top = m_top.load(std::memory_order_acquire);
    CircularBuffer* buf = m_buffer.load(std::memory_order_relaxed);

    // Grow if full
    if (bottom - top >= static_cast<int64_t>(buf->capacity)) {
        CircularBuffer* new_buf = buf->grow(bottom, top);
        m_garbage.push_back(buf);
        m_buffer.store(new_buf, std::memory_order_relaxed);
        buf = new_buf;
    }

    buf->at(bottom) = std::move(task);
    std::atomic_thread_fence(std::memory_order_release);
    m_bottom.store(bottom + 1, std::memory_order_relaxed);
}

std::optional<WorkStealingDeque::Task> WorkStealingDeque::pop() {
    int64_t bottom = m_bottom.load(std::memory_order_relaxed) - 1;
    m_bottom.store(bottom, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_seq_cst);

    int64_t top = m_top.load(std::memory_order_relaxed);

    if (top <= bottom) {
        // Non-empty
        CircularBuffer* buf = m_buffer.load(std::memory_order_relaxed);
        Task task = std::move(buf->at(bottom));

        if (top == bottom) {
            // Last element — race with stealers
            if (!m_top.compare_exchange_strong(top, top + 1,
                    std::memory_order_seq_cst, std::memory_order_relaxed)) {
                // Lost the race
                m_bottom.store(top + 1, std::memory_order_relaxed);
                return std::nullopt;
            }
            m_bottom.store(top + 1, std::memory_order_relaxed);
        }
        return task;
    }

    // Empty deque
    m_bottom.store(top, std::memory_order_relaxed);
    return std::nullopt;
}

std::optional<WorkStealingDeque::Task> WorkStealingDeque::steal() {
    int64_t top = m_top.load(std::memory_order_acquire);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    int64_t bottom = m_bottom.load(std::memory_order_acquire);

    if (top >= bottom) {
        return std::nullopt;
    }

    CircularBuffer* buf = m_buffer.load(std::memory_order_consume);
    Task task = buf->at(top);

    if (!m_top.compare_exchange_strong(top, top + 1,
            std::memory_order_seq_cst, std::memory_order_relaxed)) {
        // Another thread stole this task
        return std::nullopt;
    }

    return task;
}

size_t WorkStealingDeque::size() const {
    int64_t bottom = m_bottom.load(std::memory_order_relaxed);
    int64_t top = m_top.load(std::memory_order_relaxed);
    return static_cast<size_t>(std::max(bottom - top, int64_t(0)));
}

bool WorkStealingDeque::empty() const {
    return size() == 0;
}

} // namespace wstpool
