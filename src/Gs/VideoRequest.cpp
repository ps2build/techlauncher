#include "Gs/VideoRequest.h"

#include "Gs/Display.h"

namespace Gs
{
    namespace
    {
        VideoModeId requested = DEFAULT_VIDEO_MODE;
        bool hasRequest = false;
    }

    VideoModeId ActiveModeId()
    {
        return static_cast<VideoModeId>(&ActiveMode() - VIDEO_MODES);
    }

    void RequestVideoMode(const VideoModeId id)
    {
        requested = id;
        hasRequest = true;
    }

    bool TakeVideoRequest(VideoModeId& id)
    {
        if (!hasRequest) return false;

        hasRequest = false;
        id = requested;
        return true;
    }
}
