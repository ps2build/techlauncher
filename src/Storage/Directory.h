#pragma once

#include "Core/FixedString.h"
#include "Storage/Path.h"

namespace Storage
{
    inline constexpr usize MAX_ENTRIES = 2048;

    struct Entry
    {
        Core::FixedString<128> Name;
        u32 Size = 0;

        // The date of the last change. The year 0 shows that the device gave no date.
        u16 Year = 0;
        u8 Month = 0;
        u8 Day = 0;

        bool IsDirectory = false;
    };

    struct Listing
    {
        Path Folder;
        Entry Entries[MAX_ENTRIES];
        usize Count = 0;
    };

    enum class ListingState : u8
    {
        NONE,
        LOADING,

        // The worker has read a part of the folder. The entries are in order, and more entries can come.
        PARTIAL,
        READY,
        FAILED,
    };

    // The frame thread calls this function. It asks the worker thread to read a folder. A new request replaces a
    // request that is not complete. Each request has a generation. The worker drops the result of an older generation.
    void RequestListing(std::string_view folder);

    // The frame thread calls this function one time for each frame. It takes the results that the worker put in the
    // result ring, and then the newest listing of the last request. A listing of an older request is not used.
    void UpdateListing();

    // The state of the last request, as `UpdateListing` last saw it.
    [[nodiscard]] ListingState StateOfListing();

    // The listing of the last request. Do not read it unless `ListingHasEntries` is true.
    [[nodiscard]] const Listing& CurrentListing();

    // True if the state is PARTIAL or READY.
    [[nodiscard]] bool ListingHasEntries();

    // The worker thread calls this function. It reads the requested folder, if there is a request.
    void ServiceListingRequest();
}
