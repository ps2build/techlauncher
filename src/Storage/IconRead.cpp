#include "Storage/IconRead.h"

#include "Core/Log.h"
#include "Platform/Lock.h"
#include "Storage/IcnModel.h"
#include "Storage/IconSys.h"
#include "Storage/Path.h"
#include "Storage/TextFile.h"

#include <memory>
#include <new>
#include <span>
#include <utility>

namespace Storage
{
    namespace
    {
        // The queue has room for as many requests as results, and the frame thread takes a result before it asks again.
        constexpr usize QUEUE_SIZE = 4;

        // The first read of an icon file has this capacity. A file of 1000 vertices with one shape and a raw texture
        // has about 56 KiB.
        constexpr usize ICN_FILE_FIRST_CAPACITY = 64 * 1024;

        // The largest icon file: the header, `ICN_MAX_VERTICES` vertices with 8 shapes, 32 animation tracks with 256
        // keys, and a raw texture.
        constexpr usize ICN_FILE_CAPACITY =
            20 + ICN_MAX_VERTICES * (8 * ICN_MAX_SHAPES + 16) + 20 + 8 * ICN_MAX_FRAMES + 8 * ICN_MAX_KEYS +
            ICN_TEXTURE_PIXELS * 2;

        // An icon.sys of a normal size has 964 bytes.
        constexpr usize ICON_SYS_CAPACITY = 1024;
        constexpr std::string_view ICON_SYS_NAMES[] = {"icon.sys", "ICON.SYS"};

        struct Request
        {
            u32 Ticket = 0;
            Path Folder;
        };

        // The lock guards the queues and the count. The frame thread adds requests and takes results. The worker takes
        // requests and adds results.
        Platform::Lock lock;
        Request requests[QUEUE_SIZE];
        usize requestHead = 0;
        usize requestCount = 0;
        IconReadResult results[QUEUE_SIZE];
        usize resultHead = 0;
        usize resultCount = 0;
        usize outstanding = 0;

        // Only the worker thread uses these buffers.
        u8 iconSysBuffer[ICON_SYS_CAPACITY + 1];
        alignas(16) u16 texturePixels[ICN_TEXTURE_PIXELS];

        bool TakeRequest(Request& request)
        {
            const Platform::ScopedLock scope(lock);

            if (requestCount == 0) return false;

            request = requests[requestHead];
            requestHead = (requestHead + 1) % QUEUE_SIZE;
            requestCount--;
            return true;
        }

        void Publish(IconReadResult&& result)
        {
            const Platform::ScopedLock scope(lock);

            results[(resultHead + resultCount) % QUEUE_SIZE] = std::move(result);
            resultCount++;
        }

        IconReadResult Failed(const u32 ticket, const IconReadStatus status)
        {
            IconReadResult result;
            result.Ticket = ticket;
            result.Status = status;
            return result;
        }

        // The bytes of an icon file. The buffer has the size of the file, plus one byte that `ReadTextFile` needs.
        struct FileBytes
        {
            std::unique_ptr<u8[]> Buffer;
            usize Size = 0;
        };

        // Reads the file in a small buffer, and in a buffer of the largest size if the first one is too small.
        ReadResult ReadIconFile(const char* const path, FileBytes& file, i32& error)
        {
            usize capacity = ICN_FILE_FIRST_CAPACITY;

            while (true)
            {
                file.Buffer.reset(new (std::nothrow) u8[capacity + 1]);
                if (!file.Buffer) return ReadResult::FAILED;

                const ReadResult result =
                    ReadTextFile(path, reinterpret_cast<char*>(file.Buffer.get()), capacity, file.Size, error);

                if (result != ReadResult::TOO_LARGE || capacity >= ICN_FILE_CAPACITY) return result;

                capacity = ICN_FILE_CAPACITY;
            }
        }

