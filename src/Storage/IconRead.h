#pragma once

#include "Core/Types.h"
#include "Storage/IconAsset.h"

#include <string_view>

namespace Storage
{
    // The size of the buffer for one packed icon.
    inline constexpr usize ICON_BUFFER_BYTES = ICON_ASSET_MAX_SIZE;

    enum class IconReadStatus : u8
    {
        OK,

        // The folder has no icon.sys, or the icon.sys names no list icon, or the file of the icon does not exist.
        NO_ICON,

        // A file could not be read, or its content is not valid.
        BAD_ICON,
    };

    struct IconReadResult
    {
        u32 Ticket = 0;
        IconReadStatus Status = IconReadStatus::NO_ICON;

        // The size of the packed icon in the buffer. Only valid if `Status` is OK.
        u32 Size = 0;
    };

    // The frame thread calls these functions. They ask the worker thread to read the list icon of a folder.

    // Starts a read of the icon that the icon.sys in `folder` names. The worker writes the packed icon (see
    // `PackIconAsset`) to `buffer`. `buffer` has `ICON_BUFFER_BYTES` bytes and `ICON_ASSET_ALIGNMENT` alignment, and
    // belongs to the worker until `TakeIconResult` gives the result for `ticket`. Returns false if the queue is full. A
    // request counts until its result is taken.
    [[nodiscard]] bool RequestIconRead(u32 ticket, std::string_view folder, u8* buffer);

    // Gives the next result that the worker has published. Returns false if there is none.
    [[nodiscard]] bool TakeIconResult(IconReadResult& result);

    // The worker thread calls this function one time in each tick. It does one request, if there is one.
    void ServiceIconRead();
}
