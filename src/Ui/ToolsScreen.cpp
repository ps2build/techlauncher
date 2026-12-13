#include "Ui/ToolsScreen.h"

#include "Storage/ConsoleInfo.h"
#include "Storage/FileOps.h"
#include "Storage/HexRead.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <span>

namespace Ui
{
    namespace
    {
        enum class Tool : u8
        {
            HARD_DISK_MANAGER,
            TEXT_EDITOR,
            HEX_VIEWER,
            START_DISC,
            CONSOLE_INFO,
            POWER_OFF,
            COUNT,
        };

        struct ToolRow
        {
            std::string_view Name;

            // A tool that is not built shows its name in the dim colour and does nothing.
            bool IsAvailable;
        };

        constexpr ToolRow TOOLS[] = {
            {"Hard disk manager", false}, {"Text editor", false}, {"Hex viewer", true},
            {"Start disc", false},        {"Console info", true}, {"Power off", true},
        };

        constexpr i32 TOOL_COUNT = static_cast<i32>(Tool::COUNT);

        constexpr Hint OPEN_HINTS[] = {{"X", "Open"}};
        constexpr Hint POWER_OFF_HINTS[] = {{"X", "Power off"}};

        constexpr i32 RAIL_HEADER_HEIGHT = 22;
        constexpr i32 RAIL_ROW_HEIGHT = 30;
        constexpr i32 RAIL_ROW_GAP = 4;
        constexpr i32 RAIL_PADDING = 10;

        constexpr i32 LEFT = Layout::MAIN_LEFT;
        constexpr i32 RIGHT = Layout::SAFE_RIGHT;

        // The title has a box of 44 pixels, with the line of 24 pixels at its bottom.
        constexpr i32 TITLE_HEIGHT = 44;
        constexpr i32 TITLE_CENTRE = Layout::CONTENT_TOP + TITLE_HEIGHT - 12;
        constexpr i32 ROWS_TOP = Layout::CONTENT_TOP + TITLE_HEIGHT + 6 + 4;
        constexpr i32 ROW_HEIGHT = 30;
        constexpr i32 ROW_GAP = 2;
        constexpr i32 ROW_PADDING = 13;

        Tool CurrentTool(const ToolsState& state)
        {
            return static_cast<Tool>(state.Current);
        }

        bool CanPowerOff()
        {
            return !Storage::ProgressOfOperation().IsActive && Storage::CanAcceptOperation();
        }

        bool IsToolEnabled(const Tool tool)
        {
            if (tool == Tool::POWER_OFF) return CanPowerOff();

            return TOOLS[static_cast<usize>(tool)].IsAvailable;
        }

        void MoveCurrent(ToolsState& state, const Platform::PadState pad)
        {
            i32 step = 0;

            if (pad.DidRepeat(Platform::Button::UP) || pad.DidRepeat(Platform::Button::L2)) step -= 1;
            if (pad.DidRepeat(Platform::Button::DOWN) || pad.DidRepeat(Platform::Button::R2)) step += 1;

            state.Current = (state.Current + step + TOOL_COUNT) % TOOL_COUNT;
        }

        void AskToPowerOff(ToolsState& state, ConfirmDialog& confirm)
        {
            if (!CanPowerOff()) return;

            OpenConfirm(confirm, "Power off?", "", "Power off", "Cancel");
            state.IsAskingPowerOff = true;
        }

        void StartCurrentTool(ToolsState& state, ConfirmDialog& confirm)
        {
            const Tool tool = CurrentTool(state);

            if (tool == Tool::HEX_VIEWER && !state.HexCandidate.IsEmpty())
                OpenHexView(state.Hex, state.HexCandidate.View());
            if (tool == Tool::POWER_OFF) AskToPowerOff(state, confirm);
        }

        void DrawRailRow(Gs::DrawList& list, const i32 y, const ToolRow& tool, const bool isEnabled, const bool isCurrent,
                         const Fonts& fonts)
        {
            const Gs::Rect rect = {Layout::SAFE_LEFT, y, Layout::RAIL_WIDTH, RAIL_ROW_HEIGHT};
            const Gs::LoadedFont& font = isCurrent ? fonts.BodyStrong : fonts.Body;

            DrawRowPane(list, rect, isCurrent ? RowLook::FOCUSED : RowLook::GLASS);
            DrawTextFitted(list, font, rect.X + RAIL_PADDING, y + RAIL_ROW_HEIGHT / 2,
                           Layout::RAIL_WIDTH - RAIL_PADDING * 2, tool.Name,
                           isEnabled ? Palette::TEXT : Palette::DIM);
        }

