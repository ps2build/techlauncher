#include "Storage/ConsoleInfoText.h"

#include <cstdio>

namespace Storage
{
    namespace
    {
        constexpr usize VERSION_DIGITS = 4;
        constexpr usize DATE_DIGITS = 8;
        constexpr usize ROMVER_SIZE = VERSION_DIGITS + 2 + DATE_DIGITS;

        bool IsDigit(const char letter)
        {
            return letter >= '0' && letter <= '9';
        }

        bool AreDigits(const std::string_view text)
        {
            for (const char letter : text)
            {
                if (!IsDigit(letter)) return false;
            }

            return true;
        }

        std::string_view RegionOf(const char letter)
        {
            switch (letter)
            {
            case 'J':
                return "Japan";
            case 'A':
                return "USA";
            case 'E':
                return "Europe";
            case 'H':
                return "Asia";
            case 'C':
                return "China";
            default:
                return "Unknown";
            }
        }

        std::string_view KindOf(const char letter)
        {
            switch (letter)
            {
            case 'C':
                return "Console";
            case 'T':
                return "Tool";
            default:
                return "Unknown";
            }
        }

        // The text ends at the first character that is not a printable ASCII character.
        std::string_view FirstLine(const std::string_view text)
        {
            usize size = 0;
            while (size < text.size() && text[size] >= ' ' && text[size] <= '~')
            {
                size++;
            }

            return text.substr(0, size);
        }
    } // namespace

    bool ParseRomVersion(const std::string_view text, ConsoleInfo& info)
    {
        const std::string_view line = FirstLine(text);
        if (line.size() < ROMVER_SIZE) return false;

        const std::string_view version = line.substr(0, VERSION_DIGITS);
        const std::string_view date = line.substr(VERSION_DIGITS + 2, DATE_DIGITS);
        if (!AreDigits(version) || !AreDigits(date)) return false;

        const unsigned major = static_cast<unsigned>((version[0] - '0') * 10 + (version[1] - '0'));
        const unsigned minor = static_cast<unsigned>((version[2] - '0') * 10 + (version[3] - '0'));
        char versionText[8];
        std::snprintf(versionText, sizeof(versionText), "%u.%02u", major, minor);

        char dateText[12];
        std::snprintf(dateText, sizeof(dateText), "%.4s-%.2s-%.2s", date.data(), date.data() + 4, date.data() + 6);

        info.Version.Assign(versionText);
        info.Region = RegionOf(line[VERSION_DIGITS]);
        info.Kind = KindOf(line[VERSION_DIGITS + 1]);
        info.Date.Assign(dateText);
        info.Raw.Assign(line);
        return true;
    }
} // namespace Storage
