#include "Ui/IconStore.h"

#include "Core/Hash.h"
#include "Core/Log.h"
#include "Core/SlotPool.h"
#include "Motion/Activity.h"
#include "Storage/Device.h"
#include "Storage/IconRead.h"
#include "Storage/Monitor.h"

#include <utility>

namespace Ui
{
    namespace
    {
        // The decoded icons in EE memory: at most 40 icons. Each icon has the memory for its own size. The store drops
        // the icons that screens do not need, the oldest first, while the icons have more than this many bytes. An
        // icon of 1000 vertices with a texture has about 55 KiB.
        constexpr usize CACHE_SLOTS = 40;
        constexpr usize CACHE_BYTES = 4 * 1024 * 1024;

        // One texture is 128x128 pixels with 16 bits: 4 pages. The VRAM has 157 free pages after the fonts, the
        // backdrop and the vignette map, so 39 textures fit. The store takes at most 32 textures.
        constexpr usize VRAM_SLOTS = 32;

        constexpr usize RECORD_COUNT = 192;
        constexpr usize UPLOADS_PER_FRAME = 2;

        // A folder without an icon is read again after this many frames, if a screen needs it.
        constexpr u32 RETRY_FRAMES = 1200;

        enum class Phase : u8
        {
            UNKNOWN,
            LOADING,
            READY,
            ABSENT,
        };

        // One folder. The owner number of a record in the slot pools is its index plus 1, and it is the ticket of the
        // read.
        struct Record
        {
            Storage::Path Folder;
            u32 Hash = 0;
            Phase State = Phase::UNKNOWN;
            IconNeed Need = IconNeed::NONE;
            i32 CacheSlot = -1;
            i32 VramSlot = -1;
            Storage::IconBytes Bytes;
            Storage::IconView View;
            u32 LastUse = 0;
            u32 RetryAt = 0;
            bool HasDevice = false;
            Storage::DeviceId Device = Storage::DeviceId::MEMORY_CARD_1;
        };

        Record records[RECORD_COUNT];
        Core::SlotPool<CACHE_SLOTS> cachePool;
        Core::SlotPool<VRAM_SLOTS> vramPool(0);
        Gs::Image vramImages[VRAM_SLOTS];
        bool isVramFull = false;
        u32 now = 0;

        u32 OwnerOf(const usize index)
        {
            return static_cast<u32>(index + 1);
        }

        Record& RecordOf(const u32 owner)
        {
            return records[owner - 1];
        }

        void ReleaseSlots(Record& record)
        {
            if (record.CacheSlot >= 0) cachePool.Release(record.CacheSlot);
            if (record.VramSlot >= 0) vramPool.Release(record.VramSlot);

            record.CacheSlot = -1;
            record.VramSlot = -1;
            record.View = {};
            record.Bytes = {};
            record.State = Phase::UNKNOWN;
        }

        bool IsNeeded(const Record& record)
        {
            return record.Need != IconNeed::NONE;
        }

        // A record that is not the one that screens use, and does not wait for the worker.
        Record* FindUnusedRecord()
        {
            Record* oldest = nullptr;

            for (Record& record : records)
            {
                if (record.Hash == 0) return &record;
                if (record.State == Phase::LOADING || IsNeeded(record)) continue;

                if (oldest == nullptr || now - record.LastUse > now - oldest->LastUse) oldest = &record;
            }

            return oldest;
        }

        Record* FindRecord(const u32 hash, const Storage::Path& folder)
        {
            for (Record& record : records)
            {
                if (record.Hash == hash && record.Folder.View() == folder.View()) return &record;
            }

            return nullptr;
        }

        u32 HashOf(const Storage::Path& folder)
        {
            const u32 hash = Core::HashFnv1aLowerCase(folder.View());

            return hash == 0 ? 1 : hash;
        }

