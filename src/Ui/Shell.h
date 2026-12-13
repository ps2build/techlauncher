#pragma once

#include "Core/Types.h"
#include "Gs/DrawList.h"
#include "Motion/Timeline.h"
#include "Platform/Pad.h"
#include "Storage/Path.h"
#include "Storage/Pins.h"
#include "Ui/AppsScreen.h"
#include "Ui/ConfirmDialog.h"
#include "Ui/ContentDim.h"
#include "Ui/FilesScreen.h"
#include "Ui/FocusGlide.h"
#include "Ui/Fonts.h"
#include "Ui/HelpOverlay.h"
#include "Ui/HomeScreen.h"
#include "Ui/LaunchNotice.h"
#include "Ui/OperationReadout.h"
#include "Ui/OptionsMenu.h"
#include "Ui/TextEntry.h"
#include "Ui/SettingsScreen.h"
#include "Ui/Veil.h"

namespace Ui
{
    enum class Section : u8
    {
        HOME,
        APPS,
        FILES,
        SETTINGS,
        COUNT,
    };

    // Left and Right move the focus between the panes. Up and Down move in the pane that has the focus.
    enum class Pane : u8
    {
        RAIL,
        MAIN,
    };

    struct ShellState
    {
        Section Current = Section::APPS;
        Pane Focus = Pane::RAIL;

        // The current row of the device rail of Files. Row 0 is the first device.
        i32 RailFocus = 0;

        // The pane of the focused row of the device rail.
        FocusGlide RailPane;

        HomeState Home;
        AppsState Apps;
        FilesState Files;
        SettingsState Settings;

        // The dark layer over the area between the bands while an overlay is open.
        ContentDim Dim;

        // True if the hex view was open in the last loop. A change covers the content area.
        bool WasHexOpen = false;

        // The black layer over the whole frame.
        Veil Fade;

        // True in a frame where the worker published a new app catalogue.
        bool HasNewData = false;

        // True until the shell has chosen the first screen. The veil stays black until then.
        bool IsStarting = true;

        // The time since the worker loaded the device modules, while `IsStarting` is true.
        Motion::Timeline StartWait;

        // The time since the program started, while `IsStarting` is true.
        Motion::Timeline BootWait;

        // True after the wait for the worker ended, or if no worker runs.
        bool IsWorkerWaitOver = false;

        // The menu of the focused item. While it is open, the screens take no input.
        OptionsMenu Menu;

        // The list of controls. While it is open, the screens take no input.
        HelpOverlay Help;

        // The question over the dimmed content area. While it is open, the screens and the menu take no input.
        ConfirmDialog Confirm;

        // The grid of keys over the dimmed content area. While it is open, the screens, the menu and the dialog take no
        // input.
        TextEntry Entry;

        // The item that the open menu acts on.
        Storage::Pin MenuPin;

        // The item that a screen offers for a menu in this frame. Its file is empty if there is none.
        Storage::Pin OptionsFor;

        // The program that the user chose to start. Empty if there is none. The launch is not in progress until the
        // veil has begun to fade in.
        Storage::Path Chosen;

        // The program that waits for the end of the fade in and of the check of its file. Empty if there is none.
        Storage::Path Pending;

        // The notice that a program did not open.
        LaunchNotice Notice;

        // The fades of the progress text and of the result text of a file operation.
        OperationReadoutState Readout;

        // The program to start now. Empty if there is none. The caller starts it and then calls `ResumeShell`.
        Storage::Path Launch;
    };

    // Sets the veil. The first screen is chosen when the config file has been read, or after a short wait: Home if a
    // program is pinned, if not Apps. If `isWorkerUsed` is false, no worker runs, and the shell does not wait for it.
    void StartShell(ShellState& state, bool isWorkerUsed = true);

    // Call this if the program in `Launch` did not start. The veil fades out and the screens work again.
    void ResumeShell(ShellState& state);

    void UpdateShell(ShellState& state, Platform::PadState pad);
    void DrawShell(Gs::DrawList& list, const ShellState& state, const Fonts& fonts);
}
