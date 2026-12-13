#include "Gs/Stall.h"

#include "Core/Log.h"

#include <gs_privileged.h>

namespace Gs
{
    namespace
    {
        volatile u32* const VIF1_STAT = reinterpret_cast<volatile u32*>(0x10003C00);
        volatile u32* const VIF1_FBRST = reinterpret_cast<volatile u32*>(0x10003C10);
        volatile u32* const GIF_CTRL = reinterpret_cast<volatile u32*>(0x10003000);
        volatile u32* const GIF_STAT = reinterpret_cast<volatile u32*>(0x10003020);
        volatile u32* const VIF1_CHCR = reinterpret_cast<volatile u32*>(0x10009000);
        volatile u32* const GIF_CHCR = reinterpret_cast<volatile u32*>(0x1000A000);

        constexpr u32 FBRST_RESET = 1 << 0;
        constexpr u32 CTRL_RESET = 1 << 0;

        bool isStalled = false;

        // Magenta. No other state of the launcher shows it.
        void ShowStallColour()
        {
            *GS_REG_BGCOLOR = GS_SET_BGCOLOR(255, 0, 255);
            *GS_REG_PMODE = GS_SET_PMODE(1, 1, 1, 1, 1, 0);
        }

        // The channels must take new chains after a stall.
        void ResetChannels()
        {
            *VIF1_CHCR = 0;
            *GIF_CHCR = 0;
            *VIF1_FBRST = FBRST_RESET;
            *GIF_CTRL = CTRL_RESET;
        }
    }

    u32 StallLimitMilliseconds()
    {
        return isStalled ? STALL_REPEAT_LIMIT_MILLISECONDS : STALL_LIMIT_MILLISECONDS;
    }

    void ReportStall(const char* const place)
    {
        Core::Log("Gs: Stall in %s: VIF1_STAT %08x D1_CHCR %08x GIF_STAT %08x D2_CHCR %08x. The stall colour stays until "
                  "the next mode change.",
                  place, static_cast<unsigned>(*VIF1_STAT), static_cast<unsigned>(*VIF1_CHCR),
                  static_cast<unsigned>(*GIF_STAT), static_cast<unsigned>(*GIF_CHCR));

        isStalled = true;
        ResetChannels();
        ShowStallColour();
    }
}
