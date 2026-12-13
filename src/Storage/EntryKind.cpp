#include "Storage/EntryKind.h"

namespace Storage
{
    namespace
    {
        // The card driver also sets bit 0x08 for a copy-protected entry, thus each type is one bit.
        constexpr u32 BASIC_FILE_BIT = 0x0010;
        constexpr u32 BASIC_FOLDER_BIT = 0x0020;

        constexpr u32 EXTENDED_TYPE_MASK = 0xF000;
        constexpr u32 EXTENDED_TYPE_FILE = 0x2000;
        constexpr u32 EXTENDED_TYPE_FOLDER = 0x1000;
    }

    DriverStyle StyleOf(const DeviceId id)
    {
        return id == DeviceId::USB ? DriverStyle::EXTENDED : DriverStyle::BASIC;
    }

    Platform::IopFolderLayout FolderLayoutOf(const DriverStyle style)
    {
        return style == DriverStyle::EXTENDED ? Platform::IopFolderLayout::EXTENDED : Platform::IopFolderLayout::BASIC;
    }

    EntryKind KindOfMode(const DriverStyle style, const u32 mode)
    {
        if (style == DriverStyle::BASIC)
        {
            if ((mode & BASIC_FOLDER_BIT) != 0) return EntryKind::FOLDER;
            if ((mode & BASIC_FILE_BIT) != 0) return EntryKind::FILE;

            return EntryKind::OTHER;
        }

        const u32 type = mode & EXTENDED_TYPE_MASK;

        if (type == EXTENDED_TYPE_FILE) return EntryKind::FILE;
        if (type == EXTENDED_TYPE_FOLDER) return EntryKind::FOLDER;

        return EntryKind::OTHER;
    }

    EntryInfo InfoOf(const DriverStyle style, const Platform::IopStat& stat)
    {
        EntryInfo info;
        info.Kind = KindOfMode(style, stat.Mode);
        info.Size = stat.Size;
        info.Modified = ReadStamp(stat.Modified);

        return info;
    }
}
