#pragma once

#include "Core/Types.h"

#include <atomic>

namespace Core
{
    // A queue for one producer thread and one consumer thread. Neither side takes a lock. `Capacity` must be a power of
    // two. The ring holds `Capacity` - 1 items.
    template <typename T, usize Capacity>
    class SpscRing
    {
        static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

    public:
        // The producer calls this function. Returns false if the ring is full.
        [[nodiscard]] bool Push(const T& item)
        {
            const u32 head = _head.load(std::memory_order_relaxed);
            const u32 next = (head + 1) & MASK;
            if (next == _tail.load(std::memory_order_acquire)) return false;

            _items[head] = item;
            _head.store(next, std::memory_order_release);
            return true;
        }

        // The consumer calls this function. Returns false if the ring is empty.
        [[nodiscard]] bool Pop(T& item)
        {
            const u32 tail = _tail.load(std::memory_order_relaxed);
            if (tail == _head.load(std::memory_order_acquire)) return false;

            item = _items[tail];
            _tail.store((tail + 1) & MASK, std::memory_order_release);
            return true;
        }

        [[nodiscard]] bool IsEmpty() const
        {
            return _tail.load(std::memory_order_acquire) == _head.load(std::memory_order_acquire);
        }

    private:
        static constexpr u32 MASK = static_cast<u32>(Capacity - 1);

        T _items[Capacity] = {};
        std::atomic<u32> _head{0};
        std::atomic<u32> _tail{0};
    };
}
