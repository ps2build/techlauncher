#include "Storage/EntryKind.h"

namespace Storage
{
    namespace
    {
        constexpr u32 BASIC_TYPE_MASK = 0x0038;
        constexpr u32 BASIC_TYPE_FILE = 0x0010;
        constexpr u32 BASIC_TYPE_FOLDER = 0x0020;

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
        const bool isExtended = style == DriverStyle::EXTENDED;
        const u32 type = mode & (isExtended ? EXTENDED_TYPE_MASK : BASIC_TYPE_MASK);

        if (type == (isExtended ? EXTENDED_TYPE_FILE : BASIC_TYPE_FILE)) return EntryKind::FILE;
        if (type == (isExtended ? EXTENDED_TYPE_FOLDER : BASIC_TYPE_FOLDER)) return EntryKind::FOLDER;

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