        Record* AddRecord(const u32 hash, const Storage::Path& folder)
        {
            Record* const record = FindUnusedRecord();
            if (record == nullptr) return nullptr;

            ReleaseSlots(*record);
            *record = Record();
            record->Hash = hash;
            record->Folder = folder;
            record->HasDevice = Storage::FindDevice(folder.View(), record->Device);
            return record;
        }

        void ApplyResult(Storage::IconReadResult& result)
        {
            if (result.Ticket == 0 || result.Ticket > RECORD_COUNT) return;

            Record& record = RecordOf(result.Ticket);
            if (record.State != Phase::LOADING) return;

            if (result.Status == Storage::IconReadStatus::OK)
            {
                record.Bytes = std::move(result.Bytes);
                record.View = Storage::ViewIconAsset(record.Bytes.Span());
                if (record.View) record.State = Phase::READY;
                else Core::Log("Ui: The icon in %s is not valid", record.Folder.CStr());
            }

            if (record.State == Phase::READY)
            {
                Motion::NoteMoving();
                return;
            }

            ReleaseSlots(record);
            record.State = Phase::ABSENT;
            record.RetryAt = now + RETRY_FRAMES;
        }

        usize CachedBytes()
        {
            usize total = 0;

            for (const Record& record : records) total += record.Bytes.Size();

            return total;
        }

        // The oldest icon that no screen needs, or null.
        Record* FindOldestCached()
        {
            Record* oldest = nullptr;

            for (Record& record : records)
            {
                if (record.State != Phase::READY || IsNeeded(record)) continue;

                if (oldest == nullptr || now - record.LastUse > now - oldest->LastUse) oldest = &record;
            }

            return oldest;
        }

        void TrimCache()
        {
            while (CachedBytes() > CACHE_BYTES)
            {
                Record* const oldest = FindOldestCached();
                if (oldest == nullptr) return;

                ReleaseSlots(*oldest);
            }
        }

        void CollectResults()
        {
            Storage::IconReadResult result;

            while (Storage::TakeIconResult(result)) ApplyResult(result);

            TrimCache();
        }

        bool IsDeviceReady(const Record& record)
        {
            return !record.HasDevice || Storage::IsReadable(Storage::StateOf(record.Device));
        }

        // The icons of a device that is gone are not valid. A new card at the same path can have other files.
        void DropLostDevices()
        {
            for (Record& record : records)
            {
                const bool isSettled = record.State == Phase::READY || record.State == Phase::ABSENT;

                if (!isSettled || IsDeviceReady(record)) continue;

                ReleaseSlots(record);
                Motion::NoteMoving();
            }
        }

        void RetryAbsent()
        {
            for (Record& record : records)
            {
                const bool isDue = static_cast<i32>(now - record.RetryAt) >= 0;

                if (record.State == Phase::ABSENT && isDue && IsNeeded(record)) record.State = Phase::UNKNOWN;
            }
        }

        // Gives the record a cache slot. Returns false if all slots are in use by icons that screens need.
        bool TakeCacheSlot(Record& record, const u32 owner)
        {
            const auto isLocked = [](const u32 other)
            {
                const Record& used = RecordOf(other);

                return used.State == Phase::LOADING || IsNeeded(used);
            };

            u32 evicted = 0;
            const i32 slot = cachePool.Acquire(owner, now, isLocked, evicted);
            if (slot == Core::SlotPool<CACHE_SLOTS>::NONE) return false;

            if (evicted != 0) ReleaseSlots(RecordOf(evicted));

            record.CacheSlot = slot;
            return true;
        }

        // Returns false if the worker queue is full.
        bool StartRead(Record& record, const u32 owner)
        {
            if (!TakeCacheSlot(record, owner)) return true;

            if (Storage::RequestIconRead(owner, record.Folder.View()))
            {
                record.State = Phase::LOADING;
                return true;
            }

            cachePool.Release(record.CacheSlot);
            record.CacheSlot = -1;
            return false;
        }

