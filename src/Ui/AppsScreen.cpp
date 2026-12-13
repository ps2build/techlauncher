#include "Ui/AppsScreen.h"

#include "Core/ByteSize.h"
#include "Storage/AppCatalogue.h"
#include "Storage/Monitor.h"
#include "Storage/Path.h"
#include "Ui/AppColour.h"
#include "Ui/AppIcon.h"
#include "Ui/AppsFilter.h"
#include "Ui/CubeDraw.h"
#include "Ui/DeviceRail.h"
#include "Ui/EmptyState.h"
#include "Ui/Layout.h"
#include "Ui/Motion.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <algorithm>
#include <cstdio>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"X", "Launch"},
            {"T", "Options"},
        };

        constexpr i32 LEFT = Layout::SAFE_LEFT;
        constexpr i32 RIGHT = Layout::SAFE_RIGHT;

        constexpr i32 HEADER_HEIGHT = 44;
        constexpr i32 HEADER_GAP = 8;
        constexpr i32 HEADER_SIDE_GAP = 12;
        constexpr i32 TITLE_CENTRE = Layout::CONTENT_TOP + 13;
        constexpr i32 LINE_CENTRE = Layout::CONTENT_TOP + 34;
        constexpr std::string_view SIZE_SEPARATOR = "    ";

        constexpr float CUBE_SECONDS_PER_TURN = 16.0f;
        constexpr float FOCUSED_CUBE_SECONDS_PER_TURN = 5.0f;

        constexpr i32 COLUMNS = 7;
        constexpr i32 VISIBLE_ROWS = 3;
        constexpr i32 TILE_GAP = 8;
        constexpr i32 GRID_TOP = Layout::CONTENT_TOP + HEADER_HEIGHT + HEADER_GAP;

        // The columns share the width in equal parts, as the board does. A column is 116.6 pixels wide, thus the edges
        // are in seventh parts of a pixel and the code rounds them to whole pixels.
        constexpr i32 COLUMNS_WIDTH = RIGHT - LEFT - TILE_GAP * (COLUMNS - 1);
        constexpr i32 COLUMN_STEP = COLUMNS_WIDTH + TILE_GAP * COLUMNS;
        constexpr i32 TILE_HEIGHT = (Layout::CONTENT_BOTTOM - GRID_TOP - TILE_GAP * (VISIBLE_ROWS - 1)) / VISIBLE_ROWS;
        constexpr i32 PAGE_SIZE = COLUMNS * VISIBLE_ROWS;

        // The content of a tile, from the top: the icon box, the name and the device label.
        constexpr i32 ICON_BOX = 50;
        constexpr i32 NAME_LINE = 19;
        constexpr i32 LABEL_LINE = 17;
        constexpr i32 CONTENT_GAP = 4;
        constexpr i32 CONTENT_HEIGHT = ICON_BOX + NAME_LINE + LABEL_LINE + CONTENT_GAP * 2;
        constexpr i32 TEXT_WIDTH = 108;

        // The value of `Visible::Filter` before the first build. No filter has this value.
        constexpr i32 NO_FILTER = FILTER_ALL - 1;

        // The apps that the filter shows, as indices into the catalogue.
        struct Visible
        {
            std::unique_ptr<u16[]> Indices;
            i32 Count = 0;
            u32 CatalogueVersion = 0;
            i32 Filter = NO_FILTER;
        };

        // The devices that the rail lists and that answer, one bit for each device index.
        u32 ReadyMask()
        {
            u32 mask = 0;

            for (i32 row = 0; row < DeviceRailRowCount(); row++)
            {
                Storage::DeviceId device = {};
                if (!DeviceOfRailRow(row, device) || !Storage::IsReadable(Storage::StateOf(device))) continue;

                mask |= 1u << static_cast<u32>(device);
            }

            return mask;
        }

        void Rebuild(Visible& visible, const i32 filter)
        {
            const Storage::AppCatalogue& catalogue = Storage::CurrentApps();

            visible.Indices = std::make_unique<u16[]>(catalogue.Count());
            visible.Count = 0;
            visible.Filter = filter;
            visible.CatalogueVersion = Storage::CurrentAppsVersion();

            for (usize i = 0; i < catalogue.Count(); i++)
            {
                if (IsShownByFilter(filter, catalogue.At(i).Device)) visible.Indices[visible.Count++] = static_cast<u16>(i);
            }
        }

        // The list is built again only if the catalogue or the filter changed.
        const Visible& Filter(const i32 filter)
        {
            static Visible visible;

            if (visible.Filter != filter || visible.CatalogueVersion != Storage::CurrentAppsVersion())
            {
                Rebuild(visible, filter);
            }

            return visible;
        }

        Storage::AppEntry AppAt(const Visible& visible, const i32 index)
        {
            return Storage::CurrentApps().At(visible.Indices[index]);
        }

        i32 RowOf(const i32 index)
        {
            return index / COLUMNS;
        }

        i32 RowCount(const i32 count)
        {
            return (count + COLUMNS - 1) / COLUMNS;
        }

        void KeepFocusVisible(AppsState& state, const i32 count)
        {
            const i32 maxFirstRow = std::max(0, RowCount(count) - VISIBLE_ROWS);
            const i32 row = RowOf(state.Focus);

            state.FirstRow = std::clamp(state.FirstRow, 0, maxFirstRow);
            if (row < state.FirstRow) state.FirstRow = row;
            if (row >= state.FirstRow + VISIBLE_ROWS) state.FirstRow = row - VISIBLE_ROWS + 1;
        }

        void MoveVertical(AppsState& state, const i32 count, const i32 direction)
        {
            const i32 target = state.Focus + direction * COLUMNS;

            if (target >= 0 && target < count)
            {
                state.Focus = target;
                return;
            }

            // The last row can be shorter than the others. Down from the row above goes to its last app.
            const bool isRowBelow = direction > 0 && RowOf(state.Focus) < RowCount(count) - 1;
            if (isRowBelow) state.Focus = count - 1;
        }

        void MoveHorizontal(AppsState& state, const i32 count, const i32 direction)
        {
            const i32 column = state.Focus % COLUMNS;
            const i32 target = state.Focus + direction;

            if (column + direction < 0 || column + direction >= COLUMNS || target >= count) return;

            state.Focus = target;
        }

        void MoveFocus(AppsState& state, const Platform::PadState pad, const i32 count)
        {
            if (pad.DidRepeat(Platform::Button::UP)) MoveVertical(state, count, -1);
            if (pad.DidRepeat(Platform::Button::DOWN)) MoveVertical(state, count, 1);
            if (pad.DidRepeat(Platform::Button::LEFT)) MoveHorizontal(state, count, -1);
            if (pad.DidRepeat(Platform::Button::RIGHT)) MoveHorizontal(state, count, 1);

            KeepFocusVisible(state, count);
        }

        // `Filter` returns one shared list, thus the focused app is read before the list for the new filter is built.
        void ChangeFilter(AppsState& state, const i32 filter)
        {
            const Visible& before = Filter(state.Filter);
            const bool hasFocusedApp = state.Focus < before.Count;
            const u16 focusedApp = hasFocusedApp ? before.Indices[state.Focus] : 0;

            const Visible& after = Filter(filter);
            const std::span<const u16> afterIndices(after.Indices.get(), static_cast<usize>(after.Count));

            state.Focus = hasFocusedApp ? FocusAfterFilter(std::span<const u16>(&focusedApp, 1), 0, afterIndices) : 0;
            state.Filter = filter;
            state.ActiveFrames = 0;
            KeepFocusVisible(state, after.Count);
        }

        Storage::Pin PinOf(const Storage::AppEntry& app)
        {
            Storage::Pin pin;
            pin.File = Storage::Path(app.Path);
            pin.Name.Assign(app.Name);
            pin.Size = app.Size;
            pin.Device = app.Device;

            return pin;
        }

        void AdvanceActiveFrames(AppsState& state, const i32 focusBefore)
        {
            state.ActiveFrames = state.Focus == focusBefore ? state.ActiveFrames + 1 : 0;
        }

        RowLook LookOf(const bool isCurrent, const bool hasFocus)
        {
            if (!isCurrent) return RowLook::FAINT;

            return hasFocus ? RowLook::FOCUSED : RowLook::SELECTED;
        }

        void DrawTileName(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 centreX, const i32 centreY,
                          const std::string_view name, const Gs::Color colour, const bool isActive,
                          const i32 activeFrames)
        {
            if (isActive)
            {
                DrawTextMarqueeCentred(list, font, centreX, centreY, TEXT_WIDTH, name, colour, activeFrames);
                return;
            }

            DrawTextFittedCentred(list, font, centreX, centreY, TEXT_WIDTH, name, colour);
        }

        float CubeTurnsOf(const AppsState& state, const usize index)
        {
            return index < state.CubeCount ? state.CubeTurns[index] : 0.0f;
        }

        void RememberFocusedFile(AppsState& state, const Visible& visible)
        {
            if (state.Focus < visible.Count) state.FocusedFile = Storage::Path(AppAt(visible, state.Focus).Path);
            else state.FocusedFile.Clear();
        }

        // A change of the catalogue adds or removes apps in the list. The focus stays on the same file if it is still
        // there.
        void FollowFocusedFile(AppsState& state, const Visible& visible)
        {
            if (state.FocusedFile.IsEmpty()) return;

            for (i32 i = 0; i < visible.Count; i++)
            {
                if (AppAt(visible, i).Path != state.FocusedFile.View()) continue;

                state.Focus = i;
                return;
            }
        }

        void ResizeCubeTurns(AppsState& state, const usize count)
        {
            if (state.CubeCount == count) return;

            std::unique_ptr<float[]> turns = std::make_unique<float[]>(count);
            std::copy(state.CubeTurns.get(), state.CubeTurns.get() + std::min(state.CubeCount, count), turns.get());

            state.CubeTurns = std::move(turns);
            state.CubeCount = count;
        }

        void DrawTileIcon(Gs::DrawList& list, const Storage::AppEntry& app, const i32 centreX, const i32 centreY,
                          const float turns)
        {
            const CubePose pose = {{centreX * Gs::SUBPIXELS, centreY * Gs::SUBPIXELS}, turns};
            const Storage::Path file(app.Path);

            if (!DrawAppIcon(list, file, TILE_CUBE, pose, 1.0f)) DrawCube(list, centreX, centreY, AppColourOf(file), turns);
        }

        void DrawTile(Gs::DrawList& list, const Gs::Rect rect, const Storage::AppEntry& app, const float cubeTurns,
                      const bool isCurrent, const bool hasFocus, const i32 activeFrames, const Fonts& fonts)
        {
            const i32 centreX = rect.X + rect.Width / 2;
            const i32 contentTop = rect.Y + (rect.Height - CONTENT_HEIGHT) / 2;
            const i32 nameTop = contentTop + ICON_BOX + CONTENT_GAP;
            const i32 labelTop = nameTop + NAME_LINE + CONTENT_GAP;
            const Gs::LoadedFont& nameFont = isCurrent ? fonts.BodyStrong : fonts.Body;

            DrawRowPane(list, rect, LookOf(isCurrent, hasFocus));
            DrawTileIcon(list, app, centreX, contentTop + ICON_BOX / 2, cubeTurns);
            const bool isMissing = (app.Flags & Storage::APP_MISSING) != 0;

            DrawTileName(list, nameFont, centreX, nameTop + NAME_LINE / 2, app.Name,
                         isMissing ? Palette::DIM : Palette::TEXT, isCurrent && hasFocus, activeFrames);
            DrawTextFittedCentred(list, fonts.Small, centreX, labelTop + LABEL_LINE / 2, TEXT_WIDTH,
                                  Storage::Describe(app.Device).Label, Palette::DIM);
        }

        // The edge in whole pixels of the column edge that is `parts` seventh parts of a pixel from `LEFT`.
        i32 ColumnEdge(const i32 parts)
        {
            return LEFT + (parts + COLUMNS / 2) / COLUMNS;
        }

        Gs::Rect TileRect(const i32 slot)
        {
            const i32 column = slot % COLUMNS;
            const i32 left = ColumnEdge(column * COLUMN_STEP);
            const i32 right = ColumnEdge(column * COLUMN_STEP + COLUMNS_WIDTH);

            return {left, GRID_TOP + slot / COLUMNS * (TILE_HEIGHT + TILE_GAP), right - left, TILE_HEIGHT};
        }

        // The row above the page and the row below it are about to scroll into view.
        void WantNeighbourIcons(const Visible& visible, const i32 first)
        {
            const i32 end = std::min(first + PAGE_SIZE + COLUMNS, visible.Count);

            for (i32 index = std::max(first - COLUMNS, 0); index < end; index++)
            {
                if (index >= first && index < first + PAGE_SIZE) continue;

                WantAppIcon(Storage::Path(AppAt(visible, index).Path), IconNeed::SOON);
            }
        }

        void DrawGrid(Gs::DrawList& list, const AppsState& state, const Visible& visible, const bool hasFocus,
                      const Fonts& fonts)
        {
            const i32 first = state.FirstRow * COLUMNS;
            const i32 last = std::min(first + PAGE_SIZE, visible.Count);

            WantNeighbourIcons(visible, first);

            for (i32 index = first; index < last; index++)
            {
                const i32 slot = index - first;
                const Gs::Rect rect = TileRect(slot);

                DrawTile(list, rect, AppAt(visible, index), CubeTurnsOf(state, visible.Indices[index]),
                         index == state.Focus, hasFocus, state.ActiveFrames, fonts);
            }
        }

        Core::FixedString<48> EmptyTextOf(const AppsState& state)
        {
            if (state.Filter == FILTER_ALL) return Core::FixedString<48>("No apps found");

            Core::FixedString<48> text("No apps on ");
            text.Append(FilterLabelOf(state));
            return text;
        }

        // Returns the width of the filter and the count.
        i32 DrawCount(Gs::DrawList& list, const AppsState& state, const i32 count, const Fonts& fonts)
        {
            char text[24];
            std::snprintf(text, sizeof(text), count == 1 ? "%d app" : "%d apps", static_cast<int>(count));

            const i32 countWidth = DrawTextRight(list, fonts.Small, RIGHT, LINE_CENTRE, text, Palette::DIM);
            const i32 filterRight = RIGHT - countWidth - HEADER_SIDE_GAP;
            const i32 filterWidth =
                DrawTextRight(list, fonts.Small, filterRight, LINE_CENTRE, FilterLabelOf(state), Palette::TEXT);

            return countWidth + HEADER_SIDE_GAP + filterWidth;
        }

        void DrawFocusedApp(Gs::DrawList& list, const Storage::AppEntry& app, const i32 maxWidth, const Fonts& fonts)
        {
            Core::FixedString<320> details(app.Path);
            details.Append(SIZE_SEPARATOR);
            details.Append(Core::FormatByteSize(app.Size).View());

            DrawTextFitted(list, fonts.Title, LEFT, TITLE_CENTRE, maxWidth, app.Name, Palette::TEXT);
            DrawTextFitted(list, fonts.Small, LEFT, LINE_CENTRE, maxWidth, details.View(), Palette::DIM);
        }
    }

    void RestartAppsMarquee(AppsState& state)
    {
        state.ActiveFrames = 0;
    }

    void SyncApps(AppsState& state)
    {
        Storage::UpdateAppCatalogue();

        const i32 filter = ValidFilter(state.Filter, ReadyMask());
        if (filter != state.Filter) ChangeFilter(state, filter);

        const Visible& visible = Filter(state.Filter);
        const i32 count = visible.Count;

        if (state.CatalogueVersion != Storage::CurrentAppsVersion())
        {
            state.CatalogueVersion = Storage::CurrentAppsVersion();
            FollowFocusedFile(state, visible);
        }

        state.Focus = std::clamp(state.Focus, 0, std::max(0, count - 1));
        KeepFocusVisible(state, count);
        RememberFocusedFile(state, visible);
    }

    void AdvanceAppCubes(AppsState& state)
    {
        constexpr float TURNS_PER_FRAME = TurnsPerFrame(CUBE_SECONDS_PER_TURN);
        constexpr float FOCUSED_TURNS_PER_FRAME = TurnsPerFrame(FOCUSED_CUBE_SECONDS_PER_TURN);

        const Visible& visible = Filter(state.Filter);
        const usize focused = state.Focus < visible.Count ? visible.Indices[state.Focus] : Storage::MAX_APPS;

        ResizeCubeTurns(state, Storage::CurrentApps().Count());

        for (usize i = 0; i < state.CubeCount; i++)
        {
            float& turns = state.CubeTurns[i];

            turns += i == focused ? FOCUSED_TURNS_PER_FRAME : TURNS_PER_FRAME;
            if (turns >= 1.0f) turns -= 1.0f;
        }
    }

    void UpdateApps(AppsState& state, const Platform::PadState pad, Storage::Path& launch, Storage::Pin& options)
    {
        const Visible& visible = Filter(state.Filter);
        const i32 focusBefore = state.Focus;

        MoveFocus(state, pad, visible.Count);
        AdvanceActiveFrames(state, focusBefore);
        RememberFocusedFile(state, visible);

        if (pad.WasPressed(Platform::Button::CROSS) && state.Focus < visible.Count)
        {
            launch = Storage::Path(AppAt(visible, state.Focus).Path);
        }

        if (!pad.WasPressed(Platform::Button::TRIANGLE)) return;

        state.IsMenuRequested = true;
        if (state.Focus < visible.Count) options = PinOf(AppAt(visible, state.Focus));
    }

    bool TakeAppsMenuRequest(AppsState& state)
    {
        const bool isRequested = state.IsMenuRequested;

        state.IsMenuRequested = false;
        return isRequested;
    }

    void StepAppsFilter(AppsState& state, const i32 direction)
    {
        ChangeFilter(state, StepFilter(state.Filter, direction, ReadyMask()));
    }

    std::string_view FilterLabelOf(const AppsState& state)
    {
        if (state.Filter == FILTER_ALL) return "All";

        return Storage::Describe(static_cast<Storage::DeviceId>(state.Filter)).Label;
    }

    void DrawApps(Gs::DrawList& list, const AppsState& state, const Fonts& fonts)
    {
        const Visible& visible = Filter(state.Filter);
        const i32 headerWidth = DrawCount(list, state, visible.Count, fonts);

        if (visible.Count == 0)
        {
            DrawEmptyState(list, EmptyTextOf(state).View(), fonts);
            return;
        }

        DrawFocusedApp(list, AppAt(visible, state.Focus), RIGHT - LEFT - headerWidth - HEADER_SIDE_GAP, fonts);
        DrawGrid(list, state, visible, true, fonts);
    }

    std::span<const Hint> AppsHints()
    {
        return HINTS;
    }
}
