#include "Storage/AppDiscovery.h"

#include "Core/Log.h"
#include "Platform/Deadline.h"
#include "Storage/AppCacheSignature.h"
#include "Storage/AppCacheStore.h"
#include "Storage/AppCatalogue.h"
#include "Storage/AppMerge.h"
#include "Storage/LaunchCheck.h"
#include "Storage/Monitor.h"
#include "Storage/VolumeIdentityRead.h"
#include "Storage/VolumeWalk.h"
#include "Storage/Worker.h"

#include <initializer_list>
#include <memory>

#include <sys/stat.h>

namespace Storage
{
    namespace
    {
        // The walk reads folders for this long in one tick, and then lets the other work of the worker run.
        constexpr u32 WALK_SLICE_MILLISECONDS = 10;

        // The catalogue changes at most once in this number of ticks, except after a change that must show at once.
        constexpr u32 PUBLISH_INTERVAL_TICKS = 50;

        struct Volume
        {
            DeviceState Seen = DeviceState::ABSENT;
            bool IsRescanRequested = false;
            bool IsWalkQueued = false;
            bool IsWalking = false;

            // The cached list is not valid for this volume: most programs of the walk differ from it.
            bool IsStale = false;
            bool HasIdentity = false;

            // False if another volume has the same identity. The cache file has no block for these volumes.
            bool IsCacheable = true;
            VolumeIdentity Identity;
            u32 Generation = 0;

            // The programs of the last complete walk, or the programs of the cache block until a walk is complete.
            AppList Cached;

            // The programs that the walk in progress has found.
            AppList Walked;
        };

        Volume volumes[DEVICE_COUNT];
        std::unique_ptr<VolumeWalk> walk;
        bool isWalkActive = false;
        DeviceId walkDevice = DeviceId::MEMORY_CARD_1;

        CacheImage cache;
        u32 sequence = 0;
        bool isCacheTaken = false;

        // The signature of the cache that the file has: the cache that was read, or the cache that was written last.
        // `hasSavedSignature` is false if the file has no usable cache, thus any cache needs a write. `isCacheTouched`
        // is true after a walk ended, until the cache is compared with the file.
        u32 savedSignature = 0;
        bool hasSavedSignature = false;
        bool isCacheTouched = false;

        bool isPublishDue = false;
        bool isPublishUrgent = false;
        u32 ticksSincePublish = 0;

        // Only the worker writes these values. Each value is one word or less, thus a read is always complete.
        volatile bool isScanning = false;
        volatile DeviceId scanDevice = DeviceId::MEMORY_CARD_1;
        volatile u32 scanFolders = 0;
        volatile bool isPartial[DEVICE_COUNT] = {};

        Volume& VolumeOf(const DeviceId device)
        {
            return volumes[static_cast<usize>(device)];
        }

        void RequestPublish(const bool isUrgent)
        {
            isPublishDue = true;
            isPublishUrgent = isPublishUrgent || isUrgent;
        }

        void LoadCacheOnce()
        {
            if (isCacheTaken) return;

            isCacheTaken = true;
            (void)TakeLoadedCache(cache);

            hasSavedSignature = !IsAppCacheRecovered();
            savedSignature = ContentSignatureOf(cache);
            isCacheTouched = IsAppCacheRecovered();

            cache.Sequence++;
            sequence = cache.Sequence;
        }

        usize FindBlock(const VolumeIdentity& identity)
        {
            for (usize i = 0; i < cache.Count; i++)
            {
                if (IsSameVolume(cache.Volumes[i].Identity, identity)) return i;
            }

            return cache.Count;
        }

        bool HasTwin(const DeviceId device)
        {
            const Volume& volume = VolumeOf(device);

            for (usize i = 0; i < DEVICE_COUNT; i++)
            {
                const DeviceId other = static_cast<DeviceId>(i);
                if (other == device || VolumeOf(other).Seen != DeviceState::READY || !VolumeOf(other).HasIdentity) continue;
                if (IsSameVolume(volume.Identity, VolumeOf(other).Identity)) return true;
            }

            return false;
        }

