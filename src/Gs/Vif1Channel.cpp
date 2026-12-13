#include "Gs/Vif1Channel.h"

#include "Gs/GifChannel.h"
#include "Gs/Stall.h"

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
        volatile u32* const VIF1_ERR = reinterpret_cast<volatile u32*>(0x10003C20);

        // The DMA controller registers.
        volatile u32* const DMA_CTRL = reinterpret_cast<volatile u32*>(0x1000E000);
        volatile u32* const DMA_STAT = reinterpret_cast<volatile u32*>(0x1000E010);
        volatile u32* const DMA_PCR = reinterpret_cast<volatile u32*>(0x1000E020);
        volatile u32* const DMA_SQWC = reinterpret_cast<volatile u32*>(0x1000E030);
        volatile u32* const DMA_RBOR = reinterpret_cast<volatile u32*>(0x1000E040);
        volatile u32* const DMA_RBSR = reinterpret_cast<volatile u32*>(0x1000E050);
        volatile u32* const DMA_ENABLER = reinterpret_cast<volatile u32*>(0x1000F520);
        volatile u32* const DMA_ENABLEW = reinterpret_cast<volatile u32*>(0x1000F590);

        // From memory, chain mode, start.
        constexpr u32 CHCR_CHAIN_FROM_MEMORY = 1 << 0 | 1 << 2 | 1 << 8;
        constexpr u32 CHCR_START = 1 << 8;

        constexpr u32 FBRST_RESET = 1 << 0;
        constexpr u32 STAT_DECODE_STATE = 3;
        constexpr u32 STAT_FIFO_COUNT = 0x1F << 24;

        // The status bits of all channels except the three SIF channels (bits 5 to 7), and the same bits of the masks.
        constexpr u32 DMA_STAT_CLEAR = 0xFF1F;
        constexpr u32 DMA_CTRL_ENABLE = 1 << 0;
        constexpr u32 DMA_SUSPEND = 1 << 16;
        constexpr u32 PHYSICAL_ADDRESS_MASK = 0x0FFFFFFF;

        // The state that the SDK sets before it uses the GS (scr_printf.c, libgs dma.c). The loader of the program can
        // leave other values, and the first chain does not end with them. The SDK does not write VIF1_ERR: the value 0
        // is the reset value.
        void ResetDmaController()
        {
            *VIF1_CHCR = 0;
            *DMA_STAT = DMA_STAT_CLEAR;
            *DMA_STAT = *DMA_STAT & (DMA_STAT_CLEAR << 16);
            *DMA_CTRL = 0;
            *DMA_PCR = 0;
            *DMA_SQWC = 0;
            *DMA_RBOR = 0;
            *DMA_RBSR = 0;
            *DMA_ENABLEW = *DMA_ENABLER & ~DMA_SUSPEND;
            *DMA_CTRL = *DMA_CTRL | DMA_CTRL_ENABLE;
        }

        void WaitVif1CodesDone()
        {
            (void)WaitBounded("VIF1 codes", [] { return (*VIF1_STAT & (STAT_DECODE_STATE | STAT_FIFO_COUNT)) == 0; });
        }
    }

    void StartVif1()
    {
        ResetDmaController();
        ResetGifChannel();
        *VIF1_ERR = 0;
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
        (void)WaitBounded("VIF1 DMA", [] { return (*VIF1_CHCR & CHCR_START) == 0; });
    }

    void WaitFrameIdle()
    {
        WaitVif1DmaIdle();
        WaitVif1CodesDone();
        WaitGifIdle();
        WaitGifPathsIdle();
    }
}
