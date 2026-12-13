#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Launch
{
    inline constexpr u32 MAX_LAUNCH_ARGS = 12;
    inline constexpr u32 MAX_LAUNCH_ARG_LENGTH = 255;

    enum class LaunchArgsResult : u8
    {
        OK,
        TOO_MANY,
        TOO_LONG,
        BAD_CHARACTER,

        // The path and the arguments do not fit in the payload of the loader.
        TOO_BIG,
    };

    // The payload of the ELF loader holds the path and the arguments, each with its 0 character.
    inline constexpr usize LOADER_PAYLOAD_SIZE = 256;

    // The arguments of a program, without the path of the program. The object cannot be copied: `Pointers` points into
    // `Text`.
    struct LaunchArgs
    {
        LaunchArgs() = default;
        LaunchArgs(const LaunchArgs&) = delete;
        LaunchArgs& operator=(const LaunchArgs&) = delete;

        u32 Count = 0;
        char Text[MAX_LAUNCH_ARGS][MAX_LAUNCH_ARG_LENGTH + 1] = {};
        char* Pointers[MAX_LAUNCH_ARGS] = {};
    };

    // Reads one argument for each line. A line ends with "\n" or "\r\n". An empty line is skipped. If the result is not
    // OK, `args` has no arguments.
    [[nodiscard]] LaunchArgsResult ParseLaunchArgs(std::string_view text, LaunchArgs& args);

    void ClearLaunchArgs(LaunchArgs& args);

    // `TOO_BIG` if the path of `pathLength` characters and the arguments are more than `LOADER_PAYLOAD_SIZE` bytes.
    // The loader returns an error for them, after the launcher stopped its services.
    [[nodiscard]] LaunchArgsResult CheckLoaderPayload(usize pathLength, const LaunchArgs& args);

    [[nodiscard]] const char* DescribeLaunchArgsResult(LaunchArgsResult result);

    // The maximum size of an argument file that `ReadLaunchArgs` accepts.
    inline constexpr usize MAX_LAUNCH_ARGS_FILE_SIZE = 4096;

    // Reads the file "<path>.arg" beside the program. A file that does not exist, or that is not valid, gives no
    // arguments, and so does a file whose arguments and path do not fit in the loader. The program starts without
    // arguments then, and the log has the reason. The worker is paused or the worker thread calls this function.
    void ReadLaunchArgs(const char* path, LaunchArgs& args);
}
