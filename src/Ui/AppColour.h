#pragma once

#include "Gs/DrawList.h"
#include "Storage/Path.h"

namespace Ui
{
    // The colour of the cube of the program at `file`. The device root is not part of the choice, thus a program keeps
    // its colour if it is on another device.
    [[nodiscard]] Gs::Color AppColourOf(const Storage::Path& file);
}
