#include "Storage/Directory.h"

#include "Core/Log.h"
#include "Core/Sort.h"
#include "Core/SpscRing.h"
#include "Platform/Lock.h"
#include "Storage/AppCatalogue.h"
#include "Storage/BatchReader.h"
#include "Storage/CardClock.h"
#include "Storage/EntryOrder.h"
#include "Storage/FileDate.h"
#include "Storage/FileName.h"
#include "Storage/FolderAccess.h"
#include "Storage/Monitor.h"
#include "Storage/Worker.h"

#include <algorithm>
#include <memory>

namespace Storage
{
    namespace
    {
        struct ListingResult
        {
            u32 Generation = 0;
            ListingState State = ListingState::NONE;
        };

        enum class ReadOutcome : u8
        {
            DONE,
            FAILED,

            // The request is not the newest, or a launch waits for the worker. The listing is not published.
            STOPPED,
        };

        // The lock guards the values that the two threads share. The frame thread writes `requestedFolder` and adds 1
        // to `requestCount` for each request. The worker writes `published` and the values that go with it.
        Platform::Lock lock;
        Path requestedFolder;
        volatile u32 requestCount = 0;
        Listing published;
        u32 publishedFor = 0;
        ListingState publishedState = ListingState::NONE;

        // The frame thread writes the order that it wants. The worker reads it.
        volatile u8 wantedSort = static_cast<u8>(SortMode::NAME);

        // The worker puts one result in the ring each time it publishes. The frame thread takes them.
        Core::SpscRing<ListingResult, 64> results;

        // Only the worker thread uses these values. `workerListing` has the entries in the order of the device.
        // `workerOrder` has their indices in the order `workerSortedBy`. `titles` has the title of each entry in
        // `workerListing`, for the first `titledCount` entries. The titles point into `titleApps`. `isListingFinal` is
        // true if the worker published the whole listing of the last request.
        Listing workerListing;
        u32 servedCount = 0;
        u16 workerOrder[MAX_ENTRIES];
        SortMode workerSortedBy = SortMode::NAME;
        std::string_view titles[MAX_ENTRIES];
        usize titledCount = 0;
        std::shared_ptr<const AppCatalogue> titleApps;
        u32 titleVersion = 0;
        bool isListingFinal = false;

        // Only the frame thread uses these values. `askedCount` is the `requestCount` of the last request.
        Listing current;
        ListingState currentState = ListingState::NONE;
        u32 listingUpdates = 0;
        u32 askedCount = 0;

        bool IsNavigationEntry(const std::string_view name)
        {
            return name == "." || name == "..";
        }

        void CopyListing(Listing& to, const Listing& from)
        {
            to.Folder = from.Folder;
            to.Count = from.Count;
            to.SortedBy = from.SortedBy;
            std::copy(from.Entries, from.Entries + from.Count, to.Entries);
        }

        bool IsStopped(const u32 generation)
        {
            return generation != requestCount || IsWorkerPauseRequested();
        }

        SortMode WantedSort()
        {
            return static_cast<SortMode>(wantedSort);
        }

        // The title of the program or the program folder that the entry is. Returns the name if the catalogue has none.
        std::string_view TitleOf(const Entry& entry)
        {
            const std::string_view name = entry.Name.View();
            if (!titleApps) return name;

            const Path path = JoinPath(workerListing.Folder.View(), name);
            if (path.IsCut()) return name;

            const usize index = entry.IsDirectory ? titleApps->FindInFolder(path.View()) : titleApps->Find(path.View());

            return index < titleApps->Count() ? titleApps->At(index).Name : name;
        }

        void ResolveTitles()
        {
            for (; titledCount < workerListing.Count; titledCount++)
            {
                titles[titledCount] = TitleOf(workerListing.Entries[titledCount]);
            }
        }

        // Sorts the indices from `first` on, and merges them into the indices before `first`.
        void SortRange(const SortMode mode, const usize first)
        {
            const bool isTitled = mode == SortMode::TITLE;
            const auto comesBefore = [mode, isTitled](const u16 left, const u16 right)
            {
                return EntryComesBefore(mode, workerListing.Entries[left], isTitled ? titles[left] : std::string_view(),
                                        workerListing.Entries[right], isTitled ? titles[right] : std::string_view());
            };

            for (usize i = first; i < workerListing.Count; i++)
            {
                workerOrder[i] = static_cast<u16>(i);
            }

            Core::Sort(workerOrder + first, workerListing.Count - first, comesBefore);
            std::inplace_merge(workerOrder, workerOrder + first, workerOrder + workerListing.Count, comesBefore);
        }

