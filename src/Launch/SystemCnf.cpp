#include "Launch/SystemCnf.h"

namespace Launch
{
    namespace
    {
        constexpr std::string_view SPACES = " \t\r";

        std::string_view Trim(const std::string_view text)
        {
            const usize first = text.find_first_not_of(SPACES);
            if (first == std::string_view::npos) return {};

            return text.substr(first, text.find_last_not_of(SPACES) - first + 1);
        }

        bool IsSameKey(const std::string_view key, const std::string_view wanted)
        {
            if (key.size() != wanted.size()) return false;

            for (usize i = 0; i < key.size(); i++)
            {
                const char upper = (key[i] >= 'a' && key[i] <= 'z') ? static_cast<char>(key[i] - 'a' + 'A') : key[i];
                if (upper != wanted[i]) return false;
            }

            return true;
        }

        // The value of the first line with the key `wanted`, or an empty view.
        std::string_view ValueOf(std::string_view text, const std::string_view wanted)
        {
            while (!text.empty())
            {
                const usize end = text.find('\n');
                const std::string_view line = text.substr(0, end);
                text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);

                const usize equals = line.find('=');
                if (equals == std::string_view::npos) continue;
                if (IsSameKey(Trim(line.substr(0, equals)), wanted)) return Trim(line.substr(equals + 1));
            }

            return {};
        }

        DiscBoot MakeBoot(const DiscBootKind kind, const std::string_view program)
        {
            DiscBoot boot;
            if (program.empty()) return boot;

            boot.Program.Assign(program);
            if (!boot.Program.IsCut()) boot.Kind = kind;

            return boot;
        }
    }

    DiscBoot ParseSystemCnf(const std::string_view text)
    {
        const std::string_view ps2 = ValueOf(text, "BOOT2");
        if (!ps2.empty()) return MakeBoot(DiscBootKind::PS2, ps2);

        return MakeBoot(DiscBootKind::PS1, ValueOf(text, "BOOT"));
    }
}
