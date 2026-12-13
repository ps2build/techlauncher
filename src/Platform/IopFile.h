#pragma once

#include "Core/Types.h"

namespace Platform
{
    // The result of a status call of the IOP. The mode has the bits that the driver of the device sets.
    struct IopStat
    {
        u32 Mode = 0;
        u64 Size = 0;

        // The 8-byte time of the last change, in the layout of an I/O stat.
        u8 Modified[8] = {};
    };

    // One call. Returns false if the device gave no status.
    [[nodiscard]] bool ReadIopStat(const char* path, IopStat& stat);

    // A device driver that the IOP loads as an extended driver gives its folder entries in a larger layout than a
    // basic driver.
    enum class IopFolderLayout : u8
    {
        BASIC,
        EXTENDED,
    };

    struct IopEntry
    {
        char Name[256] = {};
        IopStat Stat;
    };

    enum class IopReadResult : u8
    {
        ENTRY,
        END,
        FAILED,
    };

    // The handle of an open folder. The value -1 is not a valid handle.
    struct IopFolder
    {
        i32 Handle = -1;
        IopFolderLayout Layout = IopFolderLayout::BASIC;
    };

    // Returns false if the folder does not open.
    [[nodiscard]] bool OpenIopFolder(const char* path, IopFolderLayout layout, IopFolder& folder);

    // Only one thread at a time reads folders. The function uses one shared buffer.
    [[nodiscard]] IopReadResult ReadIopFolder(const IopFolder& folder, IopEntry& entry);

    // Does nothing for a handle that is not valid. The function sets the handle to -1.
    void CloseIopFolder(IopFolder& folder);
}
