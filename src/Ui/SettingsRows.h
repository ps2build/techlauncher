#pragma once

#include "Core/Types.h"
#include "Storage/Settings.h"

#include <span>
#include <string_view>

// The settings that the launcher applies, in the groups of the Settings screen.
namespace Ui
{
    enum class SettingId : u8
    {
        PICTURE_POSITION,
        MOTION,
        ICON_ANIMATION,
        COLOUR_SET,
        CONFIRM_BUTTON,
        VIDEO_MODE,
        ROM_VERSION,
        REGION,
        CONSOLE_TYPE,
        BUILD_DATE,
        ROM_STRING,
        POWER_OFF,
    };

    // A row shows its value as text, as one swatch for each colour set, or as the x and y numbers of the picture
    // position. An `INFO` row shows text that the user cannot change. An `ACTION` row has no value.
    enum class ValueKind : u8
    {
        TEXT,
        SWATCHES,
        POSITION,
        INFO,
        ACTION,
    };

    struct SettingRow
    {
        std::string_view Label;
        SettingId Id;
        ValueKind Kind;
    };

    struct SettingGroup
    {
        std::string_view Name;
        std::span<const SettingRow> Rows;
    };

    [[nodiscard]] std::span<const SettingGroup> SettingGroups();

    // `direction` is -1 for the previous value and 1 for the next value. The last value is followed by the first. The
    // picture position row is not stepped here, because its value depends on the mode on screen.
    [[nodiscard]] Storage::Settings Stepped(const Storage::Settings& settings, SettingId id, i32 direction);

    // The default value of the row.
    [[nodiscard]] Storage::Settings Reset(const Storage::Settings& settings, SettingId id);

    // The value of a `TEXT` row.
    [[nodiscard]] std::string_view ValueTextOf(const Storage::Settings& settings, SettingId id);

    // The value of an `INFO` row. It is empty while the console information is not read.
    [[nodiscard]] std::string_view InfoTextOf(SettingId id);

    // The index of the chosen swatch of a `SWATCHES` row.
    [[nodiscard]] i32 ChosenSwatchOf(const Storage::Settings& settings, SettingId id);
}
