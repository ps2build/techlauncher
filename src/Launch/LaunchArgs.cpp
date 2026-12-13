#include "Launch/LaunchArgs.h"

#include <cstring>

namespace Launch
{
    namespace
    {
        std::string_view StripLineEnd(std::string_view line)
        {
            if (line.ends_with('\r')) line.remove_suffix(1);

            return line;
        }

        LaunchArgsResult AddArgument(const std::string_view line, LaunchArgs& args)
        {
            if (args.Count == MAX_LAUNCH_ARGS) return LaunchArgsResult::TOO_MANY;
            if (line.size() > MAX_LAUNCH_ARG_LENGTH) return LaunchArgsResult::TOO_LONG;
            if (line.find('\0') != std::string_view::npos) return LaunchArgsResult::BAD_CHARACTER;

            std::memcpy(args.Text[args.Count], line.data(), line.size());
            args.Text[args.Count][line.size()] = 0;
            args.Pointers[args.Count] = args.Text[args.Count];
            args.Count++;

            return LaunchArgsResult::OK;
        }
    }

    void ClearLaunchArgs(LaunchArgs& args)
    {
        args.Count = 0;
        for (usize i = 0; i < MAX_LAUNCH_ARGS; i++) args.Pointers[i] = nullptr;
    }

    LaunchArgsResult CheckLoaderPayload(const usize pathLength, const LaunchArgs& args)
    {
        usize size = pathLength + 1;

        for (u32 i = 0; i < args.Count; i++)
        {
            size += std::strlen(args.Text[i]) + 1;
        }

        return size > LOADER_PAYLOAD_SIZE ? LaunchArgsResult::TOO_BIG : LaunchArgsResult::OK;
    }

    LaunchArgsResult ParseLaunchArgs(const std::string_view text, LaunchArgs& args)
    {
        ClearLaunchArgs(args);

        usize start = 0;
        while (start < text.size())
        {
            const usize end = text.find('\n', start);
            const usize stop = end == std::string_view::npos ? text.size() : end;
            const std::string_view line = StripLineEnd(text.substr(start, stop - start));
            start = stop + 1;

            if (line.empty()) continue;

            const LaunchArgsResult result = AddArgument(line, args);
            if (result == LaunchArgsResult::OK) continue;

            ClearLaunchArgs(args);
            return result;
        }

        return LaunchArgsResult::OK;
    }

    const char* DescribeLaunchArgsResult(const LaunchArgsResult result)
    {
        switch (result)
        {
        case LaunchArgsResult::OK: return "ok";
        case LaunchArgsResult::TOO_MANY: return "more than 12 arguments";
        case LaunchArgsResult::TOO_LONG: return "an argument is longer than 255 characters";
        case LaunchArgsResult::BAD_CHARACTER: return "an argument has a 0 character";
        case LaunchArgsResult::TOO_BIG: return "the path and the arguments are longer than 256 bytes";
        }

        return "unknown";
    }
}
