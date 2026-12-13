#pragma once

#include "Core/Types.h"
#include "Gs/VideoMode.h"
#include "Storage/SortMode.h"

namespace Storage
{
    enum class ColourSet : u8
    {
        STEEL,
        ICE,
        GUNMETAL,
        COBALT,
        COUNT,
    };

    enum class MotionMode : u8
    {
        FULL,
        REDUCED,
        COUNT,
    };

    // REGION: Circle confirms on a Japanese console and Cross confirms on every other console. SWAPPED: the other
    // button confirms.
    enum class ConfirmMode : u8
    {
        REGION,
        SWAPPED,
        COUNT,
    };

    // ON: the icons of the app folders play their animation and turn on Home and Apps. OFF: they rest in one pose.
    enum class IconAnimationMode : u8
    {
        ON,
        OFF,
        COUNT,
    };

    // The largest step count of the picture position on each axis, in both directions.
    inline constexpr i32 PICTURE_POSITION_LIMIT = Gs::PICTURE_STEPS_LIMIT;

    // The move of the picture on the screen. One step is one output pixel across and one visible line down.
    struct PicturePosition
    {
        i32 X = 0;
        i32 Y = 0;

        [[nodiscard]] bool operator==(const PicturePosition&) const = default;
    };

    // The value 0 of each field is the default. `Video` is the stored mode. The mode on screen can differ for one run,
    // see `Gs::ActiveModeId`.
    struct Settings
    {
        ColourSet Colours = ColourSet::STEEL;
        MotionMode Motion = MotionMode::FULL;
        ConfirmMode Confirm = ConfirmMode::REGION;
        Gs::VideoModeId Video = Gs::DEFAULT_VIDEO_MODE;
        IconAnimationMode IconAnimation = IconAnimationMode::ON;
        SortMode FilesSort = SortMode::NAME;
        PicturePosition Position;

        [[nodiscard]] bool operator==(const Settings&) const = default;
    };

    // The frame thread calls these functions.

    // The settings in use. They are the defaults until the config file is read.
    [[nodiscard]] const Settings& CurrentSettings();

    // Uses `settings` and sends them to the worker for the config file. The settings of the file do not replace a field
    // that this call changed.
    void ChangeSettings(const Settings& settings);

    // Call this function one time for each frame. It takes each field of the settings that the worker read, except the
    // fields that the user changed.
    void UpdateSettings();

    // True after `UpdateSettings` took the settings of the config file.
    [[nodiscard]] bool AreSettingsLoaded();

    // The worker thread calls these functions.

    // Gives the frame thread the settings of the file.
    void PublishLoadedSettings(const Settings& settings);

    // Returns true if the frame thread sent settings. `version` is the number of the settings that were taken.
    [[nodiscard]] bool TakeRequestedSettings(Settings& settings, u32& version);

    // True if the frame thread sent settings that `MarkSettingsWritten` did not mark.
    [[nodiscard]] bool AreSettingsPending();

    void MarkSettingsWritten(u32 version);
}
