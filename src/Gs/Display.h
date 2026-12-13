#pragma once

#include "Core/Types.h"
#include "Gs/VideoMode.h"

namespace Gs
{
    class DrawList;

    // The size of the UI space. Each mode scales this space to its frame buffer.
    inline constexpr i32 FRAME_WIDTH = UI_WIDTH;
    inline constexpr i32 FRAME_HEIGHT = UI_HEIGHT;

    // The mode that the output uses now.
    [[nodiscard]] const VideoMode& ActiveMode();

    // Starts the video output in `id`: resets the GS, sets the mode, enables the output and fills both frame buffers with
    // black. The output is on before the first chain, thus a stall of the chain shows the colour of `ReportStall`.
    void StartDisplay(DrawList& list, VideoModeId id);

    // Changes the video output to `id` with the same steps as `StartDisplay`. No texture moves. Both frame buffers are
    // black after the call.
    void SwitchDisplay(DrawList& list, VideoModeId id);

    // Moves the picture on the screen by `steps` from the place that the mode and the console board give. A step moves
    // it by one output pixel across and one visible line down. The move stays for the next modes. A mode applies the
    // steps at the nearest limit of the mode, see `PictureLimitsOf`.
    void SetPicturePosition(PictureSteps steps);

    // The limits of the picture position in the active mode, with the offset of the console board.
    [[nodiscard]] PictureLimits ActivePictureLimits();

    // Fills both frame buffers with black and shows the first one.
    void ShowBlack(DrawList& list);

    // Fills all of the GS memory with black and turns the video output off. The next program turns it on again.
    void ClearForNextProgram(DrawList& list);

    // Turns the video output on again if the next program did not start.
    void ResumeOutput();

    // Returns the VRAM address of a frame buffer in the active mode, in pages of 8192 bytes.
    [[nodiscard]] u32 BufferPage(u32 index);

    void ShowBuffer(u32 index);
}
