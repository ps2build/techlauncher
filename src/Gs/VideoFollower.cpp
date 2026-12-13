#include "Gs/VideoFollower.h"

#include "Core/Log.h"
#include "Gs/Display.h"
#include "Gs/VideoRequest.h"
#include "Motion/Clock.h"
#include "Storage/Settings.h"

namespace Gs
{
    VideoFollower::VideoFollower(const bool isOverridden)
        : _seen(Storage::CurrentSettings().Video), _isOverridden(isOverridden)
    {
    }

    VideoUpdate VideoFollower::Update(DrawList& list, const Platform::PadState& pad, const ConsoleRegion region,
                                      const bool isTrialOpen)
    {
        VideoUpdate update;
        VideoModeId id = DEFAULT_VIDEO_MODE;

        if (_selector.Update(pad, region, id))
        {
            Core::Log("Launcher: Video mode %s from the held button", ModeOf(id).Name.data());
            _isOverridden = true;
            update.UsedButtons = true;
            update.Switched = Switch(list, id);
        }

        if (TakeVideoRequest(id) && Switch(list, id)) update.Switched = true;
        if (!isTrialOpen && FollowSetting(list)) update.Switched = true;

        return update;
    }

    bool VideoFollower::Switch(DrawList& list, const VideoModeId id)
    {
        if (id == ActiveModeId()) return false;

        SwitchDisplay(list, id);
        Motion::SetFieldRate(ModeOf(id).FieldsPerSecond);
        Core::Log("Launcher: Video mode %s", ModeOf(id).Name.data());
        return true;
    }

    bool VideoFollower::FollowSetting(DrawList& list)
    {
        if (!_isFileRead && Storage::AreSettingsLoaded())
        {
            _isFileRead = true;
            if (_isOverridden) _seen = Storage::CurrentSettings().Video;
        }

        const VideoModeId wanted = Storage::CurrentSettings().Video;
        if (wanted == _seen) return false;

        _seen = wanted;
        return Switch(list, wanted);
    }
}
