#pragma once

#include "Gs/DrawList.h"
#include "Motion/Loop.h"
#include "Motion/Timeline.h"
#include "Platform/Pad.h"
#include "Storage/AppCatalogue.h"
#include "Storage/Path.h"
#include "Storage/Pins.h"
#include "Ui/AppsFilter.h"
#include "Ui/ButtonStrip.h"
#include "Ui/FocusGlide.h"
#include "Ui/Fonts.h"

#include <memory>
#include <span>

namespace Ui
{
    struct AppsState
    {
        // The index of the focused app in the apps that the filter shows.
        i32 Focus = 0;

        // `FILTER_ALL` or the index of the device whose apps the grid shows.
        i32 Filter = FILTER_ALL;

        // True if the user asked for the options. `TakeAppsMenuRequest` clears it.
        bool IsMenuRequested = false;
        i32 FirstRow = 0;

        // The time that the focused app has been the active item. The name marquee uses it.
        Motion::Timeline Active;

        FocusGlide Glide;

        // The file of the focused app. A change of the catalogue moves the focus to this file.
        Storage::Path FocusedFile;

        // The `CurrentAppsVersion` of the catalogue that the focus follows.
        u32 CatalogueVersion = 0;

        // The part of a turn that the cube of each app has done. The index is the index in the catalogue. The array has
        // `CubeCount` values, and it is empty until the first app.
        std::unique_ptr<Motion::Spin[]> CubeTurns;
        usize CubeCount = 0;
    };

    // Starts the name marquee again. Call it if the grid gains the focus.
    void RestartAppsMarquee(AppsState& state);

    // Reads new apps from the storage layer. A filter for a device that is not ready becomes `FILTER_ALL`. Keeps the
    // focus on an app that exists.
    void SyncApps(AppsState& state);

    // Turns the cubes by the last step of the clock. The cube of the focused app turns faster.
    void AdvanceAppCubes(AppsState& state);

    // Moves the focus. Sets `launch` to the path of the app if the user starts it. Sets `options` to the focused app if
    // the user asks for its options. Sets `IsMenuRequested` if the user asks for the options.
    void UpdateApps(AppsState& state, Platform::PadState pad, Storage::Path& launch, Storage::Pin& options);

    // The focused app as a pin. Returns an empty pin if the grid shows no app.
    [[nodiscard]] Storage::Pin FocusedAppPin(const AppsState& state);

    // Returns true one time after the user asked for the options.
    [[nodiscard]] bool TakeAppsMenuRequest(AppsState& state);

    // Moves the filter to the previous (-1) or next (1) device that is ready, or to all devices. The focus stays on
    // the same app if the grid still shows it. If not, the focus goes to the first app.
    void StepAppsFilter(AppsState& state, i32 direction);

    // The name of the filter: "All" or the label of the device. The text stays valid while the program runs.
    [[nodiscard]] std::string_view FilterLabelOf(const AppsState& state);

    void DrawApps(Gs::DrawList& list, const AppsState& state, const Fonts& fonts);

    [[nodiscard]] std::span<const Hint> AppsHints();
}
