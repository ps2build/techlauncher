#include "Ui/FilesScreen.h"

#include "Core/ByteSize.h"
#include "Core/Log.h"
#include "Storage/Directory.h"
#include "Storage/FileOps.h"
#include "Storage/FileName.h"
#include "Storage/Pins.h"
#include "Storage/Monitor.h"
#include "Storage/Settings.h"
#include "Storage/TransferRules.h"
#include "Ui/DeviceRail.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"X", "Open"},
            {"T", "Options"},
            {"S", "Mark"},
            {"O", "Back"},
        };

        constexpr i32 LEFT = Layout::MAIN_LEFT;
        constexpr i32 RIGHT = Layout::SAFE_RIGHT;

        constexpr i32 TRACK_HEIGHT = 40;
        constexpr i32 TRACK_CENTRE = Layout::CONTENT_TOP + TRACK_HEIGHT / 2;

        constexpr i32 HEADER_HEIGHT = 18;
        constexpr i32 HEADER_CENTRE = Layout::CONTENT_TOP + TRACK_HEIGHT + HEADER_HEIGHT / 2;

        constexpr i32 ROWS_TOP = Layout::CONTENT_TOP + TRACK_HEIGHT + HEADER_HEIGHT;
        constexpr i32 ROW_HEIGHT = 24;
        constexpr i32 VISIBLE_ROWS = (Layout::CONTENT_BOTTOM - ROWS_TOP) / ROW_HEIGHT;

        // The columns of a row, from the row edges.
        constexpr i32 ROW_PADDING = 11;
        constexpr i32 MARK_X = LEFT + ROW_PADDING;
        constexpr i32 ICON_X = MARK_X + 22;
        constexpr i32 NAME_X = ICON_X + 22;
        constexpr i32 DATE_RIGHT = RIGHT - ROW_PADDING;
        constexpr i32 SIZE_RIGHT = DATE_RIGHT - 120;
        constexpr i32 NAME_RIGHT = SIZE_RIGHT - 80;

        Gs::Rect RowRectOf(const i32 slot)
        {
            return {LEFT, ROWS_TOP + slot * ROW_HEIGHT, RIGHT - LEFT, ROW_HEIGHT};
        }

        // One row of the list: a folder or a file.
        struct Row
        {
            std::string_view Name;
            bool IsDirectory = false;
            const Storage::Entry* Entry = nullptr;
        };

        bool IsListingReady()
        {
            return Storage::StateOfListing() == Storage::ListingState::READY;
        }

        // A listing that streams in shows its entries before it is ready. Only a ready listing takes actions.
        bool IsListingShown()
        {
            return Storage::ListingHasEntries();
        }

        i32 RowCount(const FilesState& state)
        {
            return !state.Folder.IsEmpty() && IsListingShown() ? static_cast<i32>(Storage::CurrentListing().Count) : 0;
        }

        Row RowAt(const i32 index)
        {
            const Storage::Entry& entry = Storage::CurrentListing().Entries[index];
            return {entry.Name.View(), entry.IsDirectory, &entry};
        }

        std::span<const Storage::Entry> ShownEntries()
        {
            const Storage::Listing& listing = Storage::CurrentListing();

            return {listing.Entries, listing.Count};
        }

        // Keeps the focused entry and the marks if the worker sorts the listing that is ready again.
        void CarryThroughUpdate(FilesState& state)
        {
            BeginCarry(state.Carry, ShownEntries(), state.Focus, state.Marks, IsListingReady(),
                       Storage::IsListingUpdateWaiting());

            Storage::UpdateListing();

            FinishCarry(state.Carry, ShownEntries(), state.Focus, state.Marks, IsListingReady());
        }

        // A rename is done if it finished without a skip. The pins below the old folder do not have a valid path now.
        void FinishRename(RenameWatch& watch)
        {
            if (watch.Phase != RenameWatch::Stage::QUEUED) return;
            if (Storage::KindOfLastOperation() != Storage::OperationKind::RENAME) return;

            const bool isDone = Storage::ResultOfLastOperation() == Storage::OperationResult::DONE &&
                                Storage::ReasonOfLastOperation().IsEmpty();
            watch.Phase = isDone ? RenameWatch::Stage::FOCUS : RenameWatch::Stage::NONE;
            if (!isDone) return;

            const Storage::Path renamed = Storage::JoinPath(watch.Folder.View(), watch.OldName.View());
            const usize dropped = Storage::RemovePinsInside(renamed.View());
            if (dropped == 0) return;

            Core::Log("Files: Removed %u pins inside %s", static_cast<unsigned>(dropped), renamed.CStr());
        }

        i32 RowOfName(const std::string_view name)
        {
            const std::span<const Storage::Entry> rows = ShownEntries();

            for (usize i = 0; i < rows.size(); i++)
            {
                if (Storage::CompareNames(rows[i].Name.View(), name) == 0) return static_cast<i32>(i);
            }

            return -1;
        }

        // Puts the focus on the new name when the listing that the rename caused is ready.
        void FocusRenamed(FilesState& state)
        {
            RenameWatch& watch = state.Rename;
            if (watch.Phase != RenameWatch::Stage::FOCUS || !IsListingReady()) return;

            watch.Phase = RenameWatch::Stage::NONE;
            if (!Storage::IsSamePath(Storage::CurrentListing().Folder.View(), watch.Folder.View())) return;

            const i32 row = RowOfName(watch.NewName.View());
            if (row < 0) return;

            state.Focus = row;
            Motion::Restart(state.Active);
        }

        void OpenFolder(FilesState& state, const std::string_view folder)
        {
            state.Folder.Assign(folder);
            state.Focus = 0;
            state.FirstVisible = 0;
            state.Glide.IsPlaced = false;
            Motion::Restart(state.Active);
            ClearMarks(state.Marks);
            state.Carry.IsValid = false;

            if (!folder.empty()) Storage::RequestListing(folder);
        }

        void OpenFocusedRow(FilesState& state, Storage::Path& launch)
        {
            if (state.Focus >= RowCount(state)) return;

            const Row row = RowAt(state.Focus);
            const Storage::Path path = Storage::JoinPath(state.Folder.View(), row.Name);

            if (row.IsDirectory)
            {
                OpenFolder(state, path.View());
                return;
            }

            if (Storage::IsProgram(row.Name)) launch = path;
        }

        void OpenFocusedOptions(const FilesState& state, Storage::Pin& options)
        {
            if (state.Focus >= RowCount(state)) return;

            const Row row = RowAt(state.Focus);
            if (row.IsDirectory || !Storage::IsProgram(row.Name)) return;

            options.File = Storage::JoinPath(state.Folder.View(), row.Name);
            options.Name.Assign(Storage::WithoutProgramEnding(row.Name));
            options.Size = row.Entry->Size;

            Storage::DeviceId device = {};
            if (Storage::FindDevice(state.Folder.View(), device)) options.Device = device;

            if (options.File.IsCut()) options.File.Clear();
        }

        void KeepFocusVisible(FilesState& state, const i32 count)
        {
            const i32 maxFirstVisible = std::max(0, count - VISIBLE_ROWS);

            state.FirstVisible = std::clamp(state.FirstVisible, 0, maxFirstVisible);
            if (state.Focus < state.FirstVisible) state.FirstVisible = state.Focus;
            if (state.Focus >= state.FirstVisible + VISIBLE_ROWS) state.FirstVisible = state.Focus - VISIBLE_ROWS + 1;
        }

        void MoveFocus(FilesState& state, const i32 direction)
        {
            const i32 count = RowCount(state);
            if (count == 0) return;

            state.Focus = (state.Focus + direction + count) % count;
            KeepFocusVisible(state, count);
        }

        // Returns a character of the icon font.
        std::string_view IconOf(const Row& row)
        {
            if (row.IsDirectory) return "F";

            return Storage::IsProgram(row.Name) ? "E" : "D";
        }

        void DrawRowDetails(Gs::DrawList& list, const i32 centreY, const Storage::Entry& entry, const Fonts& fonts)
        {
            if (!entry.IsDirectory)
            {
                DrawTextRight(list, fonts.Detail, SIZE_RIGHT, centreY, Core::FormatByteSize(entry.Size).View(),
                              Palette::TEXT);
            }

            if (entry.Year == 0) return;

            char text[16];

            std::snprintf(text, sizeof(text), "%04u-%02u-%02u", static_cast<unsigned>(entry.Year),
                          static_cast<unsigned>(entry.Month), static_cast<unsigned>(entry.Day));
            DrawTextRight(list, fonts.Detail, DATE_RIGHT, centreY, text, Palette::TEXT);
        }

        void DrawRowName(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 centreY, const std::string_view name,
                          const bool isActive, const float activeSeconds)
        {
            const i32 maxWidth = NAME_RIGHT - NAME_X;

            if (isActive)
            {
                DrawTextMarquee(list, font, NAME_X, centreY, maxWidth, name, Palette::TEXT, activeSeconds);
                return;
            }

            DrawTextFitted(list, font, NAME_X, centreY, maxWidth, name, Palette::TEXT);
        }

        void DrawRow(Gs::DrawList& list, const i32 y, const Row& row, const bool isMarked, const RowLook look,
                     const float activeSeconds, const Fonts& fonts)
        {
            const i32 centreY = y + ROW_HEIGHT / 2;
            const Gs::LoadedFont& nameFont = look == RowLook::PLAIN ? fonts.Body : fonts.BodyStrong;

            DrawMarkBox(list, MARK_X, centreY, isMarked);
            DrawTextMiddle(list, fonts.Icons, ICON_X, centreY, IconOf(row), Palette::DIM);
            DrawRowName(list, nameFont, centreY, row.Name, look == RowLook::FOCUSED, activeSeconds);

            if (row.Entry != nullptr) DrawRowDetails(list, centreY, *row.Entry, fonts);
        }

        void DrawRows(Gs::DrawList& list, const FilesState& state, const bool hasFocus, const Fonts& fonts)
        {
            const i32 count = RowCount(state);
            const RowLook currentLook = hasFocus ? RowLook::FOCUSED : RowLook::SELECTED;

            if (state.Focus < count) DrawRowPane(list, PaneOf(state.Glide), currentLook);

            for (i32 i = 0; i < VISIBLE_ROWS && state.FirstVisible + i < count; i++)
            {
                const i32 index = state.FirstVisible + i;
                const RowLook look = index == state.Focus ? currentLook : RowLook::PLAIN;

                DrawRow(list, ROWS_TOP + i * ROW_HEIGHT, RowAt(index), IsMarked(state.Marks, index), look,
                        Motion::SecondsOf(state.Active), fonts);
            }
        }

        i32 DrawTrackStep(Gs::DrawList& list, const i32 x, const std::string_view name, const bool isCurrent,
                          const Fonts& fonts)
        {
            return DrawChip(list, isCurrent ? fonts.DetailStrong : fonts.Detail, x, TRACK_CENTRE, name, isCurrent);
        }

        // TODO: Cut the left end of the track when the path is wider than the main area.
        void DrawTrack(Gs::DrawList& list, const FilesState& state, const Fonts& fonts)
        {
            if (state.Folder.IsEmpty()) return;

            Storage::DeviceId device = {};
            std::string_view folders = Storage::FoldersOf(state.Folder.View());
            const std::string_view deviceLabel =
                Storage::FindDevice(state.Folder.View(), device) ? Storage::Describe(device).Label : "?";

            i32 x = LEFT;
            x += DrawTrackStep(list, x, deviceLabel, folders.empty(), fonts);

            while (!folders.empty())
            {
                const usize slash = folders.find('/');
                const std::string_view name = folders.substr(0, slash);
                folders = slash == std::string_view::npos ? std::string_view() : folders.substr(slash + 1);

                x += DrawPathLink(list, x, TRACK_CENTRE);
                x += DrawTrackStep(list, x, name, folders.empty(), fonts);
            }
        }

        void DrawItemCount(Gs::DrawList& list, const FilesState& state, const Fonts& fonts)
        {
            char text[40];
            const Storage::ListingState listing = Storage::StateOfListing();

            if (listing == Storage::ListingState::LOADING)
            {
                std::snprintf(text, sizeof(text), "Reading");
            }
            else if (listing == Storage::ListingState::PARTIAL)
            {
                std::snprintf(text, sizeof(text), "Reading %d", static_cast<int>(RowCount(state)));
            }
            else if (listing == Storage::ListingState::FAILED)
            {
                std::snprintf(text, sizeof(text), "Not readable");
            }
            else
            {
                const i32 count = RowCount(state);
                std::snprintf(text, sizeof(text), count == 1 ? "%d item" : "%d items", static_cast<int>(count));

                const usize used = std::strlen(text);
                if (state.Marks.Count > 0)
                {
                    std::snprintf(text + used, sizeof(text) - used, ", %d marked", static_cast<int>(state.Marks.Count));
                }
            }

            DrawTextRight(list, fonts.Small, RIGHT, TRACK_CENTRE, text, Palette::DIM);
        }

        void DrawColumnHeader(Gs::DrawList& list, const Fonts& fonts)
        {
            DrawTextMiddle(list, fonts.Caption, NAME_X, HEADER_CENTRE, "Name", Palette::DIM);
            DrawTextRight(list, fonts.Caption, SIZE_RIGHT, HEADER_CENTRE, "Size", Palette::DIM);
            DrawTextRight(list, fonts.Caption, DATE_RIGHT, HEADER_CENTRE, "Changed", Palette::DIM);
        }
    }

    Storage::SortMode FilesSortOf(const FilesState& state)
    {
        return state.IsSortStepped ? state.SteppedSort : Storage::CurrentSettings().FilesSort;
    }

    void CommitFilesSort(FilesState& state)
    {
        if (!state.IsSortStepped) return;

        state.IsSortStepped = false;

        Storage::Settings settings = Storage::CurrentSettings();
        if (settings.FilesSort == state.SteppedSort) return;

        settings.FilesSort = state.SteppedSort;
        Storage::ChangeSettings(settings);
    }

    void OpenRailRow(FilesState& state, const i32 railRow)
    {
        Storage::DeviceId device = {};
        if (DeviceOfRailRow(railRow, device)) OpenFolder(state, Storage::Describe(device).Root);
    }

    i32 RailRowOf(const FilesState& state)
    {
        Storage::DeviceId device = {};
        if (!Storage::FindDevice(state.Folder.View(), device)) return 0;

        const i32 row = RailRowOfDevice(device);
        return row < 0 ? 0 : row;
    }

    bool IsOpenDeviceGone(const FilesState& state)
    {
        Storage::DeviceId device = {};
        if (!Storage::FindDevice(state.Folder.View(), device)) return false;

        const Storage::DeviceState deviceState = Storage::StateOf(device);
        return deviceState == Storage::DeviceState::ABSENT || deviceState == Storage::DeviceState::REMOVED;
    }

    i32 NextReadyRailRow(const i32 railRow, const i32 direction)
    {
        const i32 count = DeviceRailRowCount();

        for (i32 step = 1; step < count; step++)
        {
            const i32 row = ((railRow + direction * step) % count + count) % count;

            Storage::DeviceId device = {};
            if (DeviceOfRailRow(row, device) && Storage::IsReadable(Storage::StateOf(device))) return row;
        }

        return railRow;
    }

    i32 FirstReadyRailRow()
    {
        for (i32 row = 0; row < DeviceRailRowCount(); row++)
        {
            Storage::DeviceId device = {};
            if (DeviceOfRailRow(row, device) && Storage::IsReadable(Storage::StateOf(device))) return row;
        }

        return 0;
    }

    void RestartFilesMarquee(FilesState& state)
    {
        Motion::Restart(state.Active);
    }

    bool HasFocusedFileRow(const FilesState& state)
    {
        return IsListingReady() && state.Focus < RowCount(state);
    }

    bool TakeFilesMenuRequest(FilesState& state)
    {
        const bool isRequested = state.IsMenuRequested;

        state.IsMenuRequested = false;
        return isRequested;
    }

    void WatchRename(FilesState& state, const std::string_view folder, const std::string_view oldName,
                     const std::string_view newName)
    {
        state.Rename.Phase = RenameWatch::Stage::QUEUED;
        state.Rename.Folder.Assign(folder);
        state.Rename.OldName.Assign(oldName);
        state.Rename.NewName.Assign(newName);
    }

    void RefreshFilesAfterOperation(FilesState& state)
    {
        if (!Storage::TakeFinishedOperation()) return;

        FinishRename(state.Rename);

        ClearMarks(state.Marks);
        state.Carry.IsValid = false;
        if (!state.Folder.IsEmpty()) Storage::RequestListing(state.Folder.View());
    }

    void SyncFiles(FilesState& state)
    {
        Storage::SetListingSort(FilesSortOf(state));
        CarryThroughUpdate(state);
        FocusRenamed(state);

        if (!IsListingReady()) ClearMarks(state.Marks);
        if (Storage::StateOfListing() == Storage::ListingState::LOADING) return;

        const i32 count = RowCount(state);
        state.Focus = std::clamp(state.Focus, 0, std::max(0, count - 1));
        KeepFocusVisible(state, count);
        MoveFocusPane(state.Glide, RowRectOf(state.Focus - state.FirstVisible));
    }

    void UpdateFiles(FilesState& state, const Platform::PadState pad, Storage::Path& launch, Storage::Pin& options)
    {
        const i32 focusBefore = state.Focus;

        if (pad.DidRepeat(Platform::Button::UP)) MoveFocus(state, -1);
        if (pad.DidRepeat(Platform::Button::DOWN)) MoveFocus(state, 1);
        if (pad.WasPressed(Platform::Button::CROSS)) OpenFocusedRow(state, launch);
        if (pad.WasPressed(Platform::Button::TRIANGLE)) OpenFocusedOptions(state, options);
        if (pad.WasPressed(Platform::Button::TRIANGLE)) state.IsMenuRequested = IsListingReady() && !state.Folder.IsEmpty();
        if (pad.WasPressed(Platform::Button::SQUARE) && HasFocusedFileRow(state)) ToggleMark(state.Marks, state.Focus);

        const Storage::Path parent = Storage::ParentOf(state.Folder.View());
        if (pad.WasPressed(Platform::Button::CIRCLE) && !parent.IsEmpty()) OpenFolder(state, parent.View());

        if (state.Focus != focusBefore) Motion::Restart(state.Active);
    }

    void DrawFiles(Gs::DrawList& list, const FilesState& state, const bool hasFocus, const Fonts& fonts)
    {
        if (state.Hex.IsOpen)
        {
            DrawHexView(list, state.Hex, fonts);
            return;
        }

        DrawTrack(list, state, fonts);
        DrawItemCount(list, state, fonts);
        DrawColumnHeader(list, fonts);
        DrawRows(list, state, hasFocus, fonts);
    }

    std::span<const Hint> FilesHints()
    {
        return HINTS;
    }
}