        void DrawRail(Gs::DrawList& list, const ToolsState& state, const Fonts& fonts)
        {
            const i32 headerCentre = Layout::CONTENT_TOP + RAIL_HEADER_HEIGHT / 2;
            i32 y = Layout::CONTENT_TOP + RAIL_HEADER_HEIGHT + RAIL_ROW_GAP;

            DrawTextMiddle(list, fonts.Small, Layout::SAFE_LEFT, headerCentre, "Tools", Palette::DIM);
            DrawTextRight(list, fonts.Small, Layout::SAFE_LEFT + Layout::RAIL_WIDTH, headerCentre, "L2 / R2",
                          Palette::DIM);

            for (i32 i = 0; i < TOOL_COUNT; i++)
            {
                DrawRailRow(list, y, TOOLS[i], IsToolEnabled(static_cast<Tool>(i)), i == state.Current, fonts);
                y += RAIL_ROW_HEIGHT + RAIL_ROW_GAP;
            }
        }

        void DrawInfoRow(Gs::DrawList& list, const i32 row, const std::string_view label, const std::string_view value,
                         const Fonts& fonts)
        {
            const i32 y = ROWS_TOP + row * (ROW_HEIGHT + ROW_GAP);
            const i32 centreY = y + ROW_HEIGHT / 2;

            DrawRowPane(list, {LEFT, y, RIGHT - LEFT, ROW_HEIGHT}, RowLook::PLAIN);
            DrawTextMiddle(list, fonts.Body, LEFT + ROW_PADDING, centreY, label, Palette::DIM);
            DrawTextRight(list, fonts.BodyStrong, RIGHT - ROW_PADDING, centreY, value, Palette::TEXT);
        }

        void DrawConsoleInfo(Gs::DrawList& list, const Fonts& fonts)
        {
            const Storage::ConsoleInfo& info = Storage::CurrentConsoleInfo();

            if (info.State != Storage::ConsoleInfoState::READY)
            {
                const bool isPending = info.State == Storage::ConsoleInfoState::PENDING;

                DrawInfoRow(list, 0, "ROM version", isPending ? "Reading" : "Not readable", fonts);
                return;
            }

            DrawInfoRow(list, 0, "ROM version", info.Version.View(), fonts);
            DrawInfoRow(list, 1, "Region", info.Region, fonts);
            DrawInfoRow(list, 2, "Type", info.Kind, fonts);
            DrawInfoRow(list, 3, "Build date", info.Date.View(), fonts);
            DrawInfoRow(list, 4, "ROM string", info.Raw.View(), fonts);
        }

        void DrawHexViewer(Gs::DrawList& list, const ToolsState& state, const Fonts& fonts)
        {
            if (state.Hex.IsOpen)
            {
                DrawHexView(list, state.Hex, fonts);
                return;
            }

            const std::string_view name =
                state.HexCandidate.IsEmpty() ? "None" : Storage::NameOf(state.HexCandidate.View());

            DrawInfoRow(list, 0, "File", name, fonts);
        }

        void DrawMain(Gs::DrawList& list, const ToolsState& state, const Fonts& fonts)
        {
            const Tool tool = CurrentTool(state);

            DrawTextMiddle(list, fonts.Title, LEFT, TITLE_CENTRE, TOOLS[state.Current].Name, Palette::TEXT);

            if (tool == Tool::HEX_VIEWER) DrawHexViewer(list, state, fonts);
            if (tool == Tool::CONSOLE_INFO) DrawConsoleInfo(list, fonts);
        }
    } // namespace

    void UpdateTools(ToolsState& state, const Platform::PadState pad, const FilesState& files, ConfirmDialog& confirm)
    {
        Storage::UpdateConsoleInfo();
        Storage::UpdateHexRead();

        if (state.Hex.IsOpen)
        {
            UpdateHexView(state.Hex, pad);
            return;
        }

        state.HexCandidate = FocusedFilePath(files);
        MoveCurrent(state, pad);
        if (pad.WasPressed(Platform::Button::CROSS)) StartCurrentTool(state, confirm);
    }

    bool AnswerToolsConfirm(ToolsState& state, const ConfirmChoice choice)
    {
        if (!state.IsAskingPowerOff) return false;
        if (choice == ConfirmChoice::NONE) return true;

        state.IsAskingPowerOff = false;
        if (choice == ConfirmChoice::ACCEPT) Storage::RequestPowerOff();

        return true;
    }

    void DrawTools(Gs::DrawList& list, const ToolsState& state, const Fonts& fonts)
    {
        DrawRail(list, state, fonts);
        DrawMain(list, state, fonts);
    }

    Strip ToolsStrip(const ToolsState& state)
    {
        if (state.Hex.IsOpen) return HexViewStrip();

        const Tool tool = CurrentTool(state);

        if (tool == Tool::HEX_VIEWER && !state.HexCandidate.IsEmpty()) return {OPEN_HINTS, {}, true};
        if (tool == Tool::POWER_OFF && CanPowerOff()) return {POWER_OFF_HINTS, {}, true};

        return {{}, {}, true};
    }
} // namespace Ui
