#include "Storage/Device.h"

namespace Storage
{
    namespace
    {
        constexpr DeviceInfo DEVICES[DEVICE_COUNT] = {
            {"Memory card 1", "mc0:/", 0, false},
            {"Memory card 2", "mc1:/", 1, false},
            {"USB drive", "mass:/", -1, false},
            {"Host", "host:/", -1, true},
        };
    }

    const DeviceInfo& Describe(const DeviceId id)
    {
        return DEVICES[static_cast<usize>(id)];
    }
}