        void ForgetCached(Volume& volume)
        {
            volume.Cached.Clear();
            volume.Generation = 0;
        }

        // Shows the cached programs of the volume, if the cache has a block for it.
        void AttachCache(const DeviceId device)
        {
            Volume& volume = VolumeOf(device);

            volume.IsStale = false;
            volume.IsCacheable = true;
            volume.HasIdentity = ReadVolumeIdentity(device, volume.Identity);
            ForgetCached(volume);

            if (!volume.HasIdentity) return;

            if (HasTwin(device))
            {
                Core::Log("Storage: %s has the identity of another device, the cache is not used", Describe(device).Label);
                volume.IsCacheable = false;
                return;
            }

            const usize block = FindBlock(volume.Identity);
            if (block == cache.Count) return;

            volume.Cached = cache.Volumes[block].Apps;
            volume.Cached.SetDevice(device);
            volume.Generation = cache.Volumes[block].Generation;
            Core::Log("Storage: %u cached apps for %s", static_cast<unsigned>(volume.Cached.Count()), Describe(device).Label);
        }

        void CancelWalk(const DeviceId device)
        {
            if (!isWalkActive || walkDevice != device) return;

            isWalkActive = false;
            isScanning = false;
        }

        void QueueWalk(const DeviceId device)
        {
            Volume& volume = VolumeOf(device);

            CancelWalk(device);
            volume.Walked.Clear();
            volume.IsWalking = false;
            volume.IsWalkQueued = true;
        }

        void ResetVolume(const DeviceId device)
        {
            Volume& volume = VolumeOf(device);

            CancelWalk(device);
            volume.Cached.Clear();
            volume.Walked.Clear();
            volume.IsWalking = false;
            volume.IsWalkQueued = false;
            volume.HasIdentity = false;
            isPartial[static_cast<usize>(device)] = false;
        }

        void UpdateVolume(const DeviceId device)
        {
            Volume& volume = VolumeOf(device);
            const DeviceState state = IsReadable(StateOf(device)) ? DeviceState::READY : DeviceState::ABSENT;
            if (state == volume.Seen && !volume.IsRescanRequested) return;

            const bool wasReady = volume.Seen == DeviceState::READY;
            volume.Seen = state;
            volume.IsRescanRequested = false;
            RequestPublish(true);

            if (state != DeviceState::READY)
            {
                ResetVolume(device);
                return;
            }

            if (!wasReady) AttachCache(device);

            QueueWalk(device);
        }

        void UpdateVolumes()
        {
            for (usize i = 0; i < DEVICE_COUNT; i++)
            {
                const DeviceId device = static_cast<DeviceId>(i);
                if (HasAppFiles(device)) UpdateVolume(device);
            }
        }

        usize OldestBlock()
        {
            usize oldest = 0;
            for (usize i = 1; i < cache.Count; i++)
            {
                if (cache.Volumes[i].LastSeen < cache.Volumes[oldest].LastSeen) oldest = i;
            }

            return oldest;
        }

        // Returns the block of the volume. `isFresh` is true if the block is new and empty. A full cache gives up the
        // block that no session saw for the longest time.
        usize BlockFor(const VolumeIdentity& identity, bool& isFresh)
        {
            usize block = FindBlock(identity);
            isFresh = block == cache.Count;
            if (!isFresh) return block;

            if (cache.Count == MAX_CACHE_VOLUMES)
            {
                block = OldestBlock();
                cache.Volumes[block] = CacheVolume();
                return block;
            }

            return cache.Count++;
        }

