#include "Gs/Display.h"

#include "Core/Log.h"
#include "Gs/DrawList.h"
#include "Gs/Vif1Channel.h"

#include <algorithm>
#include <gs_privileged.h>
#include <gs_psm.h>
#include <kernel.h>
#include <syscallnr.h>

namespace Gs
{
    namespace
    {
        const VideoMode* activeMode = &ModeOf(DEFAULT_VIDEO_MODE);
        PictureSteps picture = {0, 0};

        constexpr u64 CSR_RESET = 1 << 9;
        constexpr u64 MASK_ALL_INTERRUPTS = 0xFF00;

        // The GS reads each line of the buffer in each field, if the mode does not alternate the fields.
        constexpr s16 READ_EVERY_LINE = 1;
        constexpr s16 READ_FIELD_LINES = 0;

        struct BoardOffset
        {
            i32 X = 0;
            i32 Y = 0;
        };

        BoardOffset activeBoard;

        // The console board gives an offset for the digital TV modes, if the kernel has the call (gsKit does the same).
        BoardOffset BoardOffsetOf(const VideoMode& mode)
        {
            BoardOffset offset;

            if (!mode.IsDigitalTv() || GetSyscallHandler(__NR__GetGsDxDyOffset) == nullptr) return offset;

            i32 width = 0;
            i32 height = 0;
            _GetGsDxDyOffset(mode.CrtMode, &offset.X, &offset.Y, &width, &height);
            return offset;
        }

        u64 DisplayValueOf(const VideoMode& mode, const BoardOffset& board)
        {
            const PictureSteps shift = DisplayUnitsOf(mode, ClampedSteps(mode, picture, {board.X, board.Y}));
            const i32 displayY = std::max(0, mode.DisplayY + board.Y + shift.Y);
            const i32 displayX = std::max(0, mode.DisplayX + board.X + shift.X);

            // An odd first line of an interlaced mode swaps the field order (gsKit clears the bit too).
            return GS_SET_DISPLAY(displayX, mode.IsInterlaced ? displayY & ~1 : displayY,
                                  mode.MagH - 1, mode.MagV - 1, mode.DisplayWidth - 1, mode.DisplayHeight - 1);
        }

        // Circuit 1 has the same rectangle as circuit 2, thus the background colour fills the whole picture.
        void WriteDisplay(const u64 display)
        {
            *GS_REG_DISPLAY1 = display;
            *GS_REG_DISPLAY2 = display;
        }

        void ResetGs()
        {
            *GS_REG_CSR = CSR_RESET;
            __asm__ volatile("sync.p; nop");
            *GS_REG_CSR = 0;
            GsPutIMR(MASK_ALL_INTERRUPTS);
        }

        void ApplyMode(const VideoMode& mode)
        {
            const s16 field = mode.AlternatesFields ? READ_FIELD_LINES : READ_EVERY_LINE;

            activeMode = &mode;
            activeBoard = BoardOffsetOf(mode);
            SetGsCrt(mode.IsInterlaced ? 1 : 0, mode.CrtMode, field);
            if (mode.WritesFrameMode) *GS_REG_SMODE2 = GS_SET_SMODE2(1, 1, 0);

            WriteDisplay(DisplayValueOf(mode, activeBoard));
            *GS_REG_BGCOLOR = GS_SET_BGCOLOR(0, 0, 0);
            ShowBuffer(0);
        }

        // The next program turns the output on again when it sets its own video mode.
        void DisableOutput()
        {
            *GS_REG_PMODE = GS_SET_PMODE(0, 0, 0, 0, 0, 0);
        }

        void EnableOutput()
        {
            *GS_REG_PMODE = GS_SET_PMODE(0, 1, 0, 1, 0, 0x80);
        }
    }

    const VideoMode& ActiveMode()
    {
        return *activeMode;
    }

    void SetPicturePosition(const PictureSteps steps)
    {
        if (steps == picture) return;

        picture = steps;

        const u64 display = DisplayValueOf(*activeMode, activeBoard);

        WriteDisplay(display);
        Core::Log("Display: Picture position %d,%d, display %llx", static_cast<int>(steps.X),
                  static_cast<int>(steps.Y), static_cast<unsigned long long>(display));
    }

    PictureLimits ActivePictureLimits()
    {
        return PictureLimitsOf(*activeMode, {activeBoard.X, activeBoard.Y});
    }

    void StartDisplay(DrawList& list, const VideoModeId id)
    {
        ResetGs();
        ApplyMode(ModeOf(id));
        EnableOutput();
        ShowBlack(list);
    }

    void SwitchDisplay(DrawList& list, const VideoModeId id)
    {
        WaitFrameIdle();
        StartDisplay(list, id);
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

    void ClearForNextProgram(DrawList& list)
    {
        list.Begin(0);
        list.ClearMemory();
        list.Submit();

        WaitFrameIdle();
        ShowBuffer(0);
        DisableOutput();
    }

    void ResumeOutput()
    {
        EnableOutput();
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
