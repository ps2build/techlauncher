#include "Ui/Shell.h"

#include "Core/FixedString.h"
#include "Core/Log.h"
#include "Motion/Timeline.h"
#include "Motion/Tokens.h"
#include "Storage/AppCatalogue.h"
#include "Storage/AppDiscovery.h"
#include "Storage/Config.h"
#include "Storage/FileOps.h"
#include "Storage/HexRead.h"
#include "Storage/LaunchCheck.h"
#include "Storage/Pins.h"
#include "Storage/RomRegion.h"
#include "Storage/Worker.h"
#include "Ui/AppIcon.h"
#include "Ui/Appearance.h"
#include "Ui/AppsMenu.h"
#include "Ui/Backdrop.h"
#include "Ui/ButtonMap.h"
#include "Ui/ButtonStrip.h"
#include "Ui/DeviceRail.h"
#include "Ui/FilesActions.h"
#include "Ui/HomeScene.h"
#include "Ui/OperationReadout.h"
#include "Ui/PinMenu.h"
#include "Ui/TopBar.h"

#include <cstdio>

namespace Ui
{
    namespace
    {
        constexpr i32 SECTION_COUNT = static_cast<i32>(Section::COUNT);

        bool IsWorkerReady()
        {
            return Storage::IsWorkerBooted() && Storage::IsRomRegionPublished();
        }

        // Returns true while the worker loads the modules. The input map depends on the ROM region, thus the shell does
        // not accept input before the worker has read it.
        bool IsWaitingForWorker(ShellState& state)
        {
            if (IsWorkerReady() || state.IsWorkerWaitOver) return false;

            if (!state.BootWait.IsBegun) Motion::RestartWall(state.BootWait);
            if (Motion::SecondsOf(state.BootWait) < Motion::Token::WORKER_WAIT) return true;

            state.IsWorkerWaitOver = true;
            Core::Log("Shell: The worker did not start in time");
            return false;
        }

        i32 Wrap(const i32 value, const i32 count)
        {
            return (value + count) % count;
        }

        Section StepSection(const Section section, const i32 direction)
        {
            return static_cast<Section>(Wrap(static_cast<i32>(section) + direction, SECTION_COUNT));
        }

        // Returns -1 for `previous`, 1 for `next`, and 0 if neither repeated.
        i32 StepOf(const Platform::PadState pad, const Platform::Button previous, const Platform::Button next)
        {
            if (pad.DidRepeat(previous)) return -1;

            return pad.DidRepeat(next) ? 1 : 0;
        }

        // The text is empty if the worker is not reading a device.
        Core::FixedString<64> ActivityText()
        {
            const Storage::AppScanProgress progress = Storage::ProgressOfAppScan();
            if (!progress.IsScanning) return Core::FixedString<64>();

            char text[64];
            std::snprintf(text, sizeof(text),
                          progress.Folders == 1 ? "Reading %s, %u folder" : "Reading %s, %u folders",
                          Storage::Describe(progress.Device).Label, static_cast<unsigned>(progress.Folders));
            return Core::FixedString<64>(text);
        }

        // The devices are the left column of Files only.
        bool HasDeviceRail(const Section section)
        {
            return section == Section::FILES;
        }

        void RestartMarquees(ShellState& state)
        {
            RestartHomeMarquee(state.Home);
            RestartAppsMarquee(state.Apps);
            RestartFilesMarquee(state.Files);
        }

        HelpPage HelpPageOf(const Section section)
        {
            if (section == Section::HOME) return HelpPage::HOME;
            if (section == Section::APPS) return HelpPage::APPS;
            if (section == Section::FILES) return HelpPage::FILES;

            return section == Section::SETTINGS ? HelpPage::SETTINGS : HelpPage::OTHER;
        }

