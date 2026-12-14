#include "Storage/LaunchCheck.h"

#include "Platform/Lock.h"
#include "Storage/AppDiscovery.h"
#include "Storage/Device.h"
#include "Storage/Path.h"
#include "Storage/TextFile.h"
#include "Storage/TransferRules.h"

namespace Storage
{
    namespace
    {
        // The lock guards all values.
        Platform::Lock lock;
        Path requested;
        LaunchCheckState state = LaunchCheckState::IDLE;
        Launch::ElfCheckResult result = Launch::ElfCheckResult::OK;
        Launch::DiscBoot discBoot;

        constexpr usize MAX_SYSTEM_CNF_BYTES = 1024;

        Launch::DiscBoot ReadDiscBoot()
        {
            const Path file = JoinPath(Describe(DeviceId::DISC).Root, "SYSTEM.CNF");

            char text[MAX_SYSTEM_CNF_BYTES + 1];
            usize size = 0;
            i32 error = 0;
            if (ReadTextFile(file.CStr(), text, MAX_SYSTEM_CNF_BYTES, size, error) != ReadResult::OK) return {};

            return Launch::ParseSystemCnf(std::string_view(text, size));
        }
    }

    bool IsDiscLaunch(const std::string_view path)
    {
        return IsSamePath(path, Describe(DeviceId::DISC).Root);
    }

    Launch::DiscBoot CheckedDiscBoot()
    {
        const Platform::ScopedLock scope(lock);

        return discBoot;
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

        const bool isDisc = IsDiscLaunch(path.View());
        const Launch::DiscBoot boot = isDisc ? ReadDiscBoot() : Launch::DiscBoot();
        const bool hasDiscProgram = boot.Kind != Launch::DiscBootKind::NONE;

        Launch::ElfCheckResult checked = Launch::ElfCheckResult::OK;
        if (isDisc && !hasDiscProgram) checked = Launch::ElfCheckResult::NO_DISC_PROGRAM;
        if (!isDisc) checked = Launch::CheckElf(path.CStr());
        if (!isDisc) NoteLaunchCheck(path.View(), checked);

        const Platform::ScopedLock scope(lock);

        // A newer request replaced the path while the check ran. The worker does that request in the next tick.
        if (requested.View() != path.View()) return;

        if (isDisc) discBoot = boot;
        result = checked;
        state = LaunchCheckState::DONE;
    }
}
