#pragma once

#include "Core/Types.h"

namespace Gs
{
    class DrawList;

    // The frame is 960x540. The 1080i output shows each frame line in both fields at twice the width.
    inline constexpr i32 FRAME_WIDTH = 960;
    inline constexpr i32 FRAME_HEIGHT = 540;
    inline constexpr u32 BUFFER_COUNT = 2;

    // The 1080i mode shows 59.94 fields in one second.
    inline constexpr float FIELDS_PER_SECOND = 59.94f;

    // A 16-bit page is 64x64 pixels: 15 pages across, 9 pages down.
    inline constexpr u32 PAGES_PER_BUFFER = 15 * 9;

    // Starts the video output. Both frame buffers are black before the output starts, thus the first picture is black.
    void StartDisplay(DrawList& list);

    // Fills both frame buffers with black and shows the first one.
    void ShowBlack(DrawList& list);

    // Returns the VRAM address of a frame buffer, in pages of 8192 bytes.
    [[nodiscard]] constexpr u32 BufferPage(const u32 index)
    {
        return index * PAGES_PER_BUFFER;
    }

    void ShowBuffer(u32 index);
}
