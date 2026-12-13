#pragma once

#include "Ui/Shell.h"

namespace Ui
{
    // The number of rows: one row for each device that the rail lists.
    [[nodiscard]] i32 DeviceRailRowCount();

    // The device of rail row `row`. Returns false if the row does not exist. A device that the rail does not list has
    // no row.
    [[nodiscard]] bool DeviceOfRailRow(i32 row, Storage::DeviceId& device);

    // The rail row of `device`. The result is -1 if the rail does not list the device.
    [[nodiscard]] i32 RailRowOfDevice(Storage::DeviceId device);

    // `current` is the row that is open. `hasFocus` shows if the rail is the pane that the controller moves in.
    void DrawDeviceRail(Gs::DrawList& list, i32 current, bool hasFocus, const FocusGlide& pane, const Fonts& fonts);

    // The place of the row `row` of the rail. The pane of the focus glides between these places.
    [[nodiscard]] Gs::Rect RailRowRect(i32 row);
}