        void UpdateRail(ShellState& state, const Platform::PadState pad)
        {
            RestartMarquees(state);

            const i32 step = StepOf(pad, Platform::Button::UP, Platform::Button::DOWN);
            if (step != 0)
            {
                state.RailFocus = NextReadyRailRow(state.RailFocus, step);
                OpenRailRow(state.Files, state.RailFocus);
            }

            const bool entersMain = pad.WasPressed(Platform::Button::RIGHT) || pad.WasPressed(Platform::Button::CROSS);
            if (entersMain) state.Focus = Pane::MAIN;
        }

        void UpdateFilesPane(ShellState& state, const Platform::PadState pad)
        {
            if (state.Files.Hex.IsOpen)
            {
                Storage::UpdateHexRead();
                UpdateHexView(state.Files.Hex, pad);
                return;
            }

            if (pad.WasPressed(Platform::Button::LEFT))
            {
                state.Focus = Pane::RAIL;
                return;
            }

            UpdateFiles(state.Files, pad, state.Chosen, state.OptionsFor);
            state.RailFocus = RailRowOf(state.Files);
        }

        void UpdateAppsPane(ShellState& state, const Platform::PadState pad)
        {
            UpdateApps(state.Apps, pad, state.Chosen, state.OptionsFor);
        }

        void UpdatePanes(ShellState& state, const Platform::PadState pad)
        {
            if (state.Current == Section::APPS)
            {
                UpdateAppsPane(state, pad);
                return;
            }

            if (state.Focus == Pane::RAIL)
            {
                UpdateRail(state, pad);
                return;
            }

            UpdateFilesPane(state, pad);
        }

        Strip StripOf(const ShellState& state)
        {
            if (state.Entry.IsOpen) return EntryStrip();
            if (state.Confirm.IsOpen) return {ConfirmHints(), {}, false};
            if (state.Help.IsOpen) return HelpStrip();
            if (state.Menu.IsOpen) return {MenuHints(), {}, false};

            if (state.Current == Section::HOME) return HomeStrip(state.Home);
            if (state.Current == Section::FILES) return state.Files.Hex.IsOpen ? HexViewStrip() : Strip{FilesHints(), {}, true};
            if (state.Current == Section::SETTINGS) return SettingsStrip(state.Settings);

            return {state.Current == Section::APPS ? AppsHints() : std::span<const Hint>(), {}, true};
        }

        // Files opens the first ready device when it is shown for the first time.
        void ShowRailFolder(ShellState& state)
        {
            const bool isUnopened = state.Files.Folder.IsEmpty();

            if (isUnopened) state.RailFocus = FirstReadyRailRow();
            if (isUnopened || RailRowOf(state.Files) != state.RailFocus) OpenRailRow(state.Files, state.RailFocus);
        }

        void ChangeSection(ShellState& state, const Platform::PadState pad)
        {
            const Section sectionBefore = state.Current;

            if (state.Home.Reorder.IsHeld || state.Files.Hex.IsOpen) return;

            if (pad.WasPressed(Platform::Button::L1)) state.Current = StepSection(state.Current, -1);
            if (pad.WasPressed(Platform::Button::R1)) state.Current = StepSection(state.Current, 1);
            if (pad.WasPressed(Platform::Button::START)) state.Current = Section::HOME;

            if (state.Current == sectionBefore) return;

            if (sectionBefore == Section::SETTINGS) LeaveSettingsScreen(state.Settings);
            RestartMarquees(state);
            CoverContent(state.Dim);
            if (state.Current == Section::FILES) ShowRailFolder(state);
        }

        // The result of the last operation, on Files and while no operation runs. Empty if the screen shows none.
        Core::FixedString<48> ResultTextShown(const ShellState& state, const Storage::OperationProgress& operation)
        {
            Core::FixedString<48> text;
            if (state.Current != Section::FILES || operation.IsActive) return text;

            const Core::FixedString<48> reason = Storage::ReasonOfLastOperation();

            text.Assign(ResultTextOf(Storage::ResultOfLastOperation(), reason.View()));
            return text;
        }

