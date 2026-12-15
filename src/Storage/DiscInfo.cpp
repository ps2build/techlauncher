#include "Storage/DiscInfo.h"

#include "Core/Log.h"
#include "Platform/Lock.h"
#include "Storage/Device.h"
#include "Storage/Monitor.h"
#include "Storage/Path.h"

namespace Storage
{
    namespace
    {
        constexpr usize MAX_SYSTEM_CNF_BYTES = 1024;

        // The worker tick is 20 ms, thus a failed read is tried again after 1 s.
        constexpr u32 RETRY_TICKS = 50;
        constexpr u32 READ_ATTEMPT_LIMIT = 5;

        // The worker thread is the only user of these values. The lock guards `title`.
        bool isDone = false;
        u32 attempts = 0;
        u32 waitTicks = 0;
        Platform::Lock lock;
        Launch::TitleId title;

        void Publish(const Launch::TitleId& value)
        {
            const Platform::ScopedLock scope(lock);

            title = value;
        }

        void Forget()
        {
            isDone = false;
            attempts = 0;
            waitTicks = 0;
            Publish({});
        }

        void ReadTitle()
        {
            attempts++;

            ReadResult result = ReadResult::FAILED;
            const Launch::DiscBoot boot = ReadDiscBoot(result);
            const bool hasProgram = !boot.Program.IsEmpty();

            isDone = hasProgram || result == ReadResult::MISSING || attempts >= READ_ATTEMPT_LIMIT;
            waitTicks = RETRY_TICKS;

            const Launch::TitleId id = Launch::TitleIdOf(boot.Program.View());
            Core::Log("Storage: Disc program %s, title %s (read %u, result %u)", boot.Program.CStr(), id.CStr(),
                      static_cast<unsigned>(attempts), static_cast<unsigned>(result));
            Publish(id);
        }
    }

    Launch::DiscBoot ReadDiscBoot(ReadResult& result)
    {
        const Path file = JoinPath(Describe(DeviceId::DISC).Root, "SYSTEM.CNF");

        char text[MAX_SYSTEM_CNF_BYTES + 1];
        usize size = 0;
        i32 error = 0;
        result = ReadTextFile(file.CStr(), text, MAX_SYSTEM_CNF_BYTES, size, error);
        if (result != ReadResult::OK) return {};

        return Launch::ParseSystemCnf(std::string_view(text, size));
    }

    Launch::DiscBoot ReadDiscBoot()
    {
        ReadResult result = ReadResult::FAILED;
        return ReadDiscBoot(result);
    }

    void ServiceDiscInfo()
    {
        const DeviceState state = StateOf(DeviceId::DISC);

        if (!IsMounted(state))
        {
            if (attempts > 0) Forget();
            return;
        }

        if (isDone || !IsReadable(state)) return;

        if (waitTicks > 0)
        {
            waitTicks--;
            return;
        }

        ReadTitle();
    }

    Launch::TitleId PublishedDiscTitle()
    {
        const Platform::ScopedLock scope(lock);

        return title;
    }
}
