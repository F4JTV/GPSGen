// Single-producer / single-consumer byte ring buffer between the signal
// generator thread and the libhackrf transfer callback.
#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

class RingBuffer
{
public:
    explicit RingBuffer(size_t capacityPow2)
        : m_buf(capacityPow2), m_mask(capacityPow2 - 1)
    {
    }

    size_t capacity() const { return m_buf.size(); }
    size_t size() const
    {
        return m_head.load(std::memory_order_acquire) - m_tail.load(std::memory_order_acquire);
    }
    size_t freeSpace() const { return capacity() - size(); }

    // Producer: writes all of data or nothing.
    bool write(const void *data, size_t n)
    {
        const size_t head = m_head.load(std::memory_order_relaxed);
        const size_t tail = m_tail.load(std::memory_order_acquire);
        if (capacity() - (head - tail) < n)
            return false;
        const size_t pos = head & m_mask;
        const size_t first = std::min(n, capacity() - pos);
        std::memcpy(&m_buf[pos], data, first);
        std::memcpy(&m_buf[0], static_cast<const uint8_t *>(data) + first, n - first);
        m_head.store(head + n, std::memory_order_release);
        return true;
    }

    // Consumer: reads up to n bytes, returns the number read.
    size_t read(void *out, size_t n)
    {
        const size_t tail = m_tail.load(std::memory_order_relaxed);
        const size_t head = m_head.load(std::memory_order_acquire);
        n = std::min(n, head - tail);
        const size_t pos = tail & m_mask;
        const size_t first = std::min(n, capacity() - pos);
        std::memcpy(out, &m_buf[pos], first);
        std::memcpy(static_cast<uint8_t *>(out) + first, &m_buf[0], n - first);
        m_tail.store(tail + n, std::memory_order_release);
        return n;
    }

private:
    std::vector<uint8_t> m_buf;
    size_t m_mask;
    alignas(64) std::atomic<size_t> m_head{0};
    alignas(64) std::atomic<size_t> m_tail{0};
};
