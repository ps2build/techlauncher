#pragma once

#include "Core/Types.h"

namespace Storage
{
    enum class DeviceId : u8
    {
        MEMORY_CARD_1,
        MEMORY_CARD_2,
        USB,
        HOST,
        COUNT,
    };

    // The values match `monitor_state` of the IOP monitor.
    enum class DeviceState : u8
    {
        ABSENT,
        PROBING,
        MOUNTING,
        READY,
        SLOW,
        UNRESPONSIVE,
        REMOVED,
        COUNT,
    };

    // True if the device opens and answers. A slow device is readable.
    [[nodiscard]] constexpr bool IsReadable(const DeviceState state)
    {
        return state == DeviceState::READY || state == DeviceState::SLOW;
    }

    // True if the device is present and the monitor works to open it.
    [[nodiscard]] constexpr bool IsStartingUp(const DeviceState state)
    {
        return state == DeviceState::PROBING || state == DeviceState::MOUNTING;
    }

    // True if the IOP monitor watches the device. The device "host:" is not watched. Its files use the C library.
    [[nodiscard]] constexpr bool IsMonitored(const DeviceId id)
    {
        return id != DeviceId::HOST;
    }

    inline constexpr usize DEVICE_COUNT = static_cast<usize>(DeviceId::COUNT);

    struct DeviceInfo
    {
        const char* Label;
        const char* Root;

        // The memory card port, or -1 if the device is not a memory card.
        i8 CardPort;

        // True if the rail lists the device only while it is ready.
        bool IsOptional;
    };

    [[nodiscard]] const DeviceInfo& Describe(DeviceId id);
}
