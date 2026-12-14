#include "Storage/AppCacheStore.h"

#include "Core/Log.h"
#include "Storage/BlockRead.h"
#include "Storage/FileSize.h"
#include "Storage/Monitor.h"
#include "Storage/Path.h"
#include "Storage/ReplaceFlow.h"
#include "Storage/TextFile.h"
#include "Storage/TreeSupport.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <new>


namespace Storage
{
    namespace
    {
        constexpr std::string_view FILE_NAME = "launcher.cache";
        constexpr std::string_view TEMPORARY_NAME = "launcher.cache.tmp";

        // A worker tick is 20 ms. The read waits 3 s for the boot device, and tries 3 times, 1 s apart.
        constexpr u32 DEVICE_WAIT_TICKS = 150;
        constexpr u32 READ_TRIES = 3;
        constexpr u32 READ_RETRY_TICKS = 50;

        constexpr usize COMPARE_BLOCK_BYTES = 4096;

        enum class ReadState : u8
        {
            WAITING,
            SETTLED,
        };

        Path file;
        Path temporaryFile;

        // `isUsed` is false if the program has no device or the monitor does not watch the device.
        bool isUsed = false;
        DeviceId fileDevice = DeviceId::MEMORY_CARD_1;

        ReadState readState = ReadState::WAITING;
        u32 waitedTicks = 0;
        u32 readTries = 0;
        u32 retryTicks = 0;
        bool isReadable = true;
        bool hasLoaded = false;
        bool isRecovered = false;
        CacheImage loaded;

        // The write: the bytes of the file, and the stage of the replace.
        std::unique_ptr<u8[]> writeBytes;
        usize writeSize = 0;
        ReplaceFlow flow;
        bool isWriting = false;

        bool IsReady()
        {
            return IsReadable(StateOf(fileDevice));
        }

        bool FileExists(const char* const path)
        {
            FILE* const handle = std::fopen(path, "rb");
            if (handle == nullptr) return false;

            std::fclose(handle);
            return true;
        }

        bool WriteBytes(const char* const path, const u8* const bytes, const usize size)
        {
            FILE* const handle = std::fopen(path, "wb");
            if (handle == nullptr) return false;

            const bool isWritten = std::fwrite(bytes, 1, size, handle) == size;
            const bool isClosed = std::fclose(handle) == 0;

            return isWritten && isClosed && SizeOfFile(path) == size;
        }

        bool FileHasBytes(const char* const path, const u8* const bytes, const usize size)
        {
            FILE* const handle = OpenStream(path);
            if (handle == nullptr) return false;

            u8 block[COMPARE_BLOCK_BYTES];
            usize position = 0;
            bool isSame = true;

            while (isSame && position < size)
            {
                const usize count = size - position < sizeof(block) ? size - position : sizeof(block);

                isSame = ReadStream(handle, block, count) == count && std::memcmp(block, bytes + position, count) == 0;
                position += count;
            }

            u8 extra = 0;
            isSame = isSame && ReadStream(handle, &extra, 1) == 0;

            std::fclose(handle);
            return isSame;
        }

        bool RemoveFile(const char* const path)
        {
            return RemoveFileEntry(path) || !FileExists(path);
        }

        enum class FileRead : u8
        {
            OK,
            MISSING,
            FAILED,
            INVALID,
        };

        // A file of size 0 is empty, or it does not exist, or it did not open.
        FileRead ReadEmptyFile(const Path& path)
        {
            char probe[1];
            usize read = 0;
            i32 error = 0;
            const ReadResult result = ReadTextFile(path.CStr(), probe, 0, read, error);

            if (result == ReadResult::MISSING) return FileRead::MISSING;

            return result == ReadResult::OK ? FileRead::INVALID : FileRead::FAILED;
        }

        FileRead ReadCacheFile(const Path& path, CacheImage& image)
        {
            const usize size = SizeOfFile(path.CStr());
            if (size == 0) return ReadEmptyFile(path);
            if (size > MAX_CACHE_BYTES) return FileRead::INVALID;

            std::unique_ptr<char[]> buffer(new (std::nothrow) char[size + 1]);
            if (!buffer) return FileRead::FAILED;

            usize read = 0;
            i32 error = 0;
            const ReadResult result = ReadTextFile(path.CStr(), buffer.get(), size, read, error);

            if (result == ReadResult::MISSING) return FileRead::MISSING;
            if (result != ReadResult::OK) return FileRead::FAILED;

            const CacheDecode decoded = DecodeCache({reinterpret_cast<const u8*>(buffer.get()), read}, image);
            if (decoded == CacheDecode::OK) return FileRead::OK;

            Core::Log("Cache: %s is not used: %s", path.CStr(), DescribeCacheDecode(decoded));
            return FileRead::INVALID;
        }

        void Settle(const bool isReadableAfter)
        {
            readState = ReadState::SETTLED;
            isReadable = isReadableAfter;
        }

        void AcceptLoaded(const char* const path)
        {
            hasLoaded = true;
            Core::Log("Cache: Read %u volumes from %s", static_cast<unsigned>(loaded.Count), path);
            Settle(true);
        }

