#include "Ui/HexView.h"

#include "Core/ByteSize.h"
#include "Storage/HexRead.h"
#include "Ui/HexViewText.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <algorithm>
#include <cstdio>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"O", "Back"},
        };

        constexpr std::string_view MOVE_BUTTONS[] = {"Up", "Down"};
        constexpr std::string_view PAGE_BUTTONS[] = {"L2", "R2"};
        constexpr BadgeHint PAGE_HINT[] = {{PAGE_BUTTONS, "Page"}};

        constexpr i32 LEFT = Layout::MAIN_LEFT;
        constexpr i32 RIGHT = Layout::SAFE_RIGHT;

        // The title has a box of 44 pixels, like the title of the other screens of the main area.
        constexpr i32 TITLE_HEIGHT = 44;
        constexpr i32 TITLE_CENTRE = Layout::CONTENT_TOP + TITLE_HEIGHT - 12;
        constexpr i32 NAME_X = LEFT + 200;
        constexpr i32 NAME_GAP = 16;

        constexpr i32 HEADER_HEIGHT = 18;
        constexpr i32 HEADER_CENTRE = Layout::CONTENT_TOP + TITLE_HEIGHT + 8 + HEADER_HEIGHT / 2;
        constexpr i32 ROWS_TOP = HEADER_CENTRE + HEADER_HEIGHT / 2;
        constexpr i32 ROW_HEIGHT = 18;
        constexpr i32 VISIBLE_ROWS = (Layout::CONTENT_BOTTOM - ROWS_TOP) / ROW_HEIGHT;

        // The columns, from the left edge of the main area. The bytes are in groups of 4.
        constexpr i32 ROW_PADDING = 11;
        constexpr i32 OFFSET_X = LEFT + ROW_PADDING;
        constexpr i32 GROUP_X = OFFSET_X + 92;
        constexpr i32 GROUP_PITCH = 96;
        constexpr i32 GROUP_COUNT = static_cast<i32>(Storage::HEX_ROW_BYTES / HEX_GROUP_BYTES);
        constexpr i32 ASCII_X = GROUP_X + GROUP_COUNT * GROUP_PITCH + 14;

        // Up and Down move one row. L2 and R2 move one page.
        i32 RowsMoved(const Platform::PadState pad)
        {
            i32 rows = 0;

            if (pad.DidRepeat(Platform::Button::UP)) rows -= 1;
            if (pad.DidRepeat(Platform::Button::DOWN)) rows += 1;
            if (pad.DidRepeat(Platform::Button::L2)) rows -= VISIBLE_ROWS;
            if (pad.DidRepeat(Platform::Button::R2)) rows += VISIBLE_ROWS;

            return rows;
        }

        void AskForBytes(HexViewState& state)
        {
            const Storage::HexData& data = Storage::CurrentHexData();
            const bool isCovered = data.IsRead && Storage::HexWindowCovers(data.Offset, data.Length, state.Top,
                                                                           VISIBLE_ROWS, data.FileSize);

            if (isCovered || state.RequestedTop == state.Top) return;

            state.RequestedTop = state.Top;
            Storage::MoveHexRead(state.Top);
        }

        // The bytes of the row at `offset`, or an empty span if the worker did not read them yet.
        std::span<const u8> BytesOfRow(const Storage::HexData& data, const u32 offset)
        {
            if (!data.IsRead || offset >= data.FileSize || offset < data.Offset) return {};

            const u32 count = std::min(Storage::HEX_ROW_BYTES, data.FileSize - offset);
            const u32 start = offset - data.Offset;
            if (start + count > data.Length) return {};

            return {data.Bytes + start, count};
        }

        void DrawRow(Gs::DrawList& list, const i32 y, const u32 offset, const std::span<const u8> bytes,
                     const Fonts& fonts)
        {
            const i32 centreY = y + ROW_HEIGHT / 2;

            DrawTextMiddle(list, fonts.Detail, OFFSET_X, centreY, HexOffsetText(offset).View(), Palette::DIM);

            for (i32 group = 0; group < GROUP_COUNT; group++)
            {
                const usize start = static_cast<usize>(group) * HEX_GROUP_BYTES;
                if (start >= bytes.size()) break;

                const std::span<const u8> part = bytes.subspan(start, std::min(HEX_GROUP_BYTES, bytes.size() - start));

                DrawTextMiddle(list, fonts.Detail, GROUP_X + group * GROUP_PITCH, centreY, HexGroupText(part).View(),
                               Palette::TEXT);
            }

            if (!bytes.empty())
                DrawTextMiddle(list, fonts.Detail, ASCII_X, centreY, AsciiText(bytes).View(), Palette::TEXT);
        }

        void DrawRows(Gs::DrawList& list, const HexViewState& state, const Storage::HexData& data, const Fonts& fonts)
        {
            if (!data.IsRead) return;

            for (i32 i = 0; i < VISIBLE_ROWS; i++)
            {
                const u32 offset = state.Top + static_cast<u32>(i) * Storage::HEX_ROW_BYTES;
                if (offset >= data.FileSize) break;

                DrawRow(list, ROWS_TOP + i * ROW_HEIGHT, offset, BytesOfRow(data, offset), fonts);
            }
        }

        void DrawHeader(Gs::DrawList& list, const Fonts& fonts)
        {
            DrawTextMiddle(list, fonts.Caption, OFFSET_X, HEADER_CENTRE, "Offset", Palette::DIM);
            DrawTextMiddle(list, fonts.Caption, GROUP_X, HEADER_CENTRE, "Bytes", Palette::DIM);
            DrawTextMiddle(list, fonts.Caption, ASCII_X, HEADER_CENTRE, "Text", Palette::DIM);
        }

        void DrawFileInfo(Gs::DrawList& list, const HexViewState& state, const Storage::HexData& data,
                          const Fonts& fonts)
        {
            const bool isFailed = Storage::StateOfHexRead() == Storage::HexReadState::FAILED;
            const Core::FixedString<16> size = Core::FormatByteSize(data.FileSize);
            const std::string_view status = isFailed ? "Not readable" : data.IsRead ? size.View() : "Reading";

            const i32 sizeWidth = DrawTextRight(list, fonts.Small, RIGHT, TITLE_CENTRE, status, Palette::DIM);

            DrawTextFitted(list, fonts.Small, NAME_X, TITLE_CENTRE, RIGHT - sizeWidth - NAME_GAP - NAME_X,
                           Storage::NameOf(state.File.View()), Palette::TEXT);
        }
    } // namespace

    void OpenHexView(HexViewState& state, const std::string_view path)
    {
        state.IsOpen = true;
        state.File.Assign(path);
        state.Top = 0;
        state.RequestedTop = 0;

        Storage::OpenHexRead(path);
    }

    void UpdateHexView(HexViewState& state, const Platform::PadState pad)
    {
        if (pad.WasPressed(Platform::Button::CIRCLE))
        {
            state.IsOpen = false;
            return;
        }

        state.Top = Storage::HexMovedTop(state.Top, RowsMoved(pad), Storage::CurrentHexData().FileSize, VISIBLE_ROWS);
        AskForBytes(state);
    }

    void DrawHexView(Gs::DrawList& list, const HexViewState& state, const Fonts& fonts)
    {
        const Storage::HexData& data = Storage::CurrentHexData();

        DrawTextMiddle(list, fonts.Title, LEFT, TITLE_CENTRE, "Hex viewer", Palette::TEXT);
        DrawFileInfo(list, state, data, fonts);
        DrawHeader(list, fonts);
        DrawRows(list, state, data, fonts);
    }

    Strip HexViewStrip()
    {
        return {HINTS, {MOVE_BUTTONS, "Move"}, false, PAGE_HINT};
    }
} // namespace Ui
