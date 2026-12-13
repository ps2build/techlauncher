#include "Storage/WalkRules.h"

#include "Storage/FileName.h"

namespace Storage
{
    namespace
    {
        constexpr std::string_view EVERY_DEPTH[] = {
            "System Volume Information", "$RECYCLE.BIN", ".Trashes", ".Spotlight-V100", ".fseventsd",
        };

        constexpr std::string_view TRASH_PREFIX = ".Trash-";

        constexpr std::string_view ROOT_ONLY[] = {"DVD", "CD", "ART", "CFG", "CHT", "VMC", "THM", "LNG"};

        bool StartsWithName(const std::string_view name, const std::string_view prefix)
        {
            return name.size() >= prefix.size() && IsSameName(name.substr(0, prefix.size()), prefix);
        }
    }

    bool IsSameName(const std::string_view left, const std::string_view right)
    {
        return left.size() == right.size() && CompareNames(left, right) == 0;
    }

    bool IsSkippedFolder(const std::string_view name, const unsigned depth)
    {
        for (const std::string_view skipped : EVERY_DEPTH)
        {
            if (IsSameName(name, skipped)) return true;
        }

        if (StartsWithName(name, TRASH_PREFIX)) return true;
        if (depth != 0) return false;

        for (const std::string_view skipped : ROOT_ONLY)
        {
            if (IsSameName(name, skipped)) return true;
        }

        return false;
    }
}
