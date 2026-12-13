#include "Storage/HostStamp.h"

// The stat call of the IOP does not use a file descriptor of the C library, thus it is safe here.
#define NEWLIB_PORT_AWARE
#include <fileio.h>

#include <cstring>

namespace Storage
{
    namespace
    {
        // The IOP writes the result by DMA, thus the buffer owns whole cache lines.
        struct alignas(64) AlignedStat
        {
            io_stat_t Stat;
        };
    }

    bool ReadHostStamp(const char* const path, Stamp& stamp)
    {
        AlignedStat aligned = {};

        if (fioGetstat(path, &aligned.Stat) < 0) return false;

        u8 field[8];
        std::memcpy(field, aligned.Stat.mtime, sizeof(field));

        stamp = ReadStamp(field);
        return IsValidStamp(stamp);
    }
}