        void UpdateReadout(ShellState& state)
        {
            const Storage::OperationProgress operation = Storage::ProgressOfOperation();

            UpdateOperationReadout(state.Readout, operation, ResultTextShown(state, operation).View());
        }

        void CoverHexChange(ShellState& state)
        {
            if (state.Files.Hex.IsOpen == state.WasHexOpen) return;

            state.WasHexOpen = state.Files.Hex.IsOpen;
            CoverContent(state.Dim);
        }

        // Files moves to the next ready device when the device of the open folder goes away. An optional device has no
        // row after it goes away, thus Files moves to the first ready device.
        void LeaveRemovedDevice(ShellState& state)
        {
            if (state.Files.Hex.IsOpen || !IsOpenDeviceGone(state.Files)) return;

            const bool isListed = IsOpenDeviceListed(state.Files);
            const i32 current = RailRowOf(state.Files);
            const i32 next = isListed ? NextReadyRailRow(current, 1) : FirstReadyRailRow();
            if (isListed && next == current) return;

            state.RailFocus = next;
            OpenRailRow(state.Files, next);
        }

        // Rows move when an optional device comes or goes, thus the rail focus follows the device of the open folder.
        void SyncRailFocus(ShellState& state)
        {
            if (state.Files.Folder.IsEmpty() || !IsOpenDeviceListed(state.Files)) return;

            state.RailFocus = RailRowOf(state.Files);
        }

        void SyncDeviceSection(ShellState& state)
        {
            LeaveRemovedDevice(state);
            SyncRailFocus(state);
            if (state.Current == Section::APPS) SyncApps(state.Apps);
            if (state.Current == Section::FILES) SyncFiles(state.Files);
            if (state.Current == Section::FILES) MoveFocusPane(state.RailPane, RailRowRect(state.RailFocus));
        }

        void UpdateDeviceSection(ShellState& state, const Platform::PadState pad)
        {
            SyncDeviceSection(state);
            UpdatePanes(state, pad);
            SyncDeviceSection(state);
            if (state.Current == Section::APPS) AdvanceAppCubes(state.Apps);
        }

        void UpdateCurrentSection(ShellState& state, const Platform::PadState pad)
        {
            if (state.Current == Section::HOME)
            {
                UpdateHome(state.Home, pad, state.Chosen, state.OptionsFor);
                return;
            }

            if (state.Current == Section::APPS || HasDeviceRail(state.Current)) UpdateDeviceSection(state, pad);
            if (state.Current == Section::SETTINGS) UpdateSettingsScreen(state.Settings, pad, state.Confirm);
        }

        // Returns true while the first screen waits for the config file. Chooses the first screen when the wait ends.
        bool IsWaitingForConfig(ShellState& state)
        {
            if (!state.IsStarting) return false;
            if (IsWaitingForWorker(state)) return true;

            if (!state.StartWait.IsBegun) Motion::RestartWall(state.StartWait);

            const bool isLoaded = Storage::IsConfigLoaded();
            const bool isTimedOut = Motion::SecondsOf(state.StartWait) >= Motion::Token::CONFIG_WAIT;
            if (!isLoaded && !isTimedOut) return true;

            if (!isLoaded) Core::Log("Shell: The config file was not read in time, Apps is the first screen");

            state.Current = Storage::PinCount() > 0 ? Section::HOME : Section::APPS;
            state.IsStarting = false;
            return false;
        }

        // Returns true if the worker published a new app catalogue.
        bool SyncStorage()
        {
            Storage::UpdateConfig();

            const bool hasNewApps = Storage::UpdateAppCatalogue();
            Storage::UpdatePinDetails(Storage::CurrentApps(), hasNewApps);
            return hasNewApps;
        }