        // Sorts the entries from `first` on, and merges them into the entries before `first`. A change of the wanted
        // order sorts all entries.
        void SortNewEntries(usize first)
        {
            const SortMode mode = WantedSort();

            if (mode == SortMode::TITLE) ResolveTitles();

            if (mode != workerSortedBy)
            {
                first = 0;
                workerSortedBy = mode;
            }

            SortRange(mode, first);
        }

        void StartSorting()
        {
            titleVersion = TakePublishedApps(titleApps);
            titledCount = 0;
            workerSortedBy = WantedSort();
        }

        void CopyInOrder(Listing& to)
        {
            to.Folder = workerListing.Folder;
            to.Count = workerListing.Count;
            to.SortedBy = workerSortedBy;

            for (usize i = 0; i < workerListing.Count; i++)
            {
                to.Entries[i] = workerListing.Entries[workerOrder[i]];
            }
        }

        bool Publish(const u32 generation, const ListingState state)
        {
            {
                const Platform::ScopedLock scope(lock);

                if (generation != requestCount) return false;

                CopyInOrder(published);
                publishedFor = generation;
                publishedState = state;
            }

            // A full ring holds results that the frame thread has not taken. It reads the newest listing for them.
            (void)results.Push({generation, state});
            return true;
        }

        void ReadDetails(const Path& folder, Entry& entry)
        {
            const Path path = JoinPath(folder.View(), entry.Name.View());
            EntryInfo info;
            if (!ReadEntryInfo(path, info)) return;

            entry.IsDirectory = info.Kind == EntryKind::FOLDER;
            entry.Size = static_cast<u32>(info.Size);
            entry.Year = info.Modified.Year;
            entry.Month = info.Modified.Month;
            entry.Day = info.Modified.Day;
        }

        // The path for a folder that the monitor does not serve.
        ReadOutcome ReadFolderDirect(const Path& folder, const u32 generation)
        {
            FolderReader reader;
            if (!reader.Open(folder))
            {
                Core::Log("Storage: Failed to open %s", folder.CStr());
                return ReadOutcome::FAILED;
            }

            while (reader.Next() == FolderRead::ENTRY)
            {
                if (IsNavigationEntry(reader.Name())) continue;

                if (IsStopped(generation)) return ReadOutcome::STOPPED;

                if (workerListing.Count == MAX_ENTRIES)
                {
                    Core::Log("Storage: %s has more than %u entries", folder.CStr(), static_cast<unsigned>(MAX_ENTRIES));
                    break;
                }

                Entry& entry = workerListing.Entries[workerListing.Count];
                entry = Entry();
                entry.Name.Assign(reader.Name());
                entry.IsDirectory = reader.Kind() == EntryKind::FOLDER;
                entry.Id = static_cast<u16>(workerListing.Count);

                if (entry.Name.IsCut())
                {
                    Core::Log("Storage: A name in %s is too long", folder.CStr());
                    continue;
                }

                ReadDetails(folder, entry);
                workerListing.Count++;
            }

            SortNewEntries(0);
            return ReadOutcome::DONE;
        }

        // The memory card entries have the time of the console clock. The other devices have the local time.
        Stamp LocalStamp(const BatchItem& item, const i32 shiftMinutes)
        {
            Stamp stamp;
            stamp.Year = item.Year;
            stamp.Month = item.Month;
            stamp.Day = item.Day;
            stamp.Hour = item.Hour;
            stamp.Minute = item.Minute;

            return AddMinutes(stamp, shiftMinutes);
        }

        // Returns false if the listing is full. `shiftMinutes` is added to the time of each entry.
        bool AppendBatch(const monitor_batch& batch, const i32 shiftMinutes)
        {
            const usize first = workerListing.Count;
            BatchReader reader(batch);
            BatchItem item;

            while (reader.Next(item))
            {
                if (workerListing.Count == MAX_ENTRIES) break;

                Entry& entry = workerListing.Entries[workerListing.Count];
                entry = Entry();
                entry.Name.Assign(item.Name);
                entry.Size = item.Size;
                const Stamp stamp = LocalStamp(item, shiftMinutes);
                entry.Year = stamp.Year;
                entry.Month = stamp.Month;
                entry.Day = stamp.Day;
                entry.IsDirectory = item.IsDirectory;
                entry.Id = static_cast<u16>(workerListing.Count);

                if (!entry.Name.IsCut()) workerListing.Count++;
            }

            SortNewEntries(first);
            return workerListing.Count < MAX_ENTRIES;
        }

