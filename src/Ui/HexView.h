#pragma once

#include "Gs/DrawList.h"
#include "Platform/Pad.h"
#include "Storage/Path.h"
#include "Ui/ButtonStrip.h"
#include "Ui/Fonts.h"

#include <span>
#include <string_view>

namespace Ui
{
    // A read-only view of one file: 16 bytes in each row, with the offset, the hex bytes and the text.
    struct HexViewState
    {
        bool IsOpen = false;
        Storage::Path File;

        // The offset of the top row. It is a multiple of 16.
        u32 Top = 0;

        // The offset of the last read that the view asked for.
        u32 RequestedTop = 0;
    };

    // Opens the view on the file and asks the worker for its first bytes.
    void OpenHexView(HexViewState& state, std::string_view path);

    // Up and Down move one row. L2 and R2 move one page. Circle closes the view.
    void UpdateHexView(HexViewState& state, Platform::PadState pad);

    // Draws the title, the file information in the title row of the main area, and the rows below it.
    void DrawHexView(Gs::DrawList& list, const HexViewState& state, const Fonts& fonts);

    [[nodiscard]] Strip HexViewStrip();
} // namespace Ui
