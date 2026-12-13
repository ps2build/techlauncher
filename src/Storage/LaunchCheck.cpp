#include "Storage/LaunchCheck.h"

#include "Platform/Lock.h"
#include "Storage/AppDiscovery.h"
#include "Storage/Path.h"

namespace Storage
{
    namespace
    {
        // The lock guards all values.
        Platform::Lock lock;
        Path requested;
        LaunchCheckState state = LaunchCheckState::IDLE;
        Launch::ElfCheckResult result = Launch::ElfCheckResult::OK;
    }

    void RequestLaunchCheck(const std::string_view path)
    {
        const Platform::ScopedLock scope(lock);

        requested.Assign(path);
        state = LaunchCheckState::RUNNING;
    }

    LaunchCheckState StateOfLaunchCheck()
    {
        const Platform::ScopedLock scope(lock);

        return state;
    }

    Launch::ElfCheckResult ResultOfLaunchCheck()
    {
        const Platform::ScopedLock scope(lock);

        return result;
    }

    bool IsLaunchCheckPending()
    {
        const Platform::ScopedLock scope(lock);

        return state != LaunchCheckState::IDLE;
    }

    void ClearLaunchCheck()
    {
        const Platform::ScopedLock scope(lock);

        state = LaunchCheckState::IDLE;
    }

    void ServiceLaunchCheck()
    {
        Path path;
        {
            const Platform::ScopedLock scope(lock);

            if (state != LaunchCheckState::RUNNING) return;

            path = requested;
        }

        const Launch::ElfCheckResult checked = Launch::CheckElf(path.CStr());
        NoteLaunchCheck(path.View(), checked);

        const Platform::ScopedLock scope(lock);

        // A newer request replaced the path while the check ran. The worker does that request in the next tick.
        if (requested.View() != path.View()) return;

        result = checked;
        state = LaunchCheckState::DONE;
    }
}
