#include "Ui/SettingsRows.h"

#include "Ui/ButtonMap.h"

namespace Ui
{
    namespace
    {
        constexpr SettingRow DISPLAY_ROWS[] = {
            {"Motion", SettingId::MOTION, ValueKind::TEXT},
            {"Colour set", SettingId::COLOUR_SET, ValueKind::SWATCHES},
            {"Confirm button", SettingId::CONFIRM_BUTTON, ValueKind::TEXT},
        };

        constexpr SettingGroup GROUPS[] = {
            {"Display", DISPLAY_ROWS},
        };

        constexpr std::string_view MOTION_TEXTS[] = {"Full", "Reduced"};

        constexpr i32 MOTION_COUNT = static_cast<i32>(Storage::MotionMode::COUNT);
        constexpr i32 COLOUR_COUNT = static_cast<i32>(Storage::ColourSet::COUNT);
        constexpr i32 CONFIRM_COUNT = static_cast<i32>(Storage::ConfirmMode::COUNT);

        i32 Wrap(const i32 value, const i32 count)
        {
            return (value + count) % count;
        }
    }

    std::span<const SettingGroup> SettingGroups()
    {
        return GROUPS;
    }

    Storage::Settings Stepped(const Storage::Settings& settings, const SettingId id, const i32 direction)
    {
        Storage::Settings result = settings;

        if (id == SettingId::MOTION)
        {
            result.Motion = static_cast<Storage::MotionMode>(
                Wrap(static_cast<i32>(settings.Motion) + direction, MOTION_COUNT));
        }

        if (id == SettingId::COLOUR_SET)
        {
            result.Colours = static_cast<Storage::ColourSet>(
                Wrap(static_cast<i32>(settings.Colours) + direction, COLOUR_COUNT));
        }

        if (id == SettingId::CONFIRM_BUTTON)
        {
            result.Confirm = static_cast<Storage::ConfirmMode>(
                Wrap(static_cast<i32>(settings.Confirm) + direction, CONFIRM_COUNT));
        }

        return result;
    }

    Storage::Settings Reset(const Storage::Settings& settings, const SettingId id)
    {
        const Storage::Settings defaults;
        Storage::Settings result = settings;

        if (id == SettingId::MOTION) result.Motion = defaults.Motion;
        if (id == SettingId::COLOUR_SET) result.Colours = defaults.Colours;
        if (id == SettingId::CONFIRM_BUTTON) result.Confirm = defaults.Confirm;

        return result;
    }

    std::string_view ValueTextOf(const Storage::Settings& settings, const SettingId id)
    {
        if (id == SettingId::MOTION) return MOTION_TEXTS[static_cast<usize>(settings.Motion)];
        if (id == SettingId::CONFIRM_BUTTON) return ButtonName(ConfirmButtonOf(Storage::PublishedRomRegion(), settings.Confirm));

        return {};
    }

    i32 ChosenSwatchOf(const Storage::Settings& settings, const SettingId id)
    {
        return id == SettingId::COLOUR_SET ? static_cast<i32>(settings.Colours) : -1;
    }
}
