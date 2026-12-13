#include "Storage/TransferRules.h"

#include <cstdio>

namespace Storage
{
    namespace
    {
        char LowerOf(const char character)
        {
            return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
        }

        bool IsSameText(const std::string_view left, const std::string_view right)
        {
            if (left.size() != right.size()) return false;

            for (usize i = 0; i < left.size(); i++)
            {
                if (LowerOf(left[i]) != LowerOf(right[i])) return false;
            }

            return true;
        }

        std::string_view WithoutEndSlash(const std::string_view path)
        {
            if (!path.ends_with('/') || path.ends_with(":/")) return path;

            return path.substr(0, path.size() - 1);
        }
    }

    bool IsSamePath(const std::string_view left, const std::string_view right)
    {
        return IsSameText(WithoutEndSlash(left), WithoutEndSlash(right));
    }

    bool IsInsidePath(const std::string_view path, const std::string_view folder)
    {
        const std::string_view inner = WithoutEndSlash(path);
        const std::string_view outer = WithoutEndSlash(folder);

        if (inner.size() < outer.size()) return false;
        if (!IsSameText(inner.substr(0, outer.size()), outer)) return false;

        return inner.size() == outer.size() || outer.ends_with('/') || inner[outer.size()] == '/';
    }

    usize NameLimitOf(const bool hasDevice, const DeviceId device)
    {
        const bool isMemoryCard = device == DeviceId::MEMORY_CARD_1 || device == DeviceId::MEMORY_CARD_2;

        return hasDevice && isMemoryCard ? MEMORY_CARD_NAME_LIMIT : LISTED_NAME_LIMIT;
    }

    bool IsNameCharacterValid(const char character)
    {
        if (character < ' ' || character > '~') return false;

        return std::string_view("\\/:*?\"<>|").find(character) == std::string_view::npos;
    }

    Verdict JudgeName(const std::string_view name, const bool hasDevice, const DeviceId device, const bool exists)
    {
        if (name.empty()) return Verdict::NAME_EMPTY;

        for (const char character : name)
        {
            if (!IsNameCharacterValid(character)) return Verdict::NAME_INVALID;
        }

        if (name.back() == '.' || name.back() == ' ' || name.front() == ' ') return Verdict::NAME_INVALID;
        if (name.size() > NameLimitOf(hasDevice, device)) return Verdict::NAME_TOO_LONG;

        return exists ? Verdict::EXISTS : Verdict::OK;
    }

    Verdict JudgePlacement(const Placement& placement, const TreeStats& stats)
    {
        if (IsInsidePath(placement.DestinationFolder, placement.ItemPath)) return Verdict::INSIDE_ITSELF;
        if (placement.Exists) return Verdict::EXISTS;
        if (stats.LongestName > NameLimitOf(placement.HasDevice, placement.Device)) return Verdict::NAME_TOO_LONG;
        if (stats.Depth > MAX_TREE_DEPTH) return Verdict::TOO_DEEP;

        if (placement.DestinationPath.size() + stats.LongestRelativePath > MAX_PATH_BYTES)
        {
            return Verdict::PATH_TOO_LONG;
        }

        return Verdict::OK;
    }

    Verdict JudgeSource(const std::string_view itemPath, const TreeStats& stats)
    {
        if (stats.IsTooWide) return Verdict::TOO_WIDE;
        if (stats.Depth > MAX_TREE_DEPTH) return Verdict::TOO_DEEP;
        if (itemPath.size() + stats.LongestRelativePath > MAX_PATH_BYTES) return Verdict::PATH_TOO_LONG;

        return Verdict::OK;
    }

    u64 CardRoomNeeded(const u64 bytes, const TreeStats& stats)
    {
        constexpr u64 CLUSTER_BYTES = 1024;
        constexpr u64 ENTRY_BYTES = 512;

        const u64 clusterSlack = static_cast<u64>(stats.Files) * (CLUSTER_BYTES - 1);
        const u64 entries = static_cast<u64>(stats.Files) + static_cast<u64>(stats.Folders) * 3;
        return bytes + clusterSlack + entries * ENTRY_BYTES + CLUSTER_BYTES;
    }

    bool IsCopyComplete(const TreeStats& planned, const u32 copiedFiles, const u64 copiedBytes)
    {
        return planned.Files == copiedFiles && planned.Bytes == copiedBytes;
    }

    u8 PercentOf(const u64 done, const u64 total)
    {
        if (total == 0) return 0;
        if (done >= total) return 100;

        return static_cast<u8>(done * 100 / total);
    }

    bool IsCloseSuccessful(const i32 result)
    {
        return result >= 0;
    }

    bool HasRoom(const u64 needed, const bool isFreeKnown, const u64 free)
    {
        return !isFreeKnown || needed <= free;
    }

    u64 ReplaceRoomNeeded(const u64 newBytes, const u64 oldBytes)
    {
        return newBytes + (newBytes > oldBytes ? newBytes - oldBytes : 0);
    }

    const char* DescribeVerdict(const Verdict verdict)
    {
        switch (verdict)
        {
            case Verdict::OK: return "ok";
            case Verdict::EXISTS: return "the name exists in the destination";
            case Verdict::INSIDE_ITSELF: return "the destination is inside the item";
            case Verdict::NAME_TOO_LONG: return "a name is too long for the device";
            case Verdict::PATH_TOO_LONG: return "the path is too long";
            case Verdict::TOO_DEEP: return "the folders are too deep";
            case Verdict::TOO_WIDE: return "a memory card folder has too many sub-folders";
            case Verdict::NAME_EMPTY: return "the name is empty";
            case Verdict::NAME_INVALID: return "the name has a character that the device does not keep";
        }

        return "unknown";
    }

    const char* ShortVerdict(const Verdict verdict)
    {
        switch (verdict)
        {
            case Verdict::OK: return "";
            case Verdict::EXISTS: return "Name exists";
            case Verdict::INSIDE_ITSELF: return "Inside itself";
            case Verdict::NAME_TOO_LONG: return "Name too long";
            case Verdict::PATH_TOO_LONG: return "Path too long";
            case Verdict::TOO_DEEP: return "Too deep";
            case Verdict::TOO_WIDE: return "Too many folders";
            case Verdict::NAME_EMPTY: return "Name empty";
            case Verdict::NAME_INVALID: return "Name not valid";
        }

        return "";
    }

    Core::FixedString<48> DescribeSkips(const u32 count, const Verdict first)
    {
        Core::FixedString<48> text;
        if (count == 0) return text;

        char digits[16];
        std::snprintf(digits, sizeof(digits), "%u", static_cast<unsigned>(count));

        text.Append(digits);
        text.Append(" skipped, ");
        text.Append(ShortVerdict(first));
        return text;
    }
}
