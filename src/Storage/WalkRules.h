#pragma once

#include <string_view>

namespace Storage
{
    // True if the walk does not open the folder `name`. `depth` is the depth of the folder that contains it. The case of
    // a letter makes no difference. The folders of the operating systems and trash are skipped at every depth. The
    // folders of OPL are skipped only in the device root, which is depth 0.
    [[nodiscard]] bool IsSkippedFolder(std::string_view name, unsigned depth);

    // The folders that the walk opens first in a device root.
    inline constexpr std::string_view PRIORITY_FOLDERS[] = {"APPS", "BOOT"};

    // True if the two names are the same. The case of a letter makes no difference.
    [[nodiscard]] bool IsSameName(std::string_view left, std::string_view right);
}
