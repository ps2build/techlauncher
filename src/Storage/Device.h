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
        DISC,
        MMCE_1,
        MMCE_2,
        COUNT,
    };

    enum class DeviceKind : u8
    {
        MEMORY_CARD,
        USB_DRIVE,
        HOST,
        DISC,
        MMCE,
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

    // True if the device opened. An unresponsive device is still mounted: it can answer again.
    [[nodiscard]] constexpr bool IsMounted(const DeviceState state)
    {
        return IsReadable(state) || state == DeviceState::UNRESPONSIVE;
    }

    // True if the device is present and the monitor works to open it.
    [[nodiscard]] constexpr bool IsStartingUp(const DeviceState state)
    {
        return state == DeviceState::PROBING || state == DeviceState::MOUNTING;
    }

    inline constexpr usize DEVICE_COUNT = static_cast<usize>(DeviceId::COUNT);

    struct DeviceInfo
    {
        const char* Label;
        const char* Root;
        DeviceKind Kind;

        // The memory card port, or -1 if the device is not a memory card.
        i8 CardPort;

        // The slot of the device in the table of the IOP monitor, or -1 if the monitor does not watch the device.
        i8 MonitorSlot;

        // True if the rail lists the device only while it is ready.
        bool IsOptional;
        bool IsWritable;
    };

    [[nodiscard]] const DeviceInfo& Describe(DeviceId id);

    // True if the IOP monitor watches the device. The device "host:" is not watched. Its files use the C library.
    [[nodiscard]] bool IsMonitored(DeviceId id);

    // True if app discovery walks the device. A disc is one app: the disc itself.
    [[nodiscard]] bool HasAppFiles(DeviceId id);
}
