#include "Storage/HexRead.h"

#include "Core/Log.h"
#include "Platform/Lock.h"
#include "Storage/BlockRead.h"

#include <cstdio>

namespace Storage
{
    namespace
    {
        // The lock guards the values that the two threads share. The frame thread writes `requested` and adds 1 to
        // `requestCount` for each request. The worker writes `published` and the values that go with it.
        Platform::Lock lock;
        Path requestedPath;
        u32 requestedOffset = 0;
        u32 requestCount = 0;
        HexData published;
        u32 publishedFor = 0;
        HexReadState publishedState = HexReadState::NONE;
        volatile u32 publishedVersion = 0;

        // Only the worker thread uses these values.
        HexData workerData;
        u32 servedCount = 0;

        // Only the frame thread uses these values. `askedCount` is the `requestCount` of the last request.
        HexData current;
        HexReadState currentState = HexReadState::NONE;
        u32 askedCount = 0;
        u32 currentVersion = 0;

        void Ask(const std::string_view path, const u32 offset, const bool isNewFile)
        {
            const Platform::ScopedLock scope(lock);

            if (isNewFile) requestedPath.Assign(path);

            requestedOffset = offset;
            requestCount = requestCount + 1;
            askedCount = requestCount;
            currentState = HexReadState::LOADING;
        }

        // The file API has a signed 32-bit position. A larger file is not readable.
        bool MeasureFile(FILE* const file, u32& size)
        {
            if (std::fseek(file, 0, SEEK_END) != 0) return false;

            const long end = std::ftell(file);
            if (end < 0) return false;

            size = static_cast<u32>(end);
            return true;
        }

        bool ReadWindow(const Path& path, const u32 offset, HexData& data)
        {
            data = HexData();

            FILE* const file = OpenStream(path.CStr());
            if (file == nullptr) return false;

            u32 size = 0;

            bool isRead = MeasureFile(file, size);
            data.FileSize = size;
            data.Offset = offset < size ? offset : size;

            isRead = isRead && std::fseek(file, static_cast<long>(data.Offset), SEEK_SET) == 0;
            if (isRead)
            {
                data.Length = static_cast<u32>(ReadStream(file, data.Bytes, HEX_WINDOW_BYTES));
                isRead = std::ferror(file) == 0;
            }

            data.IsRead = isRead;

            std::fclose(file);
            return isRead;
        }

        // Returns false if there is no request that the worker did not serve. A new request replaces an older one.
        bool TakeRequest(Path& path, u32& offset, u32& serving)
        {
            const Platform::ScopedLock scope(lock);

            if (servedCount == requestCount) return false;

            path = requestedPath;
            offset = requestedOffset;
            serving = requestCount;
            servedCount = serving;
            return true;
        }

        // Returns false if a newer request came while the worker read the file. Then the data is not published.
        bool Publish(const u32 serving, const HexReadState state)
        {
            const Platform::ScopedLock scope(lock);

            if (serving != requestCount) return false;

            published = workerData;
            publishedFor = serving;
            publishedState = state;
            publishedVersion = publishedVersion + 1;
            return true;
        }
    } // namespace

    void OpenHexRead(const std::string_view path)
    {
        current = HexData();
        Ask(path, 0, true);
    }

    void MoveHexRead(const u32 offset)
    {
        Ask({}, offset, false);
    }

    void UpdateHexRead()
    {
        if (currentVersion == publishedVersion) return;

        const Platform::ScopedLock scope(lock);

        currentVersion = publishedVersion;
        if (publishedFor != askedCount) return;

        current = published;
        currentState = publishedState;
    }

    HexReadState StateOfHexRead()
    {
        return currentState;
    }

    const HexData& CurrentHexData()
    {
        return current;
    }

    void ServiceHexRead()
    {
        Path path;
        u32 offset = 0;
        u32 serving = 0;

        while (TakeRequest(path, offset, serving))
        {
            const bool isRead = ReadWindow(path, offset, workerData);
            if (!isRead) Core::Log("Storage: Failed to read %s at %u", path.CStr(), static_cast<unsigned>(offset));

            Publish(serving, isRead ? HexReadState::READY : HexReadState::FAILED);
        }
    }
} // namespace Storage