        void UpdateCacheBlock(const DeviceId device)
        {
            Volume& volume = VolumeOf(device);
            if (!volume.HasIdentity || !volume.IsCacheable) return;

            volume.Generation++;

            bool isFresh = false;
            CacheVolume& block = cache.Volumes[BlockFor(volume.Identity, isFresh)];
            const bool isChanged = isFresh || ContentCrcOf(block.Apps) != ContentCrcOf(volume.Cached);

            block.Identity = volume.Identity;
            block.Generation = volume.Generation;
            block.LastSeen = sequence;
            isCacheTouched = true;

            if (isChanged) block.Apps = volume.Cached;
        }

        void FinishWalk()
        {
            const DeviceId device = walkDevice;
            Volume& volume = VolumeOf(device);

            isWalkActive = false;
            isScanning = false;
            isPartial[static_cast<usize>(device)] = walk->IsPartial();

            volume.IsWalking = false;
            volume.IsWalkQueued = false;
            volume.IsStale = false;
            volume.Cached = std::move(volume.Walked);
            volume.Walked = AppList();
            UpdateCacheBlock(device);
            RequestPublish(true);

            Core::Log("Storage: Found %u apps on %s", static_cast<unsigned>(volume.Cached.Count()), Describe(device).Label);
            if (walk->IsPartial()) Core::Log("Storage: The walk of %s stopped at a limit", Describe(device).Label);
        }

        bool StartNextWalk()
        {
            for (usize i = 0; i < DEVICE_COUNT; i++)
            {
                const DeviceId device = static_cast<DeviceId>(i);
                Volume& volume = VolumeOf(device);
                if (!volume.IsWalkQueued || volume.Seen != DeviceState::READY) continue;

                if (!walk) walk = std::make_unique<VolumeWalk>();

                walk->Start(device);
                walkDevice = device;
                isWalkActive = true;
                volume.IsWalking = true;
                volume.IsWalkQueued = false;
                scanDevice = device;
                scanFolders = 0;
                isScanning = true;
                return true;
            }

            return false;
        }

        bool ShouldYield(const u32 startCount)
        {
            if (IsWorkerPauseRequested() || IsLaunchCheckPending()) return true;

            return Platform::HasElapsed(startCount, Platform::ReadCycleCount(), WALK_SLICE_MILLISECONDS);
        }

        void RunWalk()
        {
            if (IsWorkerPauseRequested() || IsLaunchCheckPending()) return;
            if (!isWalkActive && !StartNextWalk()) return;

            const u32 startCount = Platform::ReadCycleCount();
            Volume& volume = VolumeOf(walkDevice);

            WalkStatus status = WalkStatus::RUNNING;
            while (status == WalkStatus::RUNNING && !ShouldYield(startCount))
            {
                status = walk->Step(volume.Walked);
                scanFolders = walk->Folders();
            }

            RequestPublish(false);
            if (status == WalkStatus::DONE) FinishWalk();
        }

        bool IsAnyWalkLeft()
        {
            for (const Volume& volume : volumes)
            {
                if (volume.IsWalkQueued || volume.IsWalking) return true;
            }

            return false;
        }

        // Starts the write of the cache file if the cache differs from the file.
        void WriteCacheIfChanged()
        {
            isCacheTouched = false;

            const u32 signature = ContentSignatureOf(cache);
            if (hasSavedSignature && signature == savedSignature)
            {
                Core::Log("Cache: Not written, the contents match the file (%08x)", static_cast<unsigned>(signature));
                return;
            }

            Core::Log("Cache: The contents differ from the file (%08x, file %08x)", static_cast<unsigned>(signature),
                      hasSavedSignature ? static_cast<unsigned>(savedSignature) : 0u);
            savedSignature = signature;
            hasSavedSignature = true;
            cache.Sequence = sequence;
            BeginAppCacheWrite(cache);
        }

        bool CanCompareCache()
        {
            return isCacheTouched && !IsAnyWalkLeft() && CanWriteAppCache();
        }

        void WriteCacheWhenIdle()
        {
            if (IsWorkerPauseRequested() || !CanCompareCache()) return;

            WriteCacheIfChanged();
        }