        ReadOutcome ReadFolderFromMonitor(const Path& folder, const DeviceId device, const u32 generation)
        {
            static monitor_batch batch;
            u32 cursor = 0;
            const i32 shiftMinutes = Describe(device).CardPort >= 0 ? CardClockShiftMinutes() : 0;

            for (;;)
            {
                if (IsStopped(generation))
                {
                    if (cursor > 0) AbandonListing(device);

                    return ReadOutcome::STOPPED;
                }

                if (ReadBatch(device, folder.View(), generation, cursor, batch) != BatchResult::OK)
                {
                    Core::Log("Storage: Failed to read %s", folder.CStr());
                    return ReadOutcome::FAILED;
                }

                const bool hasRoom = AppendBatch(batch, shiftMinutes);
                cursor = batch.next_cursor;

                if (batch.is_last) return ReadOutcome::DONE;

                if (!hasRoom)
                {
                    Core::Log("Storage: %s has more than %u entries", folder.CStr(), static_cast<unsigned>(MAX_ENTRIES));
                    AbandonListing(device);
                    return ReadOutcome::DONE;
                }

                if (!Publish(generation, ListingState::PARTIAL)) return ReadOutcome::STOPPED;
            }
        }

        ReadOutcome ReadFolder(const Path& folder, const u32 generation)
        {
            workerListing.Folder = folder;
            workerListing.Count = 0;
            StartSorting();

            DeviceId device = DeviceId::MEMORY_CARD_1;
            const bool isServed = FindDevice(folder.View(), device) && IsServedByMonitor(device);

            return isServed ? ReadFolderFromMonitor(folder, device, generation) : ReadFolderDirect(folder, generation);
        }

        // Returns false if there is no request that the worker did not serve. A new request replaces an older one.
        bool TakeRequest(Path& folder, u32& serving)
        {
            const Platform::ScopedLock scope(lock);

            if (servedCount == requestCount) return false;

            folder = requestedFolder;
            serving = requestCount;
            servedCount = serving;
            return true;
        }

        // True if the frame thread wants another order, or the titles of the listing are older than the catalogue.
        bool IsResortWanted()
        {
            if (workerSortedBy != WantedSort()) return true;

            return workerSortedBy == SortMode::TITLE && titleVersion != PublishedAppsVersion();
        }

        // Sorts the entries again if `IsResortWanted`, and publishes the listing.
        void ResortIfWanted()
        {
            if (!isListingFinal || !IsResortWanted()) return;

            StartSorting();
            if (workerSortedBy == SortMode::TITLE) ResolveTitles();
            SortRange(workerSortedBy, 0);

            if (!Publish(servedCount, ListingState::READY)) return;

            Core::Log("Storage: Sorted %s, order %u, titles %u", workerListing.Folder.CStr(),
                      static_cast<unsigned>(workerSortedBy), static_cast<unsigned>(titleVersion));
        }

        // A launch stopped the read of the newest request. Returns true if the worker must serve the request again.
        bool RequeueIfCurrent(const u32 serving)
        {
            const Platform::ScopedLock scope(lock);

            if (serving != requestCount) return false;

            servedCount = serving - 1;
            return true;
        }
    }

    void RequestListing(const std::string_view folder)
    {
        const Platform::ScopedLock scope(lock);

        requestedFolder.Assign(folder);
        requestCount = requestCount + 1;
        askedCount = requestCount;
        currentState = ListingState::LOADING;
    }

    void UpdateListing()
    {
        bool isNewer = false;
        ListingResult result;

        while (results.Pop(result))
        {
            if (result.Generation == askedCount) isNewer = true;
        }

        if (!isNewer) return;

        const Platform::ScopedLock scope(lock);

        if (publishedFor != askedCount) return;

        CopyListing(current, published);
        currentState = publishedState;
        listingUpdates = listingUpdates + 1;
    }

    void SetListingSort(const SortMode mode)
    {
        wantedSort = static_cast<u8>(mode);
    }

    bool IsListingUpdateWaiting()
    {
        return !results.IsEmpty();
    }

    u32 ListingUpdateCount()
    {
        return listingUpdates;
    }

    ListingState StateOfListing()
    {
        return currentState;
    }

    bool ListingHasEntries()
    {
        return currentState == ListingState::PARTIAL || currentState == ListingState::READY;
    }

    const Listing& CurrentListing()
    {
        return current;
    }

    void ServiceListingRequest()
    {
        Path folder;
        u32 serving = 0;

        while (TakeRequest(folder, serving))
        {
            isListingFinal = false;

            const ReadOutcome outcome = ReadFolder(folder, serving);
            if (outcome == ReadOutcome::STOPPED)
            {
                if (!RequeueIfCurrent(serving)) continue;

                return;
            }

            const bool isRead = outcome == ReadOutcome::DONE;
            if (!Publish(serving, isRead ? ListingState::READY : ListingState::FAILED)) continue;

            isListingFinal = isRead;

            Core::Log("Storage: Read %s, %u entries", folder.CStr(), static_cast<unsigned>(workerListing.Count));
        }

        ResortIfWanted();
    }
}
