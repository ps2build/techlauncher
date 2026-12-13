#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Storage
{
    enum class ReadResult : u8
    {
        OK,

        // The device says that the file does not exist.
        MISSING,

        // The file has more than `capacity` bytes. `buffer` is not complete.
        TOO_LARGE,

        // The file did not open for another reason, or a read failed, or the bytes read are not the size of the file.
        // `buffer` is not complete. The file can exist.
        FAILED,
    };

    // True if the `errno` value `error` of a failed open means that the device "host:" of `path` is not on the IOP.
    [[nodiscard]] bool IsNoDeviceError(std::string_view path, i32 error);

    // True if the `errno` value `error` of a failed open means that the file does not exist. The mass driver returns
    // FatFs result codes as `errno` values, thus its "no file" is 4. The memory card driver returns its code 4, and the host driver returns 5, for a file that is not there. A path on "host:" also gives the value of `ENODEV`, if the device is not on the IOP.
    [[nodiscard]] bool IsMissingFileError(std::string_view path, i32 error);

    // The worker thread calls these functions. They read or write the whole file in one go. `buffer` holds
    // `capacity` + 1 bytes. `error` is the `errno` value of a failed open or read, or 0.
    [[nodiscard]] ReadResult ReadTextFile(const char* path, char* buffer, usize capacity, usize& size, i32& error);

    // Returns false if the file was not written in full. It reads the size of the file back to check this. The file API
    // of this program has no rename, thus the write is in place: an interrupted write leaves a short file.
    [[nodiscard]] bool WriteTextFile(const char* path, std::string_view text);
}
