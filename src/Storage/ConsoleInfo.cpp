#include "Storage/ConsoleInfo.h"

#include "Core/Log.h"
#include "Platform/Lock.h"
#include "Platform/Power.h"
#include "Storage/Config.h"
#include "Storage/FileOps.h"
#include "Storage/TextFile.h"

namespace Storage
{
    namespace
    {
        constexpr usize ROMVER_CAPACITY = 31;

        // The lock guards `published`. The frame thread owns `current`.
        Platform::Lock lock;
        ConsoleInfo published;
        volatile u32 publishedVersion = 0;

        ConsoleInfo current;
        u32 currentVersion = 0;

        // The worker thread reads and writes `isRead`. The frame thread writes `isPowerOffRequested` and the worker
        // clears it. The threads share one core, and a flag is one byte.
        bool isRead = false;
        volatile bool isPowerOffRequested = false;

        ConsoleInfo ReadConsoleInfo()
        {
            char text[ROMVER_CAPACITY + 1] = {};
            usize size = 0;
            i32 error = 0;

            ConsoleInfo info;
            info.State = ConsoleInfoState::FAILED;

            if (ReadTextFile("rom0:ROMVER", text, ROMVER_CAPACITY, size, error) != ReadResult::OK)
            {
                Core::Log("Console: Failed to read rom0:ROMVER (%d)", static_cast<int>(error));
                return info;
            }

            if (!ParseRomVersion(std::string_view(text, size), info))
            {
                Core::Log("Console: rom0:ROMVER has an unknown form");
                return info;
            }

            info.State = ConsoleInfoState::READY;
            return info;
        }

        void Publish(const ConsoleInfo& info)
        {
            const Platform::ScopedLock scope(lock);

            published = info;
            publishedVersion = publishedVersion + 1;
        }
    } // namespace

    void UpdateConsoleInfo()
    {
        if (currentVersion == publishedVersion) return;

        const Platform::ScopedLock scope(lock);

        current = published;
        currentVersion = publishedVersion;
    }

    const ConsoleInfo& CurrentConsoleInfo()
    {
        return current;
    }

    void RequestPowerOff()
    {
        isPowerOffRequested = true;
    }

    void ServiceConsoleInfo()
    {
        if (isRead) return;

        isRead = true;
        Publish(ReadConsoleInfo());
    }

    void ServicePowerOff()
    {
        if (!isPowerOffRequested) return;

        isPowerOffRequested = false;
        HaltFileOperationForPowerOff();
        FlushConfig();
        Core::Log("Console: Power off");

        Platform::PowerOffConsole();
        Core::Log("Console: The power off command failed");
    }
} // namespace Storage
