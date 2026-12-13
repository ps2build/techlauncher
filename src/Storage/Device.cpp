#include "Storage/Device.h"

namespace Storage
{
    namespace
    {
        constexpr DeviceInfo DEVICES[DEVICE_COUNT] = {
            {"Memory card 1", "mc0:/", DeviceKind::MEMORY_CARD, 0, 0, false, true},
            {"Memory card 2", "mc1:/", DeviceKind::MEMORY_CARD, 1, 1, false, true},
            {"USB drive", "mass:/", DeviceKind::USB_DRIVE, -1, 2, false, true},
            {"Host", "host:/", DeviceKind::HOST, -1, -1, true, true},
            {"Disc", "cdfs:/", DeviceKind::DISC, -1, 5, true, false},
            {"MMCE 1", "mmce0:/", DeviceKind::MMCE, -1, 3, true, true},
            {"MMCE 2", "mmce1:/", DeviceKind::MMCE, -1, 4, true, true},
        };
    }

    const DeviceInfo& Describe(const DeviceId id)
    {
        return DEVICES[static_cast<usize>(id)];
    }

    bool IsMonitored(const DeviceId id)
    {
        return Describe(id).MonitorSlot >= 0;
    }

    bool HasAppFiles(const DeviceId id)
    {
        return Describe(id).Kind != DeviceKind::DISC;
    }
}
