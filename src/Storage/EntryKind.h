#pragma once

#include "Core/Types.h"
#include "Platform/IopFile.h"
#include "Storage/Device.h"
#include "Storage/FileDate.h"

namespace Storage
{
    enum class EntryKind : u8
    {
        FILE,
        FOLDER,

        // A link, a device or an entry that the mode does not describe.
        OTHER,
    };

    // The two driver kinds of the IOP set different bits in the mode and use different layouts for a folder entry. With
    // iomanX loaded, the ROM ioman gives every device in the basic layout.
    // TODO: Remove EXTENDED after the console shows USB listings in the basic layout.
    enum class DriverStyle : u8
    {
        BASIC,
        EXTENDED,
    };

    [[nodiscard]] DriverStyle StyleOf(DeviceId id);

    [[nodiscard]] Platform::IopFolderLayout FolderLayoutOf(DriverStyle style);

    // The one place that decides if a raw mode is a file, a folder or neither. A basic driver gives the type in the
    // bits 0x38 of the mode. An extended driver gives it in the bits 0xF000. The other bits do not change the type.
    [[nodiscard]] EntryKind KindOfMode(DriverStyle style, u32 mode);

    struct EntryInfo
    {
        EntryKind Kind = EntryKind::OTHER;
        u64 Size = 0;

        // The year 0 shows that the device gave no valid date.
        Stamp Modified;
    };

    [[nodiscard]] EntryInfo InfoOf(DriverStyle style, const Platform::IopStat& stat);
}