        // The menu takes the input while it is open. Returns the input that the screens get.
        Platform::PadState UpdateMenuInput(ShellState& state, const Platform::PadState input)
        {
            if (!state.Menu.IsOpen) return input;

            const MenuAction action = UpdateMenu(state.Menu, input);

            RunPinAction(action, state.MenuPin);
            if (state.Current == Section::FILES)
            {
                RunFilesAction(action, state.Files, state.Confirm, state.Entry, state.Menu, state.MenuPin);
            }

            if (state.Current == Section::APPS) RunAppsAction(action, state.Apps, state.Menu, state.MenuPin);

            if (!state.Menu.IsOpen && state.Current == Section::FILES) CommitFilesSort(state.Files);
            return Platform::PadState{};
        }

        // The dialog takes the input while it is open. Returns the input that the menu and the screens get.
        Platform::PadState UpdateConfirmInput(ShellState& state, const Platform::PadState input)
        {
            if (!state.Confirm.IsOpen) return input;

            const ConfirmChoice choice = UpdateConfirm(state.Confirm, input);

            if (!AnswerSettingsConfirm(state.Settings, choice)) AnswerFilesConfirm(choice);
            return Platform::PadState{};
        }

        // The entry takes the input while it is open. Returns the input that the dialog, the menu and the screens get.
        Platform::PadState UpdateEntryInput(ShellState& state, const Platform::PadState input)
        {
            if (!state.Entry.IsOpen) return input;

            AnswerFilesEntry(UpdateEntry(state.Entry, input), state.Entry, state.Files);
            return Platform::PadState{};
        }

        void OpenRequestedMenu(ShellState& state)
        {
            if (state.Current == Section::FILES && TakeFilesMenuRequest(state.Files))
            {
                state.MenuPin = state.OptionsFor;
                OpenFilesMenu(state.Menu, state.Files, state.MenuPin);
                state.OptionsFor = Storage::Pin();
                return;
            }

            if (state.Current == Section::APPS && TakeAppsMenuRequest(state.Apps))
            {
                state.MenuPin = state.OptionsFor;
                OpenAppsMenu(state.Menu, state.Apps, state.MenuPin);
                state.OptionsFor = Storage::Pin();
                return;
            }

            if (state.OptionsFor.File.IsEmpty()) return;

            state.MenuPin = state.OptionsFor;
            OpenPinMenu(state.Menu, state.MenuPin);
            state.OptionsFor = Storage::Pin();
        }

        // The veil fades in while the worker opens the program and checks its headers.
        void BeginLaunch(ShellState& state)
        {
            if (state.Chosen.IsEmpty()) return;

            state.Pending = state.Chosen;
            state.Chosen.Clear();
            state.OptionsFor = Storage::Pin();
            state.Files.IsMenuRequested = false;
            state.Apps.IsMenuRequested = false;
            state.Menu.IsOpen = false;
            CommitFilesSort(state.Files);

            CoverVeil(state.Fade);
            Storage::RequestLaunchCheck(state.Pending.View());
        }

        // The program starts when the veil has faded in and the check is done. The shell does not take a second program
        // before that.
        void FinishLaunch(ShellState& state)
        {
            if (state.Pending.IsEmpty() || !IsVeilCovered(state.Fade)) return;
            if (Storage::StateOfLaunchCheck() != Storage::LaunchCheckState::DONE) return;

            const Launch::ElfCheckResult result = Storage::ResultOfLaunchCheck();
            Storage::ClearLaunchCheck();

            if (result == Launch::ElfCheckResult::OK)
            {
                state.Launch = state.Pending;
            }
            else
            {
                // TODO: Show the reason on an error screen. The design does not have this screen yet.
                if (result == Launch::ElfCheckResult::FILE_MISSING) ShowLaunchNotice(state.Notice, state.Pending.View());

                Core::Log("Launch: Cannot start %s: %s", state.Pending.CStr(), Launch::DescribeElfCheck(result));
                RevealVeil(state.Fade);
            }

            state.Pending.Clear();
        }