        // The temporary file has the new data if a write stopped between the removal of the old file and the copy.
        bool TryTemporaryFile()
        {
            if (ReadCacheFile(temporaryFile, loaded) != FileRead::OK) return false;

            isRecovered = true;
            AcceptLoaded(temporaryFile.CStr());
            return true;
        }

        void TryRead()
        {
            const FileRead result = ReadCacheFile(file, loaded);

            if (result == FileRead::OK)
            {
                AcceptLoaded(file.CStr());
                return;
            }

            if (result == FileRead::FAILED)
            {
                readTries++;
                retryTicks = READ_RETRY_TICKS;

                if (readTries < READ_TRIES) return;

                Core::Log("Cache: Failed to read %s, the cache stays in memory", file.CStr());
                Settle(false);
                return;
            }

            if (!TryTemporaryFile()) Settle(true);
        }

        void ServiceRead()
        {
            if (readState == ReadState::SETTLED) return;

            if (!isUsed)
            {
                Settle(false);
                return;
            }

            if (retryTicks > 0)
            {
                retryTicks--;
                return;
            }

            if (IsReady())
            {
                TryRead();
                return;
            }

            if (++waitedTicks >= DEVICE_WAIT_TICKS) Settle(false);
        }

        bool RunStage()
        {
            const u8* const bytes = writeBytes.get();

            switch (flow.Stage)
            {
                case ReplaceStage::COPY_TEMP: return WriteBytes(temporaryFile.CStr(), bytes, writeSize);
                case ReplaceStage::VERIFY: return FileHasBytes(temporaryFile.CStr(), bytes, writeSize);
                case ReplaceStage::REMOVE_OLD: return RemoveFile(file.CStr());
                case ReplaceStage::COPY_FINAL: return WriteBytes(file.CStr(), bytes, writeSize);
                case ReplaceStage::VERIFY_FINAL: return FileHasBytes(file.CStr(), bytes, writeSize);
                case ReplaceStage::REMOVE_FINAL: return RemoveFile(file.CStr());
                case ReplaceStage::REMOVE_TEMP:
                case ReplaceStage::DISCARD_TEMP: return RemoveFile(temporaryFile.CStr());
                case ReplaceStage::ENDED: break;
            }

            return true;
        }

        void FinishWrite()
        {
            if (flow.Outcome == ReplaceOutcome::TEMP_KEPT)
            {
                Core::Log("Cache: The new cache stays in %s", temporaryFile.CStr());
            }

            writeBytes.reset();
            writeSize = 0;
            isWriting = false;
        }

        void StepWrite()
        {
            if (!isWriting) return;

            FinishStage(flow, RunStage());
            if (IsReplaceEnded(flow)) FinishWrite();
        }
    }

    void StartAppCache(const char* const program)
    {
        file = SiblingPath(program == nullptr ? "" : program, FILE_NAME);
        temporaryFile = SiblingPath(program == nullptr ? "" : program, TEMPORARY_NAME);

        const bool hasPaths = !file.IsEmpty() && !file.IsCut() && !temporaryFile.IsCut();

        isUsed = hasPaths && FindDevice(file.View(), fileDevice) && IsMonitored(fileDevice) &&
                 Describe(fileDevice).IsWritable;
        if (!isUsed) Core::Log("Cache: The boot device cannot be written, the cache stays in memory");
    }

    void ServiceAppCache()
    {
        ServiceRead();
        StepWrite();
    }

    bool IsAppCacheSettled()
    {
        return readState == ReadState::SETTLED;
    }

    bool TakeLoadedCache(CacheImage& image)
    {
        if (!hasLoaded) return false;

        image = std::move(loaded);
        loaded = CacheImage();
        hasLoaded = false;
        return true;
    }

    bool IsAppCacheRecovered()
    {
        return isRecovered;
    }

    bool CanWriteAppCache()
    {
        return isUsed && isReadable && readState == ReadState::SETTLED && !isWriting && IsReady();
    }

    void BeginAppCacheWrite(CacheImage image)
    {
        const usize limit = Describe(fileDevice).CardPort >= 0 ? MEMORY_CARD_CACHE_BYTES : MAX_CACHE_BYTES;
        if (!PruneCache(image, limit)) return;

        const usize size = EncodedCacheSize(image);
        writeBytes.reset(new (std::nothrow) u8[size]);
        if (!writeBytes || !EncodeCache(image, {writeBytes.get(), size}))
        {
            writeBytes.reset();
            Core::Log("Cache: Failed to build the cache file");
            return;
        }

        Core::Log("Cache: Writing %u volumes, %u bytes to %s", static_cast<unsigned>(image.Count),
                  static_cast<unsigned>(size), file.CStr());
        writeSize = size;
        flow = ReplaceFlow();
        isWriting = true;
    }

    bool IsAppCacheWriting()
    {
        return isWriting;
    }

    void FinishAppCacheWrite()
    {
        while (isWriting) StepWrite();
    }

    void StopAppCacheForLaunch()
    {
        if (!isWriting) return;

        while (IsReplaceCritical(flow)) StepWrite();

        if (!isWriting) return;

        AbortReplace(flow);
        while (isWriting) StepWrite();

        if (flow.Outcome == ReplaceOutcome::OLD_KEPT) RemoveFile(temporaryFile.CStr());
    }
}
