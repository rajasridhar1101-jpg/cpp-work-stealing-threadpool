#pragma once

#include <atomic>
#include <vector>
#include <functional>
#include <optional>

namespace wstpool {

/// Chase-Lev work-stealing deque.
/// Only the owning thread can push/pop from the bottom.
/// Other threads can steal from the top.
/// Lock-free and cache-friendly.
class WorkStealingDeque {
public:
    using Task = std::function<void()>;

    explicit WorkStealingDeque(size_t capacity = 4096);
    ~WorkStealingDeque();

    WorkStealingDeque(const WorkStealingDeque&) = delete;
    WorkStealingDeque& operator=(const WorkStealingDeque&) = delete;

    /// Push a task to the bottom (only owner thread).
    void push(Task task);

    /// Pop a task from the bottom (only owner thread).
    std::optional<Task> pop();

    /// Steal a task from the top (any thread).
    std::optional<Task> steal();

    /// Get approximate size.
    size_t size() const;

    /// Check if empty.
    bool empty() const;

private:
    struct CircularBuffer {
        std::vector<Task> buffer;
        size_t capacity;

        explicit CircularBuffer(size_t cap) : buffer(cap), capacity(cap) {}

        Task& at(size_t index) {
            return buffer[index % capacity];
        }

        CircularBuffer* grow(size_t bottom, size_t top) {
            auto* new_buf = new CircularBuffer(capacity * 2);
            for (size_t i = top; i < bottom; ++i) {
                new_buf->at(i) = std::move(at(i));
            }
            return new_buf;
        }
    };

    alignas(64) std::atomic<int64_t> m_bottom{0};
    alignas(64) std::atomic<int64_t> m_top{0};
    std::atomic<CircularBuffer*> m_buffer{nullptr};

    // Keep old buffers alive to prevent use-after-free during steals
    std::vector<CircularBuffer*> m_garbage;
};

} // namespace wstpool
