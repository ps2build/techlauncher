#pragma once

#include "Gs/VideoSelect.h"
#include "Platform/Pad.h"

namespace Gs
{
    class DrawList;

    struct VideoUpdate
    {
        // The output changed to another mode. Both frame buffers are black then.
        bool Switched = false;

        // The held buttons chose a mode in this frame. The user interface must not see them.
        bool UsedButtons = false;
    };

    // Puts the video mode on screen. The mode comes from, in this order: the buttons that are held at the start, a
    // request (`RequestVideoMode`), and the stored setting. A mode that the launch argument or the held buttons chose
    // stays until the user changes it: the stored mode does not replace it.
    class VideoFollower
    {
      public:
        explicit VideoFollower(bool isOverridden);

        // Call it one time for each frame. The stored setting does not change the mode while `isTrialOpen` is true.
        [[nodiscard]] VideoUpdate Update(DrawList& list, const Platform::PadState& pad, ConsoleRegion region,
                                         bool isTrialOpen);

      private:
        bool Switch(DrawList& list, VideoModeId id);
        bool FollowSetting(DrawList& list);

        HeldModeSelector _selector;
        VideoModeId _seen;
        bool _isOverridden;
        bool _isFileRead = false;
    };
}
