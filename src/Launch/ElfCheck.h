#pragma once

#include "Core/Types.h"

namespace Launch
{
    enum class ElfCheckResult : u8
    {
        OK,
        FILE_MISSING,
        FILE_EMPTY,
        FILE_UNREADABLE,
        HEADERS_TRUNCATED,
        NOT_ELF,
        NOT_32_BIT,
        NOT_LITTLE_ENDIAN,
        NOT_EXECUTABLE,
        NOT_MIPS,
        BAD_SEGMENT_HEADER_SIZE,
        BAD_SEGMENT_COUNT,
        NO_LOAD_SEGMENT,
        SEGMENT_OUTSIDE_FILE,
        SEGMENT_OUTSIDE_MEMORY,
        ENTRY_OUTSIDE_SEGMENTS,

        // The disc has no SYSTEM.CNF, or the file names no program.
        NO_DISC_PROGRAM,
    };

    // Reads the file headers and tests that the loader can start the program. Reads no segment data.
    [[nodiscard]] ElfCheckResult CheckElf(const char* path);

    [[nodiscard]] const char* DescribeElfCheck(ElfCheckResult result);
}
