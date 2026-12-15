#include "Ui/SettingsScreen.h"

#include "Gs/Display.h"
#include "Gs/VideoRequest.h"
#include "Storage/ConsoleInfo.h"
#include "Storage/FileOps.h"
#include "Storage/Settings.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/SettingsRows.h"
#include "Ui/StepperArrow.h"
#include "Ui/Swatch.h"
#include "Ui/Widgets.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"T", "Reset"},
            {"O", "Back"},
        };

        constexpr Hint POSITION_HINTS[] = {
            {"T", "Reset"},
            {"X", "Axis"},
            {"O", "Back"},
        };

        constexpr Hint VIDEO_HINTS[] = {
            {"X", "Apply"},
            {"T", "Reset"},
            {"O", "Back"},
        };

        constexpr Hint BACK_HINTS[] = {{"O", "Back"}};
        constexpr Hint POWER_OFF_HINTS[] = {{"X", "Power off"}, {"O", "Back"}};
        constexpr Hint RAIL_HINTS[] = {{"X", "Open"}};

        constexpr std::string_view CHANGE_BUTTONS[] = {"Left / Right"};

        constexpr float VIDEO_CONFIRM_SECONDS = 15.0f;

        constexpr i32 RAIL_HEADER_HEIGHT = 22;
        constexpr i32 RAIL_ROW_HEIGHT = 30;
        constexpr i32 RAIL_ROW_GAP = 4;
        constexpr i32 RAIL_PADDING = 11;
        constexpr std::string_view RAIL_HEADER = "Sections";

        constexpr i32 LEFT = Layout::MAIN_LEFT;
        constexpr i32 RIGHT = Layout::SAFE_RIGHT;

        // The title has a box of 44 pixels, with the line of 24 pixels at its bottom.
        constexpr i32 TITLE_HEIGHT = 44;
        constexpr i32 TITLE_CENTRE = Layout::CONTENT_TOP + TITLE_HEIGHT - 12;
        constexpr i32 ROWS_TOP = Layout::CONTENT_TOP + TITLE_HEIGHT + 6 + 4;
        constexpr i32 ROW_HEIGHT = 30;
        constexpr i32 ROW_GAP = 2;

        // The label starts 13 pixels from the row edge. The border of the current row is part of the 13.
        constexpr i32 ROW_PADDING = 13;

        // The value has a box of 170 pixels, 33 pixels from the right edge of the row. The arrows are 10 pixels from
        // the box, and their boxes are 10 pixels wide.
        constexpr i32 VALUE_WIDTH = 170;
        constexpr i32 VALUE_RIGHT = RIGHT - 33;
        constexpr i32 VALUE_CENTRE = VALUE_RIGHT - VALUE_WIDTH / 2;
        constexpr i32 ARROW_GAP = 10;
        constexpr i32 LEFT_ARROW_X = VALUE_RIGHT - VALUE_WIDTH - ARROW_GAP - STEPPER_ARROW_SIZE;
        constexpr i32 RIGHT_ARROW_X = VALUE_RIGHT + ARROW_GAP;

        constexpr float NUDGE_PIXELS = 3.0f;

        // The gap between the comma and the y value, in pixels.
        constexpr i32 POSITION_GAP = 5;

        constexpr i32 SWATCH_COUNT = static_cast<i32>(Storage::ColourSet::COUNT);
        constexpr i32 SWATCHES_WIDTH = SWATCH_COUNT * SWATCH_SIZE + (SWATCH_COUNT - 1) * SWATCH_GAP;

        std::span<const SettingRow> RowsOf(const SettingsState& state)
        {
            return SettingGroups()[static_cast<usize>(state.Group)].Rows;
        }

        Gs::Rect RailRectOf(const i32 group)
        {
            const i32 top = Layout::CONTENT_TOP + RAIL_HEADER_HEIGHT + RAIL_ROW_GAP;

            return {Layout::SAFE_LEFT, top + group * (RAIL_ROW_HEIGHT + RAIL_ROW_GAP), Layout::RAIL_WIDTH,
                    RAIL_ROW_HEIGHT};
        }

        Gs::Rect RowRectOf(const i32 row)
        {
            return {LEFT, ROWS_TOP + row * (ROW_HEIGHT + ROW_GAP), RIGHT - LEFT, ROW_HEIGHT};
        }

        void UpdateRail(SettingsState& state, const Platform::PadState pad)
        {
            const i32 groupCount = static_cast<i32>(SettingGroups().size());
            const i32 previousGroup = state.Group;

            if (pad.DidRepeat(Platform::Button::UP)) state.Group = (state.Group + groupCount - 1) % groupCount;
            if (pad.DidRepeat(Platform::Button::DOWN)) state.Group = (state.Group + 1) % groupCount;
            if (state.Group != previousGroup)
            {
                state.Row = 0;
                state.RowPane.IsPlaced = false;
            }

            const bool entersRows = pad.WasPressed(Platform::Button::RIGHT) || pad.WasPressed(Platform::Button::CROSS);
            if (!entersRows || RowsOf(state).empty()) return;

            state.Row = 0;
            state.RowPane.IsPlaced = false;
            state.IsInRows = true;
        }

        bool HasValueToChange(const SettingRow& row)
        {
            return row.Kind == ValueKind::TEXT || row.Kind == ValueKind::SWATCHES || row.Kind == ValueKind::POSITION;
        }

        bool CanPowerOff()
        {
            return !Storage::ProgressOfOperation().IsActive && Storage::CanAcceptOperation();
        }

        bool IsDisabled(const SettingRow& row)
        {
            return row.Id == SettingId::POWER_OFF && !CanPowerOff();
        }

        void AskToPowerOff(SettingsState& state, ConfirmDialog& confirm)
        {
            if (!CanPowerOff()) return;

            OpenConfirm(confirm, "Power off?", "", "Power off", "Cancel");
            state.IsAskingPowerOff = true;
        }

        // The settings of the rows. The video row shows the pending mode, else the mode on screen. That mode can differ
        // from the stored mode.
        Storage::Settings ShownSettings(const SettingsState& state)
        {
            Storage::Settings shown = Storage::CurrentSettings();

            shown.Video = ShownValue(state.Video, Gs::ActiveModeId());
            return shown;
        }

        // The position on screen: the pending one, else the stored one.
        Storage::PicturePosition PositionOf(const SettingsState& state)
        {
            return state.IsPositionPending ? state.Position : Storage::CurrentSettings().Position;
        }

        void ShowPosition(const Storage::PicturePosition& position)
        {
            Gs::SetPicturePosition({position.X, position.Y});
        }

        void StorePosition(SettingsState& state)
        {
            Storage::Settings settings = Storage::CurrentSettings();

            state.IsPositionPending = false;
            if (settings.Position == state.Position) return;

            settings.Position = state.Position;
            Storage::ChangeSettings(settings);
        }

        // Returns false if the position is at its limit and does not change.
        bool StepPosition(SettingsState& state, const i32 direction)
        {
            const Storage::PicturePosition current = PositionOf(state);
            const Storage::PicturePosition next =
                Storage::SteppedPosition(current, state.Axis, direction, Gs::ActivePictureLimits());

            if (next == current) return false;

            state.Position = next;
            state.IsPositionPending = true;
            ShowPosition(next);
            return true;
        }

        void ResetPosition(SettingsState& state)
        {
            state.Position = Reset(Storage::CurrentSettings(), SettingId::PICTURE_POSITION).Position;
            ShowPosition(state.Position);
            StorePosition(state);
        }

        bool IsOnPositionRow(const SettingsState& state)
        {
            const std::span<const SettingRow> rows = RowsOf(state);

            return state.IsInRows && !rows.empty() && rows[static_cast<usize>(state.Row)].Kind == ValueKind::POSITION;
        }

        bool IsOnVideoRow(const SettingsState& state)
        {
            const std::span<const SettingRow> rows = RowsOf(state);

            return state.IsInRows && !rows.empty() && rows[static_cast<usize>(state.Row)].Id == SettingId::VIDEO_MODE;
        }

        void ReleasePosition(SettingsState& state)
        {
            if (state.IsPositionPending) StorePosition(state);

            state.Axis = Storage::PositionAxis::X;
        }

        void StoreVideo(const Gs::VideoModeId id)
        {
            Storage::Settings settings = Storage::CurrentSettings();

            settings.Video = id;
            Storage::ChangeSettings(settings);
        }

        void AskToKeepVideo(SettingsState& state, ConfirmDialog& confirm, const Gs::VideoModeId trial)
        {
            OpenConfirm(confirm, "Keep this video mode?", "", "Keep", "Revert", VIDEO_CONFIRM_SECONDS);
            state.IsAskingVideo = true;
            state.PreviousVideo = Gs::ActiveModeId();
            state.TrialVideo = trial;
            Gs::RequestVideoMode(trial);
        }

        // The row shows a new mode. The mode is on screen only after `ApplyVideo`.
        void ShowVideo(SettingsState& state, const Gs::VideoModeId next)
        {
            ShowPending(state.Video, next, Gs::ActiveModeId());
        }

        // A new mode is on screen but not stored until the user keeps it. A mode that is on screen already, from the
        // buttons held at the start, is stored at once.
        void ApplyVideo(SettingsState& state, ConfirmDialog& confirm)
        {
            const Gs::VideoModeId active = Gs::ActiveModeId();
            Gs::VideoModeId next = active;

            if (TakePending(state.Video, active, next))
            {
                AskToKeepVideo(state, confirm, next);
                return;
            }

            if (active != Storage::CurrentSettings().Video) StoreVideo(active);
        }

        void DiscardVideo(SettingsState& state)
        {
            DiscardPending(state.Video);
        }

        void ChangeSettings(SettingsState& state, const SettingRow& row, const Storage::Settings& next)
        {
            if (row.Id == SettingId::VIDEO_MODE)
            {
                ShowVideo(state, next.Video);
                return;
            }

            Storage::ChangeSettings(next);
        }

        // The settings that a step or a reset starts from. The video row starts from the mode that it shows.
        Storage::Settings StartSettingsOf(const SettingsState& state, const SettingId id)
        {
            return id == SettingId::VIDEO_MODE ? ShownSettings(state) : Storage::CurrentSettings();
        }

        void ChangeValue(SettingsState& state, const SettingRow& row, const i32 direction)
        {
            if (row.Kind == ValueKind::POSITION)
            {
                if (!StepPosition(state, direction)) return;
            }
            else
            {
                ChangeSettings(state, row, Stepped(StartSettingsOf(state, row.Id), row.Id, direction));
            }

            Motion::Settle(state.ValueHidden, Motion::Values<1>{1.0f});
            Motion::Start(state.ValueHidden, Motion::Token::VALUE_CHANGE, Motion::Values<1>{0.0f});
            Motion::BeginSwing(state.Nudge, Motion::Token::ARROW_NUDGE);
            state.NudgeSide = direction;
        }

        // The distance in pixels that the arrow on `side` is out of its place: 0 to 3 to 0 over the nudge.
        i32 NudgeOffsetOf(const SettingsState& state, const i32 side)
        {
            if (state.NudgeSide != side) return 0;

            const float out = Motion::SwingOf(state.Nudge, Motion::Token::ARROW_NUDGE);

            return static_cast<i32>(std::lround(NUDGE_PIXELS * out)) * side;
        }

        // The ring jumps with the rows. It glides only while the swatch row has the focus.
        void MoveSwatchRing(SettingsState& state)
        {
            const std::span<const SettingRow> rows = RowsOf(state);
            const bool isOnSwatches =
                state.IsInRows && !rows.empty() && rows[static_cast<usize>(state.Row)].Kind == ValueKind::SWATCHES;
            const Motion::Values<1> chosen = {
                static_cast<float>(std::max(0, ChosenSwatchOf(Storage::CurrentSettings(), SettingId::COLOUR_SET)))};

            if (isOnSwatches)
            {
                Motion::Start(state.RingIndex, Motion::Token::FOCUS_GLIDE, chosen);
                return;
            }

            Motion::Settle(state.RingIndex, chosen);
        }

        void SwitchAxis(SettingsState& state)
        {
            state.Axis = state.Axis == Storage::PositionAxis::X ? Storage::PositionAxis::Y : Storage::PositionAxis::X;
        }

        void UpdateRows(SettingsState& state, const Platform::PadState pad, ConfirmDialog& confirm)
        {
            const std::span<const SettingRow> rows = RowsOf(state);
            const i32 last = static_cast<i32>(rows.size()) - 1;

            if (pad.DidRepeat(Platform::Button::UP)) state.Row = std::max(0, state.Row - 1);
            if (pad.DidRepeat(Platform::Button::DOWN)) state.Row = std::min(last, state.Row + 1);

            const SettingRow& row = rows[static_cast<usize>(state.Row)];

            if (row.Kind == ValueKind::ACTION && pad.WasPressed(Platform::Button::CROSS)) AskToPowerOff(state, confirm);
            if (row.Kind == ValueKind::POSITION && pad.WasPressed(Platform::Button::CROSS)) SwitchAxis(state);
            if (row.Id == SettingId::VIDEO_MODE && pad.WasPressed(Platform::Button::CROSS)) ApplyVideo(state, confirm);

            if (HasValueToChange(row))
            {
                if (pad.WasPressed(Platform::Button::LEFT)) ChangeValue(state, row, -1);
                if (pad.WasPressed(Platform::Button::RIGHT)) ChangeValue(state, row, 1);

                if (pad.WasPressed(Platform::Button::TRIANGLE) && row.Kind == ValueKind::POSITION)
                {
                    ResetPosition(state);
                }
                else if (pad.WasPressed(Platform::Button::TRIANGLE))
                {
                    ChangeSettings(state, row, Reset(StartSettingsOf(state, row.Id), row.Id));
                }
            }

            if (pad.WasPressed(Platform::Button::CIRCLE)) state.IsInRows = false;
        }

        void DrawRailRow(Gs::DrawList& list, const i32 y, const std::string_view name, const RowLook look,
                         const Fonts& fonts)
        {
            const Gs::Rect rect = {Layout::SAFE_LEFT, y, Layout::RAIL_WIDTH, RAIL_ROW_HEIGHT};
            const Gs::LoadedFont& font = look == RowLook::GLASS ? fonts.Body : fonts.BodyStrong;

            if (look == RowLook::GLASS) DrawRowPane(list, rect, look);
            DrawTextMiddle(list, font, rect.X + RAIL_PADDING, y + RAIL_ROW_HEIGHT / 2, name, Palette::TEXT);
        }

        void DrawRail(Gs::DrawList& list, const SettingsState& state, const Fonts& fonts)
        {
            const std::span<const SettingGroup> groups = SettingGroups();
            const RowLook currentLook = state.IsInRows ? RowLook::SELECTED : RowLook::FOCUSED;
            i32 y = Layout::CONTENT_TOP + RAIL_HEADER_HEIGHT + RAIL_ROW_GAP;

            DrawTextMiddle(list, fonts.Small, Layout::SAFE_LEFT, Layout::CONTENT_TOP + RAIL_HEADER_HEIGHT / 2,
                           RAIL_HEADER, Palette::DIM);
            DrawRowPane(list, PaneOf(state.RailPane), currentLook);

            for (usize i = 0; i < groups.size(); i++)
            {
                DrawRailRow(list, y, groups[i].Name, static_cast<i32>(i) == state.Group ? currentLook : RowLook::GLASS,
                            fonts);
                y += RAIL_ROW_HEIGHT + RAIL_ROW_GAP;
            }
        }

        void DrawSwatchRow(Gs::DrawList& list, const i32 centreY, const SettingsState& state)
        {
            const i32 left = VALUE_CENTRE - SWATCHES_WIDTH / 2;
            i32 x = left;

            for (i32 i = 0; i < SWATCH_COUNT; i++)
            {
                x += DrawSwatch(list, x, centreY, SwatchOf(static_cast<Storage::ColourSet>(i))) + SWATCH_GAP;
            }

            const float ringIndex = Motion::ValueOf(state.RingIndex)[0];

            DrawSwatchRing(list, left + static_cast<i32>(std::lround(ringIndex * (SWATCH_SIZE + SWATCH_GAP))), centreY);
        }

        Gs::Color PositionColour(const bool isActive, const SettingsState& state)
        {
            return isActive ? Faded(Palette::TEXT, 1.0f - Motion::ValueOf(state.ValueHidden)[0]) : Palette::DIM;
        }

        void DrawPositionValue(Gs::DrawList& list, const i32 centreY, const bool isFocused, const SettingsState& state,
                               const Fonts& fonts)
        {
            const Storage::PicturePosition position = PositionOf(state);
            const bool isXActive = isFocused && state.Axis == Storage::PositionAxis::X;
            const bool isYActive = isFocused && state.Axis == Storage::PositionAxis::Y;
            const Core::FixedString<8> x = Storage::AxisText(position, Storage::PositionAxis::X);
            const Core::FixedString<8> y = Storage::AxisText(position, Storage::PositionAxis::Y);

            DrawTextRight(list, isXActive ? fonts.BodyStrong : fonts.Body, VALUE_CENTRE, centreY, x.View(),
                          PositionColour(isXActive, state));

            const i32 commaWidth = DrawTextMiddle(list, fonts.Body, VALUE_CENTRE, centreY, ",", Palette::DIM);

            DrawTextMiddle(list, isYActive ? fonts.BodyStrong : fonts.Body, VALUE_CENTRE + commaWidth + POSITION_GAP,
                           centreY, y.View(), PositionColour(isYActive, state));
        }

        void DrawValue(Gs::DrawList& list, const SettingRow& row, const i32 centreY, const RowLook look,
                       const SettingsState& state, const Fonts& fonts)
        {
            const Storage::Settings settings = ShownSettings(state);
            const bool isFocused = look == RowLook::FOCUSED;

            if (row.Kind == ValueKind::ACTION) return;

            if (row.Kind == ValueKind::INFO)
            {
                DrawTextRight(list, fonts.BodyStrong, RIGHT - ROW_PADDING, centreY, InfoTextOf(row.Id), Palette::TEXT);
                return;
            }

            if (row.Kind == ValueKind::SWATCHES)
            {
                DrawSwatchRow(list, centreY, state);
            }
            else if (row.Kind == ValueKind::POSITION)
            {
                DrawPositionValue(list, centreY, isFocused, state, fonts);
            }
            else
            {
                const Gs::Color shown = row.Id == SettingId::VIDEO_MODE && state.Video.IsPending ? Palette::FOCUS
                                                                                                 : Palette::TEXT;

                DrawTextFittedCentred(list, isFocused ? fonts.BodyStrong : fonts.Body, VALUE_CENTRE, centreY,
                                      VALUE_WIDTH, ValueTextOf(settings, row.Id),
                                      isFocused ? Faded(shown, 1.0f - Motion::ValueOf(state.ValueHidden)[0])
                                                : Palette::DIM);
            }

            if (!isFocused) return;

            DrawStepperArrow(list, LEFT_ARROW_X + NudgeOffsetOf(state, -1), centreY, ArrowSide::LEFT, Palette::FOCUS);
            DrawStepperArrow(list, RIGHT_ARROW_X + NudgeOffsetOf(state, 1), centreY, ArrowSide::RIGHT, Palette::FOCUS);
        }

        void DrawRow(Gs::DrawList& list, const i32 y, const SettingRow& row, const RowLook look,
                     const SettingsState& state, const Fonts& fonts)
        {
            const i32 centreY = y + ROW_HEIGHT / 2;
            const Gs::LoadedFont& font = look == RowLook::PLAIN ? fonts.Body : fonts.BodyStrong;

            DrawTextMiddle(list, font, LEFT + ROW_PADDING, centreY, row.Label,
                           IsDisabled(row) ? Palette::DIM : Palette::TEXT);
            DrawValue(list, row, centreY, look, state, fonts);
        }

        void DrawRows(Gs::DrawList& list, const SettingsState& state, const Fonts& fonts)
        {
            const std::span<const SettingRow> rows = RowsOf(state);
            const RowLook currentLook = state.IsInRows ? RowLook::FOCUSED : RowLook::SELECTED;

            DrawTextMiddle(list, fonts.Title, LEFT, TITLE_CENTRE, SettingGroups()[static_cast<usize>(state.Group)].Name,
                           Palette::TEXT);

            DrawRowPane(list, PaneOf(state.RowPane), currentLook);

            for (usize i = 0; i < rows.size(); i++)
            {
                const RowLook look = static_cast<i32>(i) == state.Row ? currentLook : RowLook::PLAIN;

                DrawRow(list, ROWS_TOP + static_cast<i32>(i) * (ROW_HEIGHT + ROW_GAP), rows[i], look, state, fonts);
            }
        }
    }

    void UpdateSettingsScreen(SettingsState& state, const Platform::PadState pad, ConfirmDialog& confirm)
    {
        Storage::UpdateConsoleInfo();

        if (state.IsInRows)
        {
            UpdateRows(state, pad, confirm);
        }
        else
        {
            UpdateRail(state, pad);
        }

        MoveFocusPane(state.RailPane, RailRectOf(state.Group));
        MoveFocusPane(state.RowPane, RowRectOf(state.Row));
        MoveSwatchRing(state);

        if (!IsOnPositionRow(state)) ReleasePosition(state);
        if (!IsOnVideoRow(state)) DiscardVideo(state);
    }

    void LeaveSettingsScreen(SettingsState& state)
    {
        ReleasePosition(state);
        DiscardVideo(state);
    }

    bool AnswerSettingsConfirm(SettingsState& state, const ConfirmChoice choice)
    {
        if (state.IsAskingVideo)
        {
            if (choice == ConfirmChoice::NONE) return true;

            state.IsAskingVideo = false;
            if (choice == ConfirmChoice::ACCEPT) StoreVideo(state.TrialVideo);
            if (choice == ConfirmChoice::DECLINE) Gs::RequestVideoMode(state.PreviousVideo);

            return true;
        }

        if (!state.IsAskingPowerOff) return false;
        if (choice == ConfirmChoice::NONE) return true;

        state.IsAskingPowerOff = false;
        if (choice == ConfirmChoice::ACCEPT) Storage::RequestPowerOff();

        return true;
    }

    void DrawSettingsScreen(Gs::DrawList& list, const SettingsState& state, const Fonts& fonts)
    {
        DrawRail(list, state, fonts);
        DrawRows(list, state, fonts);
    }

    Strip SettingsStrip(const SettingsState& state)
    {
        if (!state.IsInRows) return {RAIL_HINTS, {}, true};

        const SettingRow& row = RowsOf(state)[static_cast<usize>(state.Row)];

        if (row.Kind == ValueKind::ACTION && CanPowerOff()) return {POWER_OFF_HINTS, {}, true};
        if (row.Kind == ValueKind::ACTION) return {BACK_HINTS, {}, true};
        if (row.Kind == ValueKind::POSITION) return {POSITION_HINTS, {CHANGE_BUTTONS, "Change"}, true};
        if (row.Id == SettingId::VIDEO_MODE) return {VIDEO_HINTS, {CHANGE_BUTTONS, "Change"}, true};
        if (row.Kind == ValueKind::INFO) return {BACK_HINTS, {}, true};

        return {HINTS, {CHANGE_BUTTONS, "Change"}, true};
    }
}