        void ScheduleLaunch(ShellState& state)
        {
            BeginLaunch(state);
            FinishLaunch(state);
        }

        void DrawBackground(Gs::DrawList& list, const ShellState& state)
        {
            if (state.Current != Section::HOME || !HasHomeScene())
            {
                DrawBackdrop(list);
                return;
            }

            DrawGround(list);
            DrawHomeScene(list);
            DrawBands(list);
        }
    }

    void StartShell(ShellState& state, const bool isWorkerUsed)
    {
        state.Fade = StartVeil();
        state.IsWorkerWaitOver = !isWorkerUsed;
    }

    void ResumeShell(ShellState& state)
    {
        state.Launch.Clear();
        Storage::ClearLaunchCheck();
        RevealVeil(state.Fade);
    }

    void UpdateShell(ShellState& state, const Platform::PadState pad)
    {
        state.HasNewData = SyncStorage();
        UpdateAppIcons();
        ApplyAppearance();
        ApplyButtonMap();
        if (!state.Menu.IsOpen && !state.Confirm.IsOpen && !state.Entry.IsOpen) RefreshFilesAfterOperation(state.Files);

        const bool isWaiting = IsWaitingForConfig(state);
        if (isWaiting) HoldVeil(state.Fade);

        AdvanceVeil(state.Fade);

        const bool isAccepting = IsVeilAcceptingInput(state.Fade) && !isWaiting;
        const Platform::PadState entryInput = UpdateEntryInput(state, isAccepting ? pad : Platform::PadState{});
        const Platform::PadState dialogInput = UpdateConfirmInput(state, entryInput);
        const Platform::PadState menuInput = UpdateMenuInput(state, dialogInput);
        const Platform::PadState screenInput = UpdateHelp(state.Help, menuInput);

        ChangeSection(state, screenInput);
        UpdateCurrentSection(state, screenInput);
        ScheduleLaunch(state);
        OpenRequestedMenu(state);
        CoverHexChange(state);
        UpdateContentDim(state.Dim, state.Help.IsOpen || state.Confirm.IsOpen || state.Entry.IsOpen);
        UpdateReadout(state);
        UpdateLaunchNotice(state.Notice);
    }

    void DrawShell(Gs::DrawList& list, const ShellState& state, const Fonts& fonts)
    {
        DrawBackground(list, state);
        DrawTopBar(list, state.Current, fonts);

        if (state.Current == Section::HOME) DrawHome(list, state.Home, fonts);
        if (HasDeviceRail(state.Current))
        {
            DrawDeviceRail(list, state.RailFocus, state.Focus == Pane::RAIL, state.RailPane, fonts);
        }

        if (state.Current == Section::APPS)
        {
            DrawApps(list, state.Apps, fonts);
        }

        if (state.Current == Section::FILES) DrawFiles(list, state.Files, state.Focus == Pane::MAIN, fonts);

        if (state.Current == Section::SETTINGS) DrawSettingsScreen(list, state.Settings, fonts);

        DrawContentDim(list, state.Dim);
        DrawMenu(list, state.Menu, fonts);
        DrawHelp(list, state.Help, HelpPageOf(state.Current), fonts);
        DrawConfirm(list, state.Confirm, fonts);
        DrawEntry(list, state.Entry, fonts);

        const Storage::OperationProgress operation = Storage::ProgressOfOperation();
        const bool isActivityHidden = operation.IsActive || IsLaunchNoticeShown(state.Notice);
        DrawButtonStrip(list, StripOf(state), isActivityHidden ? "" : ActivityText().View(),
                        MeasureOperationReadout(operation, fonts), fonts);
        DrawLaunchNotice(list, state.Notice, fonts);
        DrawOperationReadout(list, state.Readout, operation, fonts);
        DrawOperationResult(list, state.Readout, ResultTextShown(state, operation).View(), fonts);
        DrawVignette(list);
        DrawVeil(list, state.Fade);
    }
}
