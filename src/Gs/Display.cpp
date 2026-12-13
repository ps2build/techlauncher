#include "Gs/Display.h"

#include "Gs/DrawList.h"
#include "Gs/Vif1Channel.h"

#include <gs_privileged.h>
#include <gs_psm.h>
#include <kernel.h>

namespace Gs
{
    namespace
    {
        constexpr u32 FRAME_BUFFER_WIDTH = FRAME_WIDTH / 64;

        constexpr s16 MODE_1080I = 0x51;
        constexpr s16 INTERLACED = 1;

        // The GS reads each frame line for each field. A 540-line buffer fills the 1080i picture.
        constexpr s16 READ_EVERY_LINE = 1;

        // TODO: These values come from the SDK video mode table. Make sure that they are correct on a console.
        constexpr u32 DISPLAY_X = 300;
        constexpr u32 DISPLAY_Y = 120;
        constexpr u32 DISPLAY_WIDTH = 1920;
        constexpr u32 MAGNIFY_X = DISPLAY_WIDTH / FRAME_WIDTH;

        constexpr u64 CSR_RESET = 1 << 9;
        constexpr u64 MASK_ALL_INTERRUPTS = 0xFF00;
    }

    void StartDisplay(DrawList& list)
    {
        *GS_REG_CSR = CSR_RESET;
        GsPutIMR(MASK_ALL_INTERRUPTS);
        SetGsCrt(INTERLACED, MODE_1080I, READ_EVERY_LINE);

        *GS_REG_DISPLAY2 = GS_SET_DISPLAY(DISPLAY_X, DISPLAY_Y, MAGNIFY_X - 1, 0, DISPLAY_WIDTH - 1, FRAME_HEIGHT - 1);
        *GS_REG_BGCOLOR = GS_SET_BGCOLOR(0, 0, 0);
        ShowBlack(list);

        *GS_REG_PMODE = GS_SET_PMODE(0, 1, 0, 1, 0, 0x80);
    }

    void ShowBlack(DrawList& list)
    {
        for (u32 buffer = 0; buffer < BUFFER_COUNT; buffer++)
        {
            list.Begin(buffer);
            list.FillRect({0, 0, FRAME_WIDTH, FRAME_HEIGHT}, {0, 0, 0});
            list.Submit();
        }

        WaitFrameIdle();
        ShowBuffer(0);
    }

    void ShowBuffer(const u32 index)
    {
        *GS_REG_DISPFB2 = GS_SET_DISPFB(BufferPage(index), FRAME_BUFFER_WIDTH, GS_PSM_16S, 0, 0);
    }
}
