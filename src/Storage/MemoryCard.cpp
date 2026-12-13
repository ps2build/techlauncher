#include "Storage/MemoryCard.h"

#include "Core/Log.h"

#include <libmc.h>

namespace Storage
{
    namespace
    {
        // A cluster of a PS2 memory card is two pages of 512 bytes.
        constexpr u32 CLUSTER_BYTES = 1024;

        // The results of `mcSync` after `mcGetInfo`: 0 is the same card, -1 is a new formatted card, -2 is a new card
        // that is not formatted. A smaller value is an access error.
        constexpr i32 RESULT_NEW_FORMATTED = -1;
        constexpr i32 RESULT_NEW_UNFORMATTED = -2;

        bool isStarted = false;
    }

    void StartMemoryCards()
    {
        if (isStarted) return;

        const i32 result = mcInit(MC_TYPE_MC);
        if (result < 0)
        {
            Core::Log("MemoryCard: Failed to start the library (%d)", static_cast<int>(result));
            return;
        }

        isStarted = true;
    }

    bool ReadCardInfo(const i32 port, CardInfo& info)
    {
        if (!isStarted) return false;

        int type = 0;
        int freeClusters = 0;
        int format = 0;
        int command = 0;
        int result = 0;

        if (mcGetInfo(port, 0, &type, &freeClusters, &format) < 0) return false;

        mcSync(MC_WAIT, &command, &result);
        if (result < RESULT_NEW_UNFORMATTED) return false;

        info.IsFormatted = type == MC_TYPE_PS2 && result >= RESULT_NEW_FORMATTED;
        info.FreeBytes = info.IsFormatted ? static_cast<u32>(freeClusters) * CLUSTER_BYTES : 0;
        return true;
    }
}
