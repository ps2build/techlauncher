#include "Storage/DiscInfo.h"

#include "Core/Log.h"
#include "Platform/Lock.h"
#include "Storage/Device.h"
#include "Storage/Monitor.h"
#include "Storage/Path.h"
#include "Storage/TextFile.h"

namespace Storage
{
    namespace
    {
        constexpr usize MAX_SYSTEM_CNF_BYTES = 1024;

        // The worker thread is the only user of `isRead`. The lock guards `title`.
        bool isRead = false;
        Platform::Lock lock;
        Launch::TitleId title;

        void Publish(const Launch::TitleId& value)
        {
            const Platform::ScopedLock scope(lock);

            title = value;
        }
    }

    Launch::DiscBoot ReadDiscBoot()
    {
        const Path file = JoinPath(Describe(DeviceId::DISC).Root, "SYSTEM.CNF");

        char text[MAX_SYSTEM_CNF_BYTES + 1];
        usize size = 0;
        i32 error = 0;
        if (ReadTextFile(file.CStr(), text, MAX_SYSTEM_CNF_BYTES, size, error) != ReadResult::OK) return {};

        return Launch::ParseSystemCnf(std::string_view(text, size));
    }

    void ServiceDiscInfo()
    {
        const bool isReadable = IsReadable(StateOf(DeviceId::DISC));

        if (!isReadable && isRead)
        {
            isRead = false;
            Publish({});
        }

        if (!isReadable || isRead) return;

        isRead = true;

        const Launch::DiscBoot boot = ReadDiscBoot();
        const Launch::TitleId id = Launch::TitleIdOf(boot.Program.View());
        Core::Log("Storage: Disc program %s, title %s", boot.Program.CStr(), id.CStr());
        Publish(id);
    }

    Launch::TitleId PublishedDiscTitle()
    {
        const Platform::ScopedLock scope(lock);

        return title;
    }
}
