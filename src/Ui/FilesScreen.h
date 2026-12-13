#pragma once

#include "Gs/DrawList.h"
#include "Motion/Timeline.h"
#include "Platform/Pad.h"
#include "Storage/Path.h"
#include "Storage/Pins.h"
#include "Storage/SortMode.h"
#include "Ui/ButtonStrip.h"
#include "Ui/FocusGlide.h"
#include "Ui/Fonts.h"
#include "Ui/HexView.h"
#include "Ui/MarkSet.h"
#include "Ui/SortCarry.h"

#include <span>

namespace Ui
{
    struct FilesState
    {
        // The open folder. The empty string means that no device is open yet.
        Storage::Path Folder;
        i32 Focus = 0;
        i32 FirstVisible = 0;

        // The time that the focused row has been the active item. The name marquee uses it.
        Motion::Timeline Active;

        FocusGlide Glide;

        // The marked rows of the open folder. A change of folder clears them.
        MarkSet Marks;

        // The focus and the marks that wait for the worker to sort the listing again.
        SortCarry Carry;

        // The order that the user stepped in the options menu. `CommitFilesSort` saves it in the settings.
        bool IsSortStepped = false;
        Storage::SortMode SteppedSort = Storage::SortMode::NAME;

        // True if the user asked for the options of the focused row. `TakeFilesMenuRequest` clears it.
        bool IsMenuRequested = false;

        // The viewer of one file. While it is open, it takes the main area and the input of Files.
        HexViewState Hex;
    };

    // The order of the rows: the order that the user stepped in the menu, or else the setting.
    [[nodiscard]] Storage::SortMode FilesSortOf(const FilesState& state);

    // Saves the order that the user stepped in the menu. Call it when the menu closes.
    void CommitFilesSort(FilesState& state);

    // Starts the name marquee again. Call it if the list gains the focus.
    void RestartFilesMarquee(FilesState& state);

    // Opens the root of the device in rail row `railRow`. The rail has one row for each device.
    void OpenRailRow(FilesState& state, i32 railRow);

    // The rail row of the open folder.
    [[nodiscard]] i32 RailRowOf(const FilesState& state);

    // The rail row of the first device that is ready. Row 0 if no device is ready.
    [[nodiscard]] i32 FirstReadyRailRow();

    // The next rail row in `direction` whose device is ready. `railRow` if no other device is ready.
    [[nodiscard]] i32 NextReadyRailRow(i32 railRow, i32 direction);

    // Takes the listing of the open folder from the storage layer and keeps the focus on a row that exists. Call it one
    // time for each frame.
    void SyncFiles(FilesState& state);

    // True if the open folder has listed rows, and the focus is on one of them.
    [[nodiscard]] bool HasFocusedFileRow(const FilesState& state);

    // Returns true one time after the user asked for the options of the focused row.
    [[nodiscard]] bool TakeFilesMenuRequest(FilesState& state);

    // Call it one time for each frame, in every section. Reads the open folder again after a file operation ended and
    // clears the marks.
    void RefreshFilesAfterOperation(FilesState& state);

    // Sets `launch` to the path of a program if the user starts it. Sets `options` to the focused item if the user asks
    // for its options and the item is a program.
    void UpdateFiles(FilesState& state, Platform::PadState pad, Storage::Path& launch, Storage::Pin& options);

    // `hasFocus` shows if the list is the pane that the controller moves in.
    void DrawFiles(Gs::DrawList& list, const FilesState& state, bool hasFocus, const Fonts& fonts);

    [[nodiscard]] std::span<const Hint> FilesHints();
}
