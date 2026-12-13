#include "Storage/EntryOrder.h"

#include "Storage/FileName.h"

namespace Storage
{
    namespace
    {
        // Year, month and day in one number that grows with the date.
        u32 DateKeyOf(const Entry& entry)
        {
            return (static_cast<u32>(entry.Year) << 9) | (static_cast<u32>(entry.Month) << 5) | entry.Day;
        }

        // Returns 0 if both entries are equal in the date order.
        int CompareDates(const Entry& left, const Entry& right)
        {
            const bool hasLeft = left.Year != 0;
            const bool hasRight = right.Year != 0;

            if (hasLeft != hasRight) return hasLeft ? -1 : 1;
            if (!hasLeft) return 0;

            const u32 leftKey = DateKeyOf(left);
            const u32 rightKey = DateKeyOf(right);

            if (leftKey == rightKey) return 0;

            return leftKey > rightKey ? -1 : 1;
        }

        int CompareSizes(const Entry& left, const Entry& right)
        {
            if (left.IsDirectory || left.Size == right.Size) return 0;

            return left.Size > right.Size ? -1 : 1;
        }

        int CompareByMode(const SortMode mode, const Entry& left, const std::string_view leftTitle, const Entry& right,
                          const std::string_view rightTitle)
        {
            if (mode == SortMode::CHANGED) return CompareDates(left, right);
            if (mode == SortMode::SIZE) return CompareSizes(left, right);
            if (mode == SortMode::TITLE) return CompareNames(leftTitle, rightTitle);

            return 0;
        }
    }

    bool EntryComesBefore(const SortMode mode, const Entry& left, const std::string_view leftTitle, const Entry& right,
                          const std::string_view rightTitle)
    {
        if (left.IsDirectory != right.IsDirectory) return left.IsDirectory;

        const int order = CompareByMode(mode, left, leftTitle, right, rightTitle);
        if (order != 0) return order < 0;

        return CompareNames(left.Name.View(), right.Name.View()) < 0;
    }
}
