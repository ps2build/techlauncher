#include "Storage/Directory.h"

#include "Core/Log.h"
#include "Core/SpscRing.h"
#include "Platform/Lock.h"
#include "Storage/BatchReader.h"
#include "Storage/CardClock.h"
#include "Storage/FileDate.h"
#include "Storage/FileName.h"
#include "Storage/HostStamp.h"
#include "Storage/Monitor.h"
#include "Storage/Worker.h"

#include <algorithm>

#include <dirent.h>
#include <sys/stat.h>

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

        // The worker puts one result in the ring each time it publishes. The frame thread takes them.
        Core::SpscRing<ListingResult, 64> results;

        // Only the worker thread uses these values.
        Listing workerListing;
        u32 servedCount = 0;

        // Only the frame thread uses these values. `askedCount` is the `requestCount` of the last request.
        Listing current;
        ListingState currentState = ListingState::NONE;
        u32 askedCount = 0;

        bool IsNavigationEntry(const std::string_view name)
        {
            return name == "." || name == "..";
        }

        // Folders come first. Names are in alphabetical order, and the case of a letter makes no difference.
        bool ComesBefore(const Entry& left, const Entry& right)
        {
            if (left.IsDirectory != right.IsDirectory) return left.IsDirectory;

            return CompareNames(left.Name.View(), right.Name.View()) < 0;
        }

        void CopyListing(Listing& to, const Listing& from)
        {
            to.Folder = from.Folder;
            to.Count = from.Count;
            std::copy(from.Entries, from.Entries + from.Count, to.Entries);
        }

        bool IsStopped(const u32 generation)
        {
            return generation != requestCount || IsWorkerPauseRequested();
        }

        // Sorts the entries from `first` on, and merges them into the entries before `first`.
        void SortNewEntries(Listing& listing, const usize first)
        {
            Entry* const begin = listing.Entries;

            std::sort(begin + first, begin + listing.Count, ComesBefore);
            std::inplace_merge(begin, begin + first, begin + listing.Count, ComesBefore);
        }

        bool Publish(const u32 generation, const ListingState state)
        {
            {
                const Platform::ScopedLock scope(lock);

                if (generation != requestCount) return false;

                CopyListing(published, workerListing);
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
            struct stat details = {};
            if (stat(path.CStr(), &details) != 0) return;

            entry.IsDirectory = S_ISDIR(details.st_mode);
            entry.Size = static_cast<u32>(details.st_size);

            Stamp stamp;
            if (!ReadHostStamp(path.CStr(), stamp)) return;

            entry.Year = stamp.Year;
            entry.Month = stamp.Month;
            entry.Day = stamp.Day;
        }

        // The path for a folder that the monitor does not serve.
        ReadOutcome ReadFolderDirect(const Path& folder, const u32 generation)
        {
            DIR* const directory = opendir(folder.CStr());
            if (directory == nullptr)
            {
                Core::Log("Storage: Failed to open %s", folder.CStr());
                return ReadOutcome::FAILED;
            }

            while (const dirent* const item = readdir(directory))
            {
                if (IsNavigationEntry(item->d_name)) continue;

                if (IsStopped(generation))
                {
                    closedir(directory);
                    return ReadOutcome::STOPPED;
                }

                if (workerListing.Count == MAX_ENTRIES)
                {
                    Core::Log("Storage: %s has more than %u entries", folder.CStr(), static_cast<unsigned>(MAX_ENTRIES));
                    break;
                }

                Entry& entry = workerListing.Entries[workerListing.Count];
                entry = Entry();
                entry.Name.Assign(item->d_name);
                entry.IsDirectory = item->d_type == DT_DIR;

                if (entry.Name.IsCut())
                {
                    Core::Log("Storage: A name in %s is too long", folder.CStr());
                    continue;
                }

                ReadDetails(folder, entry);
                workerListing.Count++;
            }

            closedir(directory);
            SortNewEntries(workerListing, 0);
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

                if (!entry.Name.IsCut()) workerListing.Count++;
            }

            SortNewEntries(workerListing, first);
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
            const ReadOutcome outcome = ReadFolder(folder, serving);
            if (outcome == ReadOutcome::STOPPED)
            {
                if (!RequeueIfCurrent(serving)) continue;

                return;
            }

            const bool isRead = outcome == ReadOutcome::DONE;
            if (!Publish(serving, isRead ? ListingState::READY : ListingState::FAILED)) continue;

            Core::Log("Storage: Read %s, %u entries", folder.CStr(), static_cast<unsigned>(workerListing.Count));
        }
    }
}
