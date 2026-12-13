#include "Ui/AppsFilter.h"

namespace Ui
{
    namespace
    {
        constexpr i32 SLOT_COUNT = static_cast<i32>(Storage::DEVICE_COUNT) + 1;

        // Slot 0 is `FILTER_ALL`. Slot n is the device with the index n - 1.
        bool IsSlotAvailable(const i32 slot, const u32 readyMask)
        {
            return slot == 0 || (readyMask >> (slot - 1) & 1u) != 0;
        }
    }

    bool IsShownByFilter(const i32 filter, const Storage::DeviceId device)
    {
        return filter == FILTER_ALL || static_cast<i32>(device) == filter;
    }

    i32 ValidFilter(const i32 filter, const u32 readyMask)
    {
        const bool isDevice = filter >= 0 && filter < SLOT_COUNT - 1;

        return isDevice && IsSlotAvailable(filter + 1, readyMask) ? filter : FILTER_ALL;
    }

    i32 StepFilter(const i32 filter, const i32 direction, const u32 readyMask)
    {
        const i32 slot = ValidFilter(filter, readyMask) + 1;

        for (i32 step = 1; step < SLOT_COUNT; step++)
        {
            const i32 candidate = (slot + direction * step % SLOT_COUNT + SLOT_COUNT) % SLOT_COUNT;
            if (IsSlotAvailable(candidate, readyMask)) return candidate - 1;
        }

        return FILTER_ALL;
    }

    i32 FocusAfterFilter(const std::span<const u16> before, const i32 focus, const std::span<const u16> after)
    {
        if (focus < 0 || focus >= static_cast<i32>(before.size())) return 0;

        for (usize i = 0; i < after.size(); i++)
        {
            if (after[i] == before[static_cast<usize>(focus)]) return static_cast<i32>(i);
        }

        return 0;
    }
}
