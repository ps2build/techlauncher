#pragma once

#include "Core/Types.h"
#include "Storage/Settings.h"

namespace Storage
{
    // One bit for each field of `Settings`. Add a bit here and a line in each function of `SettingsMerge.cpp` for a new
    // field.
    enum SettingField : u32
    {
        FIELD_COLOURS = 1u << 0,
        FIELD_MOTION = 1u << 1,
        FIELD_CONFIRM = 1u << 2,
        FIELD_VIDEO = 1u << 3,
        FIELD_ICON_ANIMATION = 1u << 4,
        FIELD_FILES_SORT = 1u << 5,
        FIELD_PICTURE_POSITION = 1u << 6,
    };

    // The fields that have a different value in `after`.
    [[nodiscard]] u32 ChangedFields(const Settings& before, const Settings& after);

    // `current` for each field in `changedFields`, and `loaded` for every other field.
    [[nodiscard]] Settings MergeLoadedSettings(const Settings& current, const Settings& loaded, u32 changedFields);
}