        void StartReads(const IconNeed need)
        {
            for (usize i = 0; i < RECORD_COUNT; i++)
            {
                Record& record = records[i];
                if (record.Need != need || record.State != Phase::UNKNOWN || !IsDeviceReady(record)) continue;

                if (!StartRead(record, OwnerOf(i))) return;
            }
        }

        // Takes a place in the VRAM for the texture of `record`. A new texture takes VRAM only if all textures in use are
        // in view.
        bool TakeVramSlot(Record& record, const u32 owner)
        {
            const auto isLocked = [](const u32 other)
            {
                return RecordOf(other).Need == IconNeed::VISIBLE;
            };

            if (!vramPool.HasFree() && vramPool.CanGrow() && !isVramFull)
            {
                vramImages[vramPool.Usable()] = Gs::ReserveImage16(Storage::ICN_TEXTURE_SIDE, Storage::ICN_TEXTURE_SIDE);
                isVramFull = !vramImages[vramPool.Usable()];
                if (!isVramFull) vramPool.Grow();
            }

            u32 evicted = 0;
            const i32 slot = vramPool.Acquire(owner, now, isLocked, evicted);
            if (slot == Core::SlotPool<VRAM_SLOTS>::NONE) return false;

            if (evicted != 0) RecordOf(evicted).VramSlot = -1;

            record.VramSlot = slot;
            return true;
        }

        void UploadTextures()
        {
            usize uploaded = 0;

            for (usize i = 0; i < RECORD_COUNT && uploaded < UPLOADS_PER_FRAME; i++)
            {
                Record& record = records[i];
                const bool isWaiting = record.Need == IconNeed::VISIBLE && record.State == Phase::READY &&
                                       record.View.Texture != nullptr && record.VramSlot < 0;
                if (!isWaiting || !TakeVramSlot(record, OwnerOf(i))) continue;

                Gs::ReloadImage16(vramImages[record.VramSlot], record.View.Texture);
                Motion::NoteMoving();
                uploaded++;
            }
        }

        void ForgetNeeds()
        {
            for (Record& record : records) record.Need = IconNeed::NONE;
        }

        Storage::Path FolderOf(const Storage::Path& program)
        {
            return Storage::ParentOf(program.View());
        }
    }

    void NeedIcon(const Storage::Path& program, const IconNeed need)
    {
        const Storage::Path folder = FolderOf(program);
        if (folder.IsEmpty()) return;

        const u32 hash = HashOf(folder);
        Record* record = FindRecord(hash, folder);
        if (record == nullptr) record = AddRecord(hash, folder);
        if (record == nullptr) return;

        if (need > record->Need) record->Need = need;
        record->LastUse = now;
    }

    bool FindReadyIcon(const Storage::Path& program, ReadyIcon& icon)
    {
        const Storage::Path folder = FolderOf(program);
        Record* const record = FindRecord(HashOf(folder), folder);

        if (record == nullptr || record->State != Phase::READY) return false;

        const bool hasTexture = record->View.Texture != nullptr;
        if (hasTexture && record->VramSlot < 0) return false;

        record->LastUse = now;
        cachePool.Touch(record->CacheSlot, now);

        icon.View = record->View;
        icon.Texture = {};

        if (hasTexture)
        {
            vramPool.Touch(record->VramSlot, now);
            icon.Texture = vramImages[record->VramSlot];
        }

        return true;
    }

    void ForgetIconTextures()
    {
        for (Record& record : records)
        {
            if (record.VramSlot >= 0) vramPool.Release(record.VramSlot);
            record.VramSlot = -1;
        }
    }

    void UpdateIconStore()
    {
        now++;

        CollectResults();
        DropLostDevices();
        RetryAbsent();
        StartReads(IconNeed::VISIBLE);
        StartReads(IconNeed::SOON);
        UploadTextures();
        ForgetNeeds();
    }
}