        // Reads and parses the icon.sys of `folder`. A name that is not there gives MISSING.
        ReadResult ReadIconSys(const Path& folder, IconSys& icon, IconSysResult& parsed)
        {
            for (const std::string_view name : ICON_SYS_NAMES)
            {
                const Path path = JoinPath(folder.View(), name);
                usize size = 0;
                i32 error = 0;
                const ReadResult result =
                    ReadTextFile(path.CStr(), reinterpret_cast<char*>(iconSysBuffer), ICON_SYS_CAPACITY, size, error);

                if (result == ReadResult::MISSING) continue;
                if (result != ReadResult::OK) return result;

                parsed = ParseIconSys(std::span<const u8>(iconSysBuffer, size), icon);
                return ReadResult::OK;
            }

            return ReadResult::MISSING;
        }

        IconReadResult LoadIcon(const Request& request)
        {
            IconSys system;
            IconSysResult parsedSystem = IconSysResult::TOO_SHORT;
            const ReadResult systemRead = ReadIconSys(request.Folder, system, parsedSystem);

            if (systemRead == ReadResult::MISSING) return Failed(request.Ticket, IconReadStatus::NO_ICON);
            if (systemRead != ReadResult::OK || parsedSystem != IconSysResult::OK)
            {
                Core::Log("Storage: The icon.sys in %s is not valid", request.Folder.CStr());
                return Failed(request.Ticket, IconReadStatus::BAD_ICON);
            }

            if (system.ListIcon.IsEmpty()) return Failed(request.Ticket, IconReadStatus::NO_ICON);

            const Path iconPath = JoinPath(request.Folder.View(), system.ListIcon.View());
            FileBytes file;
            i32 error = 0;
            const ReadResult iconRead = ReadIconFile(iconPath.CStr(), file, error);

            if (iconRead == ReadResult::MISSING) return Failed(request.Ticket, IconReadStatus::NO_ICON);
            if (iconRead != ReadResult::OK)
            {
                Core::Log("Storage: Failed to read %s", iconPath.CStr());
                return Failed(request.Ticket, IconReadStatus::BAD_ICON);
            }

            IcnModel model;
            const IcnResult parsed = ParseIcn(std::span<const u8>(file.Buffer.get(), file.Size), model, texturePixels);
            if (parsed != IcnResult::OK)
            {
                Core::Log("Storage: %s: %s", iconPath.CStr(), DescribeIcnResult(parsed));
                return Failed(request.Ticket, IconReadStatus::BAD_ICON);
            }

            IconBytes bytes = IconBytes::Allocate(IconAssetSize(model));
            usize packedSize = 0;

            if (!bytes || !PackIconAsset(model, system, texturePixels, bytes.Span(), packedSize))
            {
                Core::Log("Storage: Not enough memory for the icon %s", iconPath.CStr());
                return Failed(request.Ticket, IconReadStatus::BAD_ICON);
            }

            IconReadResult result;
            result.Ticket = request.Ticket;
            result.Status = IconReadStatus::OK;
            result.Bytes = std::move(bytes);
            return result;
        }
    }

    bool RequestIconRead(const u32 ticket, const std::string_view folder)
    {
        const Platform::ScopedLock scope(lock);

        if (outstanding == QUEUE_SIZE) return false;

        Request& request = requests[(requestHead + requestCount) % QUEUE_SIZE];
        request.Ticket = ticket;
        request.Folder.Assign(folder);

        requestCount++;
        outstanding++;
        return true;
    }

    bool TakeIconResult(IconReadResult& result)
    {
        const Platform::ScopedLock scope(lock);

        if (resultCount == 0) return false;

        result = std::move(results[resultHead]);
        resultHead = (resultHead + 1) % QUEUE_SIZE;
        resultCount--;
        outstanding--;
        return true;
    }

    void ServiceIconRead()
    {
        Request request;
        if (!TakeRequest(request)) return;

        Publish(LoadIcon(request));
    }
}
