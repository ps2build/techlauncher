#include "Gs/GifChannel.h"

#include "Gs/Stall.h"

#include <kernel.h>

namespace Gs
{
    namespace
    {
        // GIF channel (DMA channel 2) registers.
        volatile u32* const GIF_CHCR = reinterpret_cast<volatile u32*>(0x1000A000);
        volatile u32* const GIF_TADR = reinterpret_cast<volatile u32*>(0x1000A030);
        volatile u32* const GIF_MADR = reinterpret_cast<volatile u32*>(0x1000A010);
        volatile u32* const GIF_QWC = reinterpret_cast<volatile u32*>(0x1000A020);

        volatile u32* const GIF_CTRL = reinterpret_cast<volatile u32*>(0x10003000);

        volatile u32* const GIF_STAT = reinterpret_cast<volatile u32*>(0x10003020);

        // The active path (bits 10 and 11) and the FIFO count (bits 24 to 28).
        constexpr u32 STAT_BUSY = 3 << 10 | 0x1F << 24;
        constexpr u32 CTRL_RESET = 1 << 0;
        constexpr u32 CHCR_FROM_MEMORY = 1 << 0;
        constexpr u32 CHCR_START = 1 << 8;
        constexpr u32 PHYSICAL_ADDRESS_MASK = 0x0FFFFFFF;
        constexpr u32 QWORD_SIZE = 16;
    }

    void SendToGif(const void* const data, const u32 qwordCount)
    {
        const u8* const bytes = static_cast<const u8*>(data);
        SyncDCache(const_cast<u8*>(bytes), const_cast<u8*>(bytes + qwordCount * QWORD_SIZE));

        WaitGifIdle();
        *GIF_MADR = reinterpret_cast<u32>(data) & PHYSICAL_ADDRESS_MASK;
        *GIF_QWC = qwordCount;
        *GIF_CHCR = CHCR_FROM_MEMORY | CHCR_START;
    }

    void WaitGifIdle()
    {
        (void)WaitBounded("GIF DMA", [] { return (*GIF_CHCR & CHCR_START) == 0; });
    }

    void WaitGifPathsIdle()
    {
        (void)WaitBounded("GIF paths", [] { return (*GIF_STAT & STAT_BUSY) == 0; });
    }

    void ResetGifChannel()
    {
        *GIF_CHCR = 0;
        *GIF_TADR = 0;
        *GIF_MADR = 0;
    }

    void ResetGif()
    {
        *GIF_CTRL = CTRL_RESET;
    }
}