        void CheckStaleness(Volume& volume)
        {
            if (!volume.IsWalking || volume.IsStale || volume.Cached.IsEmpty()) return;

            volume.IsStale = IsCacheStale(CompareWithCache(volume.Cached, volume.Walked, false));
            if (volume.IsStale) Core::Log("Storage: The cache of a device does not match, it is not used");
        }

        AppList ShownApps(Volume& volume)
        {
            if (!volume.IsWalking) return volume.Cached;

            CheckStaleness(volume);
            return MergeApps(volume.Cached, volume.Walked, !volume.IsStale);
        }

        void PublishCatalogue()
        {
            AppList all;

            for (Volume& volume : volumes)
            {
                if (volume.Seen != DeviceState::READY) continue;

                const AppList shown = ShownApps(volume);
                for (usize i = 0; i < shown.Count(); i++)
                {
                    if (!all.Add(shown.At(i))) break;
                }
            }

            all.SortByName();
            PublishApps(std::make_shared<const AppCatalogue>(std::move(all)));
        }

        void PublishWhenDue()
        {
            ticksSincePublish++;
            if (!isPublishDue) return;
            if (!isPublishUrgent && ticksSincePublish < PUBLISH_INTERVAL_TICKS) return;

            isPublishDue = false;
            isPublishUrgent = false;
            ticksSincePublish = 0;
            PublishCatalogue();
        }

        void MarkMissing(Volume& volume, const std::string_view path)
        {
            for (AppList* const list : {&volume.Cached, &volume.Walked})
            {
                const usize index = list->Find(path);
                if (index == list->Count()) continue;

                list->SetFlags(index, list->At(index).Flags | APP_MISSING);
            }
        }

        void RefreshEntry(AppList& list, const std::string_view path, const struct stat& details)
        {
            const usize index = list.Find(path);
            if (index == list.Count()) return;

            AppEntry entry = list.At(index);
            entry.Size = static_cast<u32>(details.st_size);
            entry.Modified = details.st_mtime > 0 ? static_cast<u32>(details.st_mtime) : 0;
            entry.Flags = static_cast<u16>((entry.Flags | APP_HEADER_CHECKED) & ~APP_MISSING);
            list.Replace(index, entry);
        }
    }

    AppScanProgress ProgressOfAppScan()
    {
        return {isScanning, scanDevice, scanFolders};
    }

    bool IsPartlyScanned(const DeviceId device)
    {
        return isPartial[static_cast<usize>(device)];
    }

    void RequestAppRescan(const DeviceId device)
    {
        VolumeOf(device).IsRescanRequested = true;
    }

    void NoteLaunchCheck(const std::string_view path, const Launch::ElfCheckResult result)
    {
        DeviceId device = DeviceId::MEMORY_CARD_1;
        if (!FindDevice(path, device)) return;

        Volume& volume = VolumeOf(device);

        if (result == Launch::ElfCheckResult::FILE_MISSING)
        {
            MarkMissing(volume, path);
            RequestAppRescan(device);
            RequestPublish(true);
            return;
        }

        if (result != Launch::ElfCheckResult::OK) return;

        const Path file(path);
        struct stat details = {};
        if (stat(file.CStr(), &details) != 0) return;

        RefreshEntry(volume.Cached, path, details);
        RefreshEntry(volume.Walked, path, details);
        RequestPublish(true);
    }

    void FlushAppCacheForLaunch()
    {
        FinishAppCacheWrite();
        if (!CanCompareCache()) return;

        WriteCacheIfChanged();
        FinishAppCacheWrite();
    }

    void ServiceAppDiscovery()
    {
        ServiceAppCache();
        if (!IsAppCacheSettled()) return;

        LoadCacheOnce();
        UpdateVolumes();
        RunWalk();
        WriteCacheWhenIdle();
        PublishWhenDue();
    }
}
