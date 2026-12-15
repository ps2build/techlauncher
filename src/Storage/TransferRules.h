#pragma once

#include "Core/Types.h"
#include "Core/FixedString.h"
#include "Storage/Device.h"

#include <string_view>

namespace Storage
{
    // The longest file name that a memory card keeps, in bytes. The entry of the card has 32 bytes, and the last byte is
    // the terminator.
    inline constexpr usize MEMORY_CARD_NAME_LIMIT = 31;

    // The longest name that the listing can show, in bytes. A longer name is not listed.
    inline constexpr usize LISTED_NAME_LIMIT = 127;

    // The most sub-folders that one memory card folder can have while the plan measures it. The measure keeps their
    // names, because it closes the folder before it goes into them.
    inline constexpr usize MAX_CARD_SUBFOLDERS = 64;

    // The deepest folder level of an item that an operation copies. The item itself is level 0.
    inline constexpr u32 MAX_TREE_DEPTH = 8;

    // The longest path that `Path` holds, in bytes.
    inline constexpr usize MAX_PATH_BYTES = 255;

    // The measure of an item and of the folders below it.
    struct TreeStats
    {
        u64 Bytes = 0;
        u32 Files = 0;
        u32 Folders = 0;
        u32 LongestName = 0;

        // The longest path below the item, in bytes, counted from the item. The item itself is 0.
        u32 LongestRelativePath = 0;
        u32 Depth = 0;

        // True if a memory card folder has more than `MAX_CARD_SUBFOLDERS` sub-folders. The other values are not
        // complete then.
        bool IsTooWide = false;
    };

    enum class Verdict : u8
    {
        OK,
        EXISTS,
        INSIDE_ITSELF,
        NAME_TOO_LONG,
        PATH_TOO_LONG,
        TOO_DEEP,
        TOO_WIDE,
        NAME_EMPTY,
        NAME_INVALID,
    };

    struct Placement
    {
        std::string_view ItemPath;
        std::string_view DestinationFolder;

        // The path that the item gets in the destination folder.
        std::string_view DestinationPath;
        bool HasDevice = false;
        DeviceId Device = DeviceId::MEMORY_CARD_1;

        // True if something has the destination path already.
        bool Exists = false;
    };

    // Decides if an item can go to its place. An existing name is never replaced.
    [[nodiscard]] Verdict JudgePlacement(const Placement& placement, const TreeStats& stats);

    // Decides if the folders below `itemPath` can be read or removed. A path that `Path` would cut, a tree that is
    // deeper than `MAX_TREE_DEPTH`, or a tree that is too wide, is not allowed.
    [[nodiscard]] Verdict JudgeSource(std::string_view itemPath, const TreeStats& stats);

    // The room on a memory card for `bytes` of file data in the tree of `stats`, in bytes. Each file takes whole 1 KiB
    // clusters. Each file and folder takes a 512-byte entry, and each folder has 2 entries of its own. The destination
    // folder can need 1 more cluster for the new entries.
    [[nodiscard]] u64 CardRoomNeeded(u64 bytes, const TreeStats& stats);

    // True if a copy wrote the files and bytes that the plan measured. A move removes its source only then.
    [[nodiscard]] bool IsCopyComplete(const TreeStats& planned, u32 copiedFiles, u64 copiedBytes);

    // True if a name can have this character on FAT and on a memory card: printable ASCII without `\ / : * ? " < > |`.
    [[nodiscard]] bool IsNameCharacterValid(char character);

    // Decides if `name` can name a new file or folder. `exists` is true if something has the name already. The checks
    // run in the order of the verdicts: empty, characters, end characters, length, exists.
    [[nodiscard]] Verdict JudgeName(std::string_view name, bool hasDevice, DeviceId device, bool exists);

    // The longest name in bytes that the device keeps.
    [[nodiscard]] usize NameLimitOf(bool hasDevice, DeviceId device);

    // The case of a letter makes no difference. A '/' at the end makes no difference, except in a device root.
    [[nodiscard]] bool IsSamePath(std::string_view left, std::string_view right);

    // True if `path` is `folder` or is below it.
    [[nodiscard]] bool IsInsidePath(std::string_view path, std::string_view folder);

    // The progress from 0 to 100. The result is 0 if `total` is 0.
    [[nodiscard]] u8 PercentOf(u64 done, u64 total);

    // True if a close of a file worked. The memory card driver returns a positive number from a close that worked, thus
    // only a negative `result` is an error.
    [[nodiscard]] bool IsCloseSuccessful(i32 result);

    // True if the device has room for `needed` bytes, or if the device cannot tell.
    [[nodiscard]] bool HasRoom(u64 needed, bool isFreeKnown, u64 free);

    // The free bytes that a safe replace of a file needs. The new file exists twice while the old file is removed, thus
    // the result is `newBytes` plus the growth of the file: 2 * `newBytes` - `oldBytes`, and not less than `newBytes`.
    [[nodiscard]] u64 ReplaceRoomNeeded(u64 newBytes, u64 oldBytes);

    [[nodiscard]] const char* DescribeVerdict(Verdict verdict);

    // A reason of two words at most for the result line, for example "Name exists".
    [[nodiscard]] const char* ShortVerdict(Verdict verdict);

    // The result line for items that an operation skipped, for example "2 skipped, Name exists". `first` is the verdict
    // of the first skipped item. The text is empty if `count` is 0.
    [[nodiscard]] Core::FixedString<48> DescribeSkips(u32 count, Verdict first);
}
