#include "Platform/IopFile.h"

// The calls of the IOP do not use a file descriptor of the C library, thus they are safe here.
#define NEWLIB_PORT_AWARE
#include <fileio.h>
#include <iox_stat.h>

#include <cstring>

namespace Platform
{
    namespace
    {
        // The IOP writes the result by DMA, thus the buffers own whole cache lines.
        struct alignas(64) AlignedStat
        {
            io_stat_t Stat;
        };

        // The buffer holds the larger layout in each case, because the IOP writes the layout of the driver.
        union alignas(64) DirentBuffer
        {
            io_dirent_t Basic;
            iox_dirent_t Extended;
        };

        template <typename Stat>
        IopStat ToIopStat(const Stat& stat)
        {
            IopStat result;
            result.Mode = stat.mode;
            result.Size = (static_cast<u64>(stat.hisize) << 32) | stat.size;
            std::memcpy(result.Modified, stat.mtime, sizeof(result.Modified));

            return result;
        }

        void CopyName(const char* const name, IopEntry& entry)
        {
            std::strncpy(entry.Name, name, sizeof(entry.Name) - 1);
            entry.Name[sizeof(entry.Name) - 1] = 0;
        }
    }

    bool ReadIopStat(const char* const path, IopStat& stat)
    {
        AlignedStat aligned = {};
        if (fioGetstat(path, &aligned.Stat) < 0) return false;

        stat = ToIopStat(aligned.Stat);
        return true;
    }

    bool OpenIopFolder(const char* const path, const IopFolderLayout layout, IopFolder& folder)
    {
        const i32 handle = fioDopen(path);
        if (handle < 0) return false;

        folder.Handle = handle;
        folder.Layout = layout;
        return true;
    }

    IopReadResult ReadIopFolder(const IopFolder& folder, IopEntry& entry)
    {
        static DirentBuffer buffer;
        std::memset(&buffer, 0, sizeof(buffer));

        const i32 result = fioDread(folder.Handle, &buffer.Basic);
        if (result < 0) return IopReadResult::FAILED;
        if (result == 0) return IopReadResult::END;

        if (folder.Layout == IopFolderLayout::EXTENDED)
        {
            entry.Stat = ToIopStat(buffer.Extended.stat);
            CopyName(buffer.Extended.name, entry);
        }
        else
        {
            entry.Stat = ToIopStat(buffer.Basic.stat);
            CopyName(buffer.Basic.name, entry);
        }

        return IopReadResult::ENTRY;
    }

    void CloseIopFolder(IopFolder& folder)
    {
        if (folder.Handle < 0) return;

        (void)fioDclose(folder.Handle);
        folder.Handle = -1;
    }
}
