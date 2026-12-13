#pragma once

#include "Core/Types.h"
#include "Storage/Device.h"

#include <span>

namespace Ui
{
    // The filter that shows the apps of all devices. Any other filter is the index of a device.
    inline constexpr i32 FILTER_ALL = -1;

    [[nodiscard]] bool IsShownByFilter(i32 filter, Storage::DeviceId device);

    // `readyMask` has one bit for each device that is ready. The bit number is the index of the device.
    // Returns `filter` if it is `FILTER_ALL` or a device that is ready. If not, returns `FILTER_ALL`.
    [[nodiscard]] i32 ValidFilter(i32 filter, u32 readyMask);

    // `direction` is -1 for the previous filter and 1 for the next filter. The filters are `FILTER_ALL` and the
    // devices that are ready. The last filter is followed by the first.
    [[nodiscard]] i32 StepFilter(i32 filter, i32 direction, u32 readyMask);

    // `before` and `after` are the catalogue indices that the grid shows before and after a change of the filter.
    // Returns the position in `after` of the app that has the position `focus` in `before`. Returns 0 if that app is
    // not in `after`.
    [[nodiscard]] i32 FocusAfterFilter(std::span<const u16> before, i32 focus, std::span<const u16> after);
}
