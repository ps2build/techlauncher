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
        const VideoMode* activeMode = &ModeOf(VideoModeId::HD_1080I);

        constexpr u64 CSR_RESET = 1 << 9;
        constexpr u64 MASK_ALL_INTERRUPTS = 0xFF00;

        // The GS reads each line of the buffer in each field, if the mode does not alternate the fields.
        constexpr s16 READ_EVERY_LINE = 1;
        constexpr s16 READ_FIELD_LINES = 0;

        void ApplyMode(const VideoMode& mode)
        {
            const s16 field = mode.AlternatesFields ? READ_FIELD_LINES : READ_EVERY_LINE;

            activeMode = &mode;
            SetGsCrt(mode.IsInterlaced ? 1 : 0, mode.CrtMode, field);

            *GS_REG_DISPLAY2 = GS_SET_DISPLAY(mode.DisplayX, mode.DisplayY, mode.MagH - 1, mode.MagV - 1,
                                              mode.DisplayWidth - 1, mode.DisplayHeight - 1);
            *GS_REG_BGCOLOR = GS_SET_BGCOLOR(0, 0, 0);
        }
    }

    const VideoMode& ActiveMode()
    {
        return *activeMode;
    }

    void StartDisplay(DrawList& list, const VideoModeId id)
    {
        *GS_REG_CSR = CSR_RESET;
        GsPutIMR(MASK_ALL_INTERRUPTS);

        ApplyMode(ModeOf(id));
        ShowBlack(list);

        *GS_REG_PMODE = GS_SET_PMODE(0, 1, 0, 1, 0, 0x80);
    }

    void SwitchDisplay(DrawList& list, const VideoModeId id)
    {
        WaitFrameIdle();
        ApplyMode(ModeOf(id));
        ShowBlack(list);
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

    u32 BufferPage(const u32 index)
    {
        return index * activeMode->PagesPerBuffer();
    }

    void ShowBuffer(const u32 index)
    {
        *GS_REG_DISPFB2 = GS_SET_DISPFB(BufferPage(index), activeMode->BufferPagesAcross(), GS_PSM_16S, 0, 0);
    }
}
