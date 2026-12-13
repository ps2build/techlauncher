#include "Gs/Vif1Channel.h"

#include "Gs/GifChannel.h"

namespace Gs
{
    namespace
    {
        // The DMA channel 1 registers.
        volatile u32* const VIF1_CHCR = reinterpret_cast<volatile u32*>(0x10009000);
        volatile u32* const VIF1_QWC = reinterpret_cast<volatile u32*>(0x10009020);
        volatile u32* const VIF1_TADR = reinterpret_cast<volatile u32*>(0x10009030);

        volatile u32* const VIF1_STAT = reinterpret_cast<volatile u32*>(0x10003C00);
        volatile u32* const VIF1_FBRST = reinterpret_cast<volatile u32*>(0x10003C10);

        // From memory, chain mode, start.
        constexpr u32 CHCR_CHAIN_FROM_MEMORY = 1 << 0 | 1 << 2 | 1 << 8;
        constexpr u32 CHCR_START = 1 << 8;

        constexpr u32 FBRST_RESET = 1 << 0;
        constexpr u32 STAT_DECODE_STATE = 3;
        constexpr u32 PHYSICAL_ADDRESS_MASK = 0x0FFFFFFF;

        void WaitVif1CodesDone()
        {
            while ((*VIF1_STAT & STAT_DECODE_STATE) != 0)
            {
            }
        }
    }

    void StartVif1()
    {
        *VIF1_FBRST = FBRST_RESET;
        ResetGif();
    }

    void SendVif1Chain(const void* const chain)
    {
        *VIF1_QWC = 0;
        *VIF1_TADR = reinterpret_cast<u32>(chain) & PHYSICAL_ADDRESS_MASK;

        // The registers must be written before the channel starts.
        __asm__ volatile("sync.l" ::: "memory");
        *VIF1_CHCR = CHCR_CHAIN_FROM_MEMORY;
    }

    void WaitVif1DmaIdle()
    {
        while ((*VIF1_CHCR & CHCR_START) != 0)
        {
        }
    }

    void WaitFrameIdle()
    {
        WaitVif1DmaIdle();
        WaitVif1CodesDone();
        WaitGifIdle();
    }
}
