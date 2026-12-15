#include "Storage/TextFile.h"

#include "Storage/BlockRead.h"
#include "Storage/Path.h"

#include <cerrno>
#include <cstdio>

namespace Storage
{
    namespace
    {
        // FR_NO_FILE of FatFs.
        constexpr i32 FATFS_NO_FILE = 4;

        constexpr std::string_view MASS_DEVICE = "mass";

        // The memory card driver returns sceMcResNoEntry (-4) as `errno`. The host driver returns EIO for any open that
        // fails.
        constexpr i32 MEMORY_CARD_NO_ENTRY = 4;
        constexpr i32 HOST_OPEN_FAILED = 5;

        // The device "host:" is not on the IOP, for example after the IOP reset has removed the modules of a network
        // loader.
        constexpr i32 NO_SUCH_DEVICE = ENODEV;

        // Returns false if the file API cannot give the size. The read position is the start of the file after it.
        bool MeasureFile(FILE* const file, usize& size)
        {
            if (std::fseek(file, 0, SEEK_END) != 0) return false;

            const long end = std::ftell(file);
            if (end < 0 || std::fseek(file, 0, SEEK_SET) != 0) return false;

            size = static_cast<usize>(end);
            return true;
        }

        bool IsFileSize(const char* const path, const usize expected)
        {
            FILE* const file = std::fopen(path, "rb");
            if (file == nullptr) return false;

            usize size = 0;
            const bool isMeasured = MeasureFile(file, size);
            std::fclose(file);

            return isMeasured && size == expected;
        }

        ReadResult ReadOpenFile(FILE* const file, char* const buffer, const usize capacity, usize& size)
        {
            usize fileSize = 0;
            const bool isMeasured = MeasureFile(file, fileSize);
            if (isMeasured && fileSize > capacity) return ReadResult::TOO_LARGE;

            // Without a size, one more byte than `capacity` shows that the file is too large.
            const usize wanted = isMeasured ? fileSize : capacity + 1;
            size = ReadStream(file, buffer, wanted);

            if (std::ferror(file) != 0) return ReadResult::FAILED;
            if (isMeasured && size != fileSize) return ReadResult::FAILED;

            return size > capacity ? ReadResult::TOO_LARGE : ReadResult::OK;
        }
    }

    bool IsNoDeviceError(const std::string_view path, const i32 error)
    {
        return error == NO_SUCH_DEVICE && IsHostProgram(path);
    }

    bool IsMissingFileError(const std::string_view path, const i32 error)
    {
        if (error == ENOENT) return true;

        DeviceId device = DeviceId::HOST;
        const bool isKnown = FindDevice(path, device);

        if (isKnown && device == DeviceId::HOST) return error == HOST_OPEN_FAILED || IsNoDeviceError(path, error);
        if (isKnown && Describe(device).CardPort >= 0) return error == MEMORY_CARD_NO_ENTRY;

        return error == FATFS_NO_FILE && path.substr(0, MASS_DEVICE.size()) == MASS_DEVICE;
    }

    ReadResult ReadTextFile(const char* const path, char* const buffer, const usize capacity, usize& size, i32& error)
    {
        size = 0;
        error = 0;
        errno = 0;

        FILE* const file = OpenStream(path);
        if (file == nullptr)
        {
            error = errno;
            return IsMissingFileError(path, error) ? ReadResult::MISSING : ReadResult::FAILED;
        }

        errno = 0;
        const ReadResult result = ReadOpenFile(file, buffer, capacity, size);
        if (result == ReadResult::FAILED) error = errno;

        std::fclose(file);
        return result;
    }

    bool WriteTextFile(const char* const path, const std::string_view text)
    {
        FILE* const file = std::fopen(path, "wb");
        if (file == nullptr) return false;

        const bool isWritten = std::fwrite(text.data(), 1, text.size(), file) == text.size();
        const bool isClosed = std::fclose(file) == 0;

        return isWritten && isClosed && IsFileSize(path, text.size());
    }
}
