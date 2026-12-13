#pragma once

#include "Storage/AppList.h"

#include <memory>

namespace Storage
{
    // The programs that the screens show.
    using AppCatalogue = AppList;

    // The worker thread calls this function. It replaces the catalogue that the frame thread reads. The frame thread
    // keeps the catalogue that it got until it calls `UpdateAppCatalogue`.
    void PublishApps(std::shared_ptr<const AppCatalogue> apps);

    // The worker thread calls this function. It sets `apps` to the catalogue that the last `PublishApps` set, or to an
    // empty pointer if there is none, and returns the version of that catalogue. The worker keeps the pointer for as
    // long as it reads the catalogue. The old value of `apps` is released inside the lock.
    u32 TakePublishedApps(std::shared_ptr<const AppCatalogue>& apps);

    // The version of the catalogue that the last `PublishApps` set. It changes each time `PublishApps` is called.
    [[nodiscard]] u32 PublishedAppsVersion();

    // The frame thread calls this function one time for each frame. It takes the published catalogue if it changed.
    // Returns true if `CurrentApps` changed.
    bool UpdateAppCatalogue();

    [[nodiscard]] const AppCatalogue& CurrentApps();

    // The number changes each time `UpdateAppCatalogue` takes a new catalogue.
    [[nodiscard]] u32 CurrentAppsVersion();
}
