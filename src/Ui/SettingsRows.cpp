#include "Ui/SettingsRows.h"

#include "Storage/ConsoleInfo.h"
#include "Ui/ButtonMap.h"

namespace Ui
{
    namespace
    {
        constexpr SettingRow DISPLAY_ROWS[] = {
            {"Picture position", SettingId::PICTURE_POSITION, ValueKind::TEXT},
            {"Motion", SettingId::MOTION, ValueKind::TEXT},
            {"Icon animation", SettingId::ICON_ANIMATION, ValueKind::TEXT},
            {"Colour set", SettingId::COLOUR_SET, ValueKind::SWATCHES},
            {"Confirm button", SettingId::CONFIRM_BUTTON, ValueKind::TEXT},
            {"Video mode", SettingId::VIDEO_MODE, ValueKind::TEXT},
        };

        constexpr SettingRow CONSOLE_ROWS[] = {
            {"ROM version", SettingId::ROM_VERSION, ValueKind::INFO},
            {"Region", SettingId::REGION, ValueKind::INFO},
            {"Type", SettingId::CONSOLE_TYPE, ValueKind::INFO},
            {"Build date", SettingId::BUILD_DATE, ValueKind::INFO},
            {"ROM string", SettingId::ROM_STRING, ValueKind::INFO},
        };

        constexpr SettingRow POWER_ROWS[] = {
            {"Power off", SettingId::POWER_OFF, ValueKind::ACTION},
        };

        constexpr SettingGroup GROUPS[] = {
            {"Display", DISPLAY_ROWS},
            {"About this console", CONSOLE_ROWS},
            {"Power", POWER_ROWS},
        };

        constexpr std::string_view MOTION_TEXTS[] = {"Full", "Reduced"};
        constexpr std::string_view ICON_ANIMATION_TEXTS[] = {"On", "Off"};

        constexpr i32 MOTION_COUNT = static_cast<i32>(Storage::MotionMode::COUNT);
        constexpr i32 ICON_ANIMATION_COUNT = static_cast<i32>(Storage::IconAnimationMode::COUNT);
        constexpr i32 COLOUR_COUNT = static_cast<i32>(Storage::ColourSet::COUNT);
        constexpr i32 CONFIRM_COUNT = static_cast<i32>(Storage::ConfirmMode::COUNT);
        constexpr i32 VIDEO_COUNT = static_cast<i32>(Gs::VideoModeId::COUNT);

        i32 Wrap(const i32 value, const i32 count)
        {
            return (value + count) % count;
        }
    }

    std::span<const SettingGroup> SettingGroups()
    {
        return GROUPS;
    }

    Storage::Settings Stepped(const Storage::Settings& settings, const SettingId id, const i32 direction,
                              const Storage::PositionAxis axis)
    {
        Storage::Settings result = settings;

        if (id == SettingId::PICTURE_POSITION)
        {
            result.Position = Storage::SteppedPosition(settings.Position, axis, direction);
        }

        if (id == SettingId::MOTION)
        {
            result.Motion = static_cast<Storage::MotionMode>(
                Wrap(static_cast<i32>(settings.Motion) + direction, MOTION_COUNT));
        }

        if (id == SettingId::ICON_ANIMATION)
        {
            result.IconAnimation = static_cast<Storage::IconAnimationMode>(
                Wrap(static_cast<i32>(settings.IconAnimation) + direction, ICON_ANIMATION_COUNT));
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

        if (id == SettingId::VIDEO_MODE)
        {
            result.Video = static_cast<Gs::VideoModeId>(Wrap(static_cast<i32>(settings.Video) + direction, VIDEO_COUNT));
        }

        return result;
    }

    Storage::Settings Reset(const Storage::Settings& settings, const SettingId id)
    {
        const Storage::Settings defaults;
        Storage::Settings result = settings;

        if (id == SettingId::PICTURE_POSITION) result.Position = defaults.Position;
        if (id == SettingId::MOTION) result.Motion = defaults.Motion;
        if (id == SettingId::ICON_ANIMATION) result.IconAnimation = defaults.IconAnimation;
        if (id == SettingId::COLOUR_SET) result.Colours = defaults.Colours;
        if (id == SettingId::CONFIRM_BUTTON) result.Confirm = defaults.Confirm;
        if (id == SettingId::VIDEO_MODE) result.Video = defaults.Video;

        return result;
    }

    std::string_view ValueTextOf(const Storage::Settings& settings, const SettingId id)
    {
        static Core::FixedString<24> position;

        if (id == SettingId::PICTURE_POSITION)
        {
            position = Storage::PositionText(settings.Position);
            return position.View();
        }

        if (id == SettingId::MOTION) return MOTION_TEXTS[static_cast<usize>(settings.Motion)];
        if (id == SettingId::ICON_ANIMATION) return ICON_ANIMATION_TEXTS[static_cast<usize>(settings.IconAnimation)];
        if (id == SettingId::VIDEO_MODE) return Gs::ModeOf(settings.Video).Name;
        if (id == SettingId::CONFIRM_BUTTON) return ButtonName(ConfirmButtonOf(Storage::PublishedRomRegion(), settings.Confirm));

        return {};
    }

    std::string_view InfoTextOf(const SettingId id)
    {
        const Storage::ConsoleInfo& info = Storage::CurrentConsoleInfo();

        if (info.State != Storage::ConsoleInfoState::READY)
        {
            if (id != SettingId::ROM_VERSION) return {};

            return info.State == Storage::ConsoleInfoState::PENDING ? "Reading" : "Not readable";
        }

        if (id == SettingId::ROM_VERSION) return info.Version.View();
        if (id == SettingId::REGION) return info.Region;
        if (id == SettingId::CONSOLE_TYPE) return info.Kind;
        if (id == SettingId::BUILD_DATE) return info.Date.View();

        return id == SettingId::ROM_STRING ? info.Raw.View() : std::string_view();
    }

    i32 ChosenSwatchOf(const Storage::Settings& settings, const SettingId id)
    {
        return id == SettingId::COLOUR_SET ? static_cast<i32>(settings.Colours) : -1;
    }
}
