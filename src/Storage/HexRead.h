#pragma once

#include "Core/Types.h"
#include "Storage/HexWindow.h"
#include "Storage/Path.h"

#include <string_view>

namespace Storage
{
    enum class HexReadState : u8
    {
        NONE,
        LOADING,
        READY,
        FAILED,
    };

    // A part of a file. `Length` is less than `HEX_WINDOW_BYTES` at the end of the file.
    struct HexData
    {
        u32 FileSize = 0;
        u32 Offset = 0;
        u32 Length = 0;

        // False until the worker has read the file for this data.
        bool IsRead = false;
        u8 Bytes[HEX_WINDOW_BYTES] = {};
    };

    // The frame thread calls these functions. They ask the worker thread to read a file. A new request replaces a
    // request that is not complete.

    // Starts a new file. The data of the last file is dropped.
    void OpenHexRead(std::string_view path);

    // Reads from `offset` in the file of the last `OpenHexRead`. The last data stays until the new data comes.
    void MoveHexRead(u32 offset);

    // The frame thread calls this function one time for each frame. It takes the data of the last request from the
    // worker when the worker has published it.
    void UpdateHexRead();

    [[nodiscard]] HexReadState StateOfHexRead();

    // Do not read it unless the state is READY, or LOADING after a `MoveHexRead`.
    [[nodiscard]] const HexData& CurrentHexData();

    // The worker thread calls this function one time in each tick. It does the request, if there is one.
    void ServiceHexRead();
} // namespace Storage
