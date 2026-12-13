#include "Ui/HelpRows.h"

#include <span>

namespace Ui
{
    namespace
    {
        constexpr HelpRow HOME_ROWS[] = {
            {"Left / Right", "Browse pins"},
            {"Cross", "Launch"},
            {"Triangle", "Options"},
            {"Square", "Move pin"},
        };

        constexpr HelpRow APPS_ROWS[] = {
            {"D-pad", "Move"},
            {"Cross", "Launch"},
            {"Triangle", "Options"},
        };

        constexpr HelpRow FILES_ROWS[] = {
            {"Up / Down", "Move"},
            {"Left / Right", "Device list or files"},
            {"Cross", "Open"},
            {"Circle", "Up one folder"},
            {"Square", "Mark"},
            {"Triangle", "Options"},
        };

        constexpr HelpRow SETTINGS_ROWS[] = {
            {"Up / Down", "Move"},
            {"Cross", "Open group, apply video mode"},
            {"Left / Right", "Change value"},
            {"Triangle", "Reset value"},
            {"Circle", "Back"},
        };

        constexpr HelpRow COMMON_ROWS[] = {
            {"L1 / R1", "Change section"},
            {"START", "Go to Home"},
            {"SELECT", "Show or close help"},
        };

        std::span<const HelpRow> ScreenRowsOf(const HelpPage page)
        {
            if (page == HelpPage::HOME) return HOME_ROWS;
            if (page == HelpPage::APPS) return APPS_ROWS;
            if (page == HelpPage::FILES) return FILES_ROWS;

            return page == HelpPage::SETTINGS ? std::span<const HelpRow>(SETTINGS_ROWS) : std::span<const HelpRow>();
        }

        static_assert(sizeof(FILES_ROWS) / sizeof(HelpRow) + sizeof(COMMON_ROWS) / sizeof(HelpRow) <= MAX_HELP_ROWS);
        static_assert(sizeof(SETTINGS_ROWS) / sizeof(HelpRow) + sizeof(COMMON_ROWS) / sizeof(HelpRow) <= MAX_HELP_ROWS);
    }

    usize HelpRowsOf(const HelpPage page, HelpRow (&rows)[MAX_HELP_ROWS])
    {
        usize count = 0;

        for (const HelpRow& row : ScreenRowsOf(page))
        {
            rows[count++] = row;
        }

        for (const HelpRow& row : COMMON_ROWS)
        {
            rows[count++] = row;
        }

        return count;
    }
}
