// SPDX-License-Identifier: MIT
#pragma once
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace enl {

// Bounded MPMC ring buffer. try_push drops when full (receive path behaviour),
// push blocks (backpressure). close() wakes everyone; pop drains then returns empty.
template <typename T> class BoundedQueue {
public:
    explicit BoundedQueue(std::size_t capacity) : slots_(capacity)
    {
        if (capacity == 0)
            throw std::invalid_argument("capacity must be > 0");
    }

    bool try_push(T v)
    {
        std::unique_lock lk(m_);
        if (closed_ || size_ == slots_.size()) {
            ++dropped_;
            return false;
        }
        put(std::move(v));
        lk.unlock();
        not_empty_.notify_one();
        return true;
    }

    bool push(T v)
    {
        std::unique_lock lk(m_);
        not_full_.wait(lk, [&] { return closed_ || size_ < slots_.size(); });
        if (closed_)
            return false;
        put(std::move(v));
        lk.unlock();
        not_empty_.notify_one();
        return true;
    }

    std::optional<T> pop()
    {
        std::unique_lock lk(m_);
        not_empty_.wait(lk, [&] { return closed_ || size_ > 0; });
        if (size_ == 0)
            return std::nullopt;
        std::optional<T> v = std::move(slots_[head_]);
        slots_[head_].reset();
        head_ = (head_ + 1) % slots_.size();
        --size_;
        lk.unlock();
        not_full_.notify_one();
        return v;
    }

    void close()
    {
        {
            std::lock_guard lk(m_);
            closed_ = true;
        }
        not_empty_.notify_all();
        not_full_.notify_all();
    }

    std::size_t size() const
    {
        std::lock_guard lk(m_);
        return size_;
    }
    std::uint64_t dropped() const
    {
        std::lock_guard lk(m_);
        return dropped_;
    }

private:
    void put(T v) // caller holds m_
    {
        slots_[(head_ + size_) % slots_.size()] = std::move(v);
        ++size_;
    }

    mutable std::mutex m_;
    std::condition_variable not_empty_, not_full_;
    std::vector<std::optional<T>> slots_;
    std::size_t head_ = 0, size_ = 0;
    std::uint64_t dropped_ = 0;
    bool closed_ = false;
};

} // namespace enl
