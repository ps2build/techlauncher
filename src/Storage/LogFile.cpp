#include "Storage/LogFile.h"

#include "Core/Log.h"
#include "Platform/Lock.h"
#include "Storage/Device.h"
#include "Storage/Monitor.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace Storage
{
    namespace
    {
        constexpr const char* LOG_PATH = "mc0:/LAUNCHER.LOG";
        constexpr usize BUFFER_BYTES = 32 * 1024;
        constexpr usize FILE_LIMIT = 256 * 1024;
        constexpr u32 CALLS_PER_WRITE = 100;

        enum class FileState : u8
        {
            WAITING,
            OFF,
            ON,
        };

        Platform::Lock bufferLock;
        char pending[BUFFER_BYTES];
        usize pendingCount = 0;

        char writing[BUFFER_BYTES];
        FileState fileState = FileState::WAITING;
        usize fileBytes = 0;
        u32 callsSinceWrite = 0;

        bool Exists(const char* const path)
        {
            FILE* const file = std::fopen(path, "rb");
            if (file == nullptr) return false;

            std::fclose(file);
            return true;
        }

        bool Clear(const char* const path)
        {
            FILE* const file = std::fopen(path, "wb");
            if (file == nullptr) return false;

            return std::fclose(file) == 0;
        }

        // Returns the number of bytes in `writing`.
        usize TakePending()
        {
            const Platform::ScopedLock scope(bufferLock);

            const usize count = pendingCount;
            std::memcpy(writing, pending, count);
            pendingCount = 0;

            return count;
        }

        bool Append(const usize count)
        {
            FILE* const file = std::fopen(LOG_PATH, "r+b");
            if (file == nullptr) return false;

            const bool isWritten = std::fseek(file, static_cast<long>(fileBytes), SEEK_SET) == 0 &&
                                   std::fwrite(writing, 1, count, file) == count;
            const bool isClosed = std::fclose(file) == 0;

            return isWritten && isClosed;
        }

        void Start()
        {
            if (!Exists(LOG_PATH))
            {
                fileState = FileState::OFF;
                return;
            }

            fileState = Clear(LOG_PATH) ? FileState::ON : FileState::OFF;
            Core::Log("Storage: The log file %s", fileState == FileState::ON ? "is on" : "did not clear");
        }
    }

    void RecordLogLine(const char* const text, const usize length)
    {
        const Platform::ScopedLock scope(bufferLock);

        if (pendingCount + length + 1 > BUFFER_BYTES) return;

        std::memcpy(pending + pendingCount, text, length);
        pending[pendingCount + length] = '\n';
        pendingCount += length + 1;
    }

    void ServiceLogFile()
    {
        if (fileState == FileState::OFF) return;

        if (fileState == FileState::WAITING)
        {
            if (!IsReadable(StateOf(DeviceId::MEMORY_CARD_1))) return;

            Start();
            return;
        }

        if (++callsSinceWrite < CALLS_PER_WRITE) return;

        callsSinceWrite = 0;

        const usize count = std::min(TakePending(), FILE_LIMIT - fileBytes);
        if (count == 0) return;

        if (!Append(count))
        {
            Core::Log("Storage: The log file did not take %u bytes, it is off", static_cast<unsigned>(count));
            fileState = FileState::OFF;
            return;
        }

        fileBytes += count;
        if (fileBytes >= FILE_LIMIT) fileState = FileState::OFF;
    }
}
