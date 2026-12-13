#pragma once

#include "Core/Types.h"

namespace Core
{
    // A fixed set of slots. A slot is free or has an owner. The owner value 0 is not valid. When no slot is free, the
    // slot that was used the longest time ago gives way. The pool uses only its first `usable` slots. `Grow` adds one.
    template <usize COUNT>
    class SlotPool
    {
    public:
        static constexpr i32 NONE = -1;

        explicit SlotPool(const usize usable = COUNT) : _usable(usable < COUNT ? usable : COUNT) {}

        [[nodiscard]] usize Usable() const { return _usable; }

        [[nodiscard]] bool CanGrow() const { return _usable < COUNT; }

        void Grow()
        {
            if (_usable < COUNT) _usable++;
        }

        [[nodiscard]] bool HasFree() const
        {
            for (usize i = 0; i < _usable; i++)
            {
                if (_owners[i] == 0) return true;
            }

            return false;
        }

        [[nodiscard]] i32 Find(const u32 owner) const
        {
            for (usize i = 0; i < _usable; i++)
            {
                if (_owners[i] == owner) return static_cast<i32>(i);
            }

            return NONE;
        }

        [[nodiscard]] u32 OwnerOf(const i32 slot) const { return _owners[slot]; }

        void Touch(const i32 slot, const u32 now) { _lastUse[slot] = now; }

        void Release(const i32 slot) { _owners[slot] = 0; }

        // Gives a slot to `owner` and sets its use time to `now`. A free slot comes first. Then the slot with the oldest
        // use time for which `isLocked(owner)` is false. `evicted` receives the owner that lost the slot, or 0. Returns
        // `NONE` if every slot is locked. The caller must make sure that `owner` has no slot.
        template <typename Locked>
        [[nodiscard]] i32 Acquire(const u32 owner, const u32 now, Locked isLocked, u32& evicted)
        {
            evicted = 0;

            i32 victim = NONE;
            for (usize i = 0; i < _usable; i++)
            {
                if (_owners[i] == 0)
                {
                    victim = static_cast<i32>(i);
                    break;
                }

                if (isLocked(_owners[i])) continue;

                const bool isOlder = victim == NONE || now - _lastUse[i] > now - _lastUse[victim];
                if (isOlder) victim = static_cast<i32>(i);
            }

            if (victim == NONE) return NONE;

            evicted = _owners[victim];
            _owners[victim] = owner;
            _lastUse[victim] = now;
            return victim;
        }

    private:
        usize _usable;
        u32 _owners[COUNT] = {};
        u32 _lastUse[COUNT] = {};
    };
}
