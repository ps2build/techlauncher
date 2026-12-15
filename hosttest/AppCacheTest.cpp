#include "Core/Crc32.h"
#include "Storage/AppCacheFormat.h"
#include "Storage/AppCacheSignature.h"
#include "Storage/AppList.h"
#include "Storage/AppMerge.h"
#include "Storage/FolderStack.h"
#include "Storage/VolumeIdentity.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int failures = 0;
    int checks = 0;

    void Check(const bool condition, const char* const text, const int line)
    {
        checks++;
        if (condition) return;

        failures++;
        std::printf("FAIL line %d: %s\n", line, text);
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    using namespace Storage;

    constexpr usize CRC_OFFSET = 24;

    AppEntry EntryOf(const char* const path, const char* const name, const u32 size, const u32 modified,
                     const u16 flags = 0, const DeviceId device = DeviceId::USB)
    {
        AppEntry entry;
        entry.Path = path;
        entry.Name = name;
        entry.Size = size;
        entry.Modified = modified;
        entry.Flags = flags;
        entry.Device = device;
        return entry;
    }

    CacheVolume VolumeOf(const VolumeKind kind, const u32 fingerprint, const u32 seen)
    {
        CacheVolume volume;
        volume.Identity.Kind = kind;
        volume.Identity.Fingerprint = fingerprint;
        volume.Identity.Serial = kind == VolumeKind::FAT ? 0x1234ABCDu : 0;
        volume.Identity.Sectors = 4096;
        volume.Generation = 3;
        volume.LastSeen = seen;
        return volume;
    }

    CacheImage SampleImage()
    {
        CacheImage image;
        image.Sequence = 7;

        image.Volumes[0] = VolumeOf(VolumeKind::FAT, 11, 5);
        CHECK(image.Volumes[0].Apps.Add(EntryOf("mass:/APPS/a.elf", "Alpha", 1000, 1700000000, APP_HEADER_CHECKED)));
        CHECK(image.Volumes[0].Apps.Add(EntryOf("mass:/B/b.elf", "Beta", 2000, 0, APP_HAS_ICON | APP_MISSING)));

        image.Volumes[1] = VolumeOf(VolumeKind::MEMORY_CARD, 22, 6);
        image.Volumes[1].Identity.Port = 1;
        CHECK(image.Volumes[1].Apps.Add(EntryOf("mc1:/BOOT/boot.elf", "", 5, 6)));

        image.Count = 2;
        return image;
    }

    std::vector<u8> Encode(const CacheImage& image)
    {
        std::vector<u8> bytes(EncodedCacheSize(image));
        CHECK(EncodeCache(image, bytes));
        return bytes;
    }

    // Makes the checksum of a changed file valid, thus the test reaches the checks after the checksum.
    void Seal(std::vector<u8>& bytes)
    {
        for (usize i = 0; i < 4; i++) bytes[CRC_OFFSET + i] = 0;

        const u32 crc = Core::FinishCrc32(Core::UpdateCrc32(Core::CRC32_START, bytes));
        for (usize i = 0; i < 4; i++) bytes[CRC_OFFSET + i] = static_cast<u8>(crc >> (i * 8));
    }

    void Put32(std::vector<u8>& bytes, const usize offset, const u32 value)
    {
        for (usize i = 0; i < 4; i++) bytes[offset + i] = static_cast<u8>(value >> (i * 8));
    }

    void Put16(std::vector<u8>& bytes, const usize offset, const u16 value)
    {
        bytes[offset] = static_cast<u8>(value);
        bytes[offset + 1] = static_cast<u8>(value >> 8);
    }

    CacheDecode Decode(const std::vector<u8>& bytes)
    {
        CacheImage image;
        const CacheDecode result = DecodeCache(bytes, image);
        if (result != CacheDecode::OK) CHECK(image.Count == 0 && image.Sequence == 0);

        return result;
    }

    // The first volume block starts at 32. Its entries start at 72. Its first entry has the path offset at 72.
    constexpr usize BLOCK = 32;
    constexpr usize ENTRY = BLOCK + 40;

    void TestRoundTrip()
    {
        const CacheImage image = SampleImage();
        const std::vector<u8> bytes = Encode(image);

        CacheImage decoded;
        CHECK(DecodeCache(bytes, decoded) == CacheDecode::OK);
        CHECK(decoded.Sequence == 7);
        CHECK(decoded.Count == 2);
        CHECK(decoded.Volumes[0].Identity.Kind == VolumeKind::FAT);
        CHECK(decoded.Volumes[0].Identity.Serial == 0x1234ABCDu);
        CHECK(decoded.Volumes[0].Identity.Sectors == 4096);
        CHECK(decoded.Volumes[0].Identity.Fingerprint == 11);
        CHECK(decoded.Volumes[0].Generation == 3);
        CHECK(decoded.Volumes[0].LastSeen == 5);
        CHECK(decoded.Volumes[0].Apps.Count() == 2);

        const AppEntry first = decoded.Volumes[0].Apps.At(0);
        CHECK(first.Path == "mass:/APPS/a.elf");
        CHECK(first.Name == "Alpha");
        CHECK(first.Size == 1000);
        CHECK(first.Modified == 1700000000);
        CHECK(first.Flags == APP_HEADER_CHECKED);

        const AppEntry second = decoded.Volumes[0].Apps.At(1);
        CHECK(second.Flags == APP_HAS_ICON);
        CHECK(decoded.Volumes[1].Identity.Port == 1);
        CHECK(decoded.Volumes[1].Apps.At(0).Name.empty());
    }

    void TestEmptyImage()
    {
        CacheImage image;
        image.Sequence = 1;
        const std::vector<u8> bytes = Encode(image);

        CHECK(bytes.size() == CACHE_HEADER_BYTES);
        CacheImage decoded;
        CHECK(DecodeCache(bytes, decoded) == CacheDecode::OK);
        CHECK(decoded.Count == 0 && decoded.Sequence == 1);
    }

    void TestEncodeNeedsRoom()
    {
        const CacheImage image = SampleImage();
        std::vector<u8> bytes(EncodedCacheSize(image) - 1);

        CHECK(!EncodeCache(image, bytes));
    }

    void TestLayoutBytes()
    {
        CacheImage image;
        image.Sequence = 0x01020304;
        const std::vector<u8> bytes = Encode(image);

        CHECK(std::memcmp(bytes.data(), "PS2LCACH", 8) == 0);
        CHECK(bytes[8] == 1 && bytes[9] == 0);
        CHECK(bytes[10] == 32 && bytes[11] == 0);
        CHECK(bytes[16] == 32);
        CHECK(bytes[20] == 4 && bytes[21] == 3 && bytes[22] == 2 && bytes[23] == 1);
    }

    void TestEveryTruncation()
    {
        const std::vector<u8> bytes = Encode(SampleImage());

        for (usize size = 0; size < bytes.size(); size++)
        {
            const std::vector<u8> cut(bytes.begin(), bytes.begin() + static_cast<long>(size));
            CHECK(Decode(cut) != CacheDecode::OK);
        }
    }

    void TestEveryByteFlip()
    {
        const std::vector<u8> bytes = Encode(SampleImage());

        for (usize i = 0; i < bytes.size(); i++)
        {
            std::vector<u8> changed = bytes;
            changed[i] ^= 0x40;
            CHECK(Decode(changed) != CacheDecode::OK);
        }
    }

    void TestTrailingBytes()
    {
        std::vector<u8> bytes = Encode(SampleImage());
        bytes.push_back(0);

        CHECK(Decode(bytes) == CacheDecode::BAD_SIZE);
    }

    void TestHostileHeader()
    {
        const std::vector<u8> good = Encode(SampleImage());
        std::vector<u8> bytes = good;

        bytes[0] = 'X';
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_MAGIC);

        bytes = good;
        Put16(bytes, 8, 2);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VERSION);

        bytes = good;
        Put16(bytes, 10, 64);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_SIZE);

        bytes = good;
        Put32(bytes, 28, 1);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_SIZE);

        bytes = good;
        Put32(bytes, 16, static_cast<u32>(good.size() + 1));
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_SIZE);

        bytes = good;
        Put32(bytes, 12, 17);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        Put32(bytes, 12, 0xFFFFFFFFu);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        Put32(bytes, 12, 1);
        Seal(bytes);
        CHECK(Decode(bytes) != CacheDecode::OK);
    }

    void TestHostileVolume()
    {
        const std::vector<u8> good = Encode(SampleImage());
        std::vector<u8> bytes = good;

        bytes[BLOCK] = 0;
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        bytes[BLOCK] = 9;
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        Put32(bytes, BLOCK + 24, 0xFFFFFFFFu);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        Put32(bytes, BLOCK + 24, 4097);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        Put32(bytes, BLOCK + 28, 0xFFFFFFFFu);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        Put32(bytes, BLOCK + 32, 0xFFFFFFFFu);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        Put32(bytes, BLOCK + 32, 39);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);

        bytes = good;
        Put32(bytes, BLOCK + 36, 1);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_VOLUME);
    }

    void TestHostileEntry()
    {
        const std::vector<u8> good = Encode(SampleImage());
        std::vector<u8> bytes = good;

        Put32(bytes, ENTRY + 0, 0xFFFFFFF0u);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);

        bytes = good;
        Put32(bytes, ENTRY + 4, 0xFFFFFFFFu);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);

        bytes = good;
        Put16(bytes, ENTRY + 16, 0);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);

        bytes = good;
        Put16(bytes, ENTRY + 16, 256);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);

        bytes = good;
        Put16(bytes, ENTRY + 16, 0xFFFF);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);

        bytes = good;
        Put16(bytes, ENTRY + 18, 64);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);

        bytes = good;
        Put16(bytes, ENTRY + 20, 0x8000);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);

        bytes = good;
        Put16(bytes, ENTRY + 22, 1);
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);

        bytes = good;
        bytes[BLOCK + 40 + 24 * 2] = 0;
        Seal(bytes);
        CHECK(Decode(bytes) == CacheDecode::BAD_ENTRY);
    }

    void TestZeroSizedAndGarbage()
    {
        CHECK(Decode({}) == CacheDecode::TOO_SHORT);

        std::vector<u8> zeros(CACHE_HEADER_BYTES, 0);
        CHECK(Decode(zeros) == CacheDecode::BAD_MAGIC);

        std::vector<u8> huge(MAX_CACHE_BYTES + 1, 0xFF);
        CHECK(Decode(huge) == CacheDecode::TOO_LARGE);

        std::vector<u8> noise(5000);
        u32 state = 12345;
        for (u8& byte : noise)
        {
            state = state * 1664525u + 1013904223u;
            byte = static_cast<u8>(state >> 24);
        }

        CHECK(Decode(noise) != CacheDecode::OK);
    }

    void TestFullVolume()
    {
        CacheImage image;
        image.Volumes[0] = VolumeOf(VolumeKind::FAT, 1, 1);
        image.Count = 1;

        for (usize i = 0; i < MAX_APPS_PER_VOLUME; i++)
        {
            const std::string path = "mass:/APPS/folder" + std::to_string(i) + "/program.elf";
            CHECK(image.Volumes[0].Apps.Add(EntryOf(path.c_str(), "Program", static_cast<u32>(i), 1)));
        }

        const std::vector<u8> bytes = Encode(image);
        CacheImage decoded;
        CHECK(DecodeCache(bytes, decoded) == CacheDecode::OK);
        CHECK(decoded.Volumes[0].Apps.Count() == MAX_APPS_PER_VOLUME);
        CHECK(decoded.Volumes[0].Apps.At(4095).Size == 4095);
        CHECK(bytes.size() < MAX_CACHE_BYTES);
    }

    void TestPrune()
    {
        CacheImage image = SampleImage();
        image.Volumes[2] = VolumeOf(VolumeKind::FAT, 33, 2);
        CHECK(image.Volumes[2].Apps.Add(EntryOf("mass:/x.elf", "X", 1, 1)));
        image.Count = 3;

        const usize full = EncodedCacheSize(image);
        CHECK(PruneCache(image, full));
        CHECK(image.Count == 3);

        CHECK(PruneCache(image, full - 1));
        CHECK(image.Count == 2);
        CHECK(image.Volumes[0].Identity.Fingerprint == 11);
        CHECK(image.Volumes[1].Identity.Fingerprint == 22);

        CHECK(PruneCache(image, CACHE_HEADER_BYTES));
        CHECK(image.Count == 0);
        CHECK(!PruneCache(image, CACHE_HEADER_BYTES - 1));
    }

    void TestContentCrc()
    {
        AppList one;
        CHECK(one.Add(EntryOf("a/x.elf", "X", 1, 2, APP_HAS_ICON)));
        CHECK(one.Add(EntryOf("a/y.elf", "Y", 3, 4)));

        AppList reversed;
        CHECK(reversed.Add(EntryOf("a/y.elf", "Y", 3, 4)));
        CHECK(reversed.Add(EntryOf("a/x.elf", "X", 1, 2, APP_HAS_ICON | APP_MISSING)));

        CHECK(ContentCrcOf(one) == ContentCrcOf(reversed));

        AppList changed;
        CHECK(changed.Add(EntryOf("a/x.elf", "X", 1, 3, APP_HAS_ICON)));
        CHECK(changed.Add(EntryOf("a/y.elf", "Y", 3, 4)));
        CHECK(ContentCrcOf(one) != ContentCrcOf(changed));
        CHECK(ContentCrcOf(AppList()) != ContentCrcOf(one));
    }

    void TestContentSignature()
    {
        CacheImage image = SampleImage();
        const u32 saved = ContentSignatureOf(image);

        CHECK(ContentSignatureOf(CacheImage()) == ContentSignatureOf(CacheImage()));
        CHECK(ContentSignatureOf(CacheImage()) != saved);

        image.Sequence += 5;
        image.Volumes[0].Generation += 1;
        image.Volumes[0].LastSeen += 9;
        CHECK(ContentSignatureOf(image) == saved);

        std::vector<u8> bytes(EncodedCacheSize(image));
        CHECK(EncodeCache(image, bytes));
        CacheImage decoded;
        CHECK(DecodeCache(bytes, decoded) == CacheDecode::OK);
        CHECK(ContentSignatureOf(decoded) == saved);

        CacheImage moved = image;
        moved.Volumes[0].Identity.Fingerprint ^= 1;
        CHECK(ContentSignatureOf(moved) != saved);

        CacheImage edited = image;
        AppEntry entry = edited.Volumes[0].Apps.At(0);
        entry.Path = "other/path.elf";
        edited.Volumes[0].Apps.Replace(0, entry);
        CHECK(ContentSignatureOf(edited) != saved);

        CacheImage fewer = image;
        fewer.Count--;
        CHECK(ContentSignatureOf(fewer) != saved);
    }

    void TestFindInFolder()
    {
        AppList list;
        CHECK(list.Add(EntryOf("mass:/b/zed.elf", "zed", 1, 0, 0, DeviceId::USB)));
        CHECK(list.Add(EntryOf("mc0:/a/Alpha.elf", "Alpha", 2, 0, 0, DeviceId::MEMORY_CARD_1)));
        CHECK(list.FindInFolder("mass:/b") == 0);
        CHECK(list.FindInFolder("mc0:/a") == 1);
        CHECK(list.FindInFolder("mc0:/missing") == list.Count());
        CHECK(list.FindInFolder("mc0:") == list.Count());

        CHECK(list.Add(EntryOf("mass:/b/second.elf", "second", 4, 0, 0, DeviceId::USB)));
        CHECK(list.FindInFolder("mass:/b") == list.Count());

        CHECK(list.Add(EntryOf("mass:/b/deep/third.elf", "third", 5, 0, 0, DeviceId::USB)));
        CHECK(list.FindInFolder("mass:/b/deep") == 3);
    }

    void TestAppList()
    {
        AppList list;
        CHECK(list.IsEmpty());
        CHECK(!list.Add(EntryOf("", "none", 0, 0)));
        CHECK(!list.Add(EntryOf("a", std::string(64, 'n').c_str(), 0, 0)));
        CHECK(!list.Add(EntryOf(std::string(256, 'p').c_str(), "n", 0, 0)));
        CHECK(list.Add(EntryOf(std::string(255, 'p').c_str(), std::string(63, 'n').c_str(), 0, 0)));

        list.Clear();
        CHECK(list.Add(EntryOf("mass:/b/zed.elf", "zed", 1, 0, 0, DeviceId::USB)));
        CHECK(list.Add(EntryOf("mc0:/a/Alpha.elf", "Alpha", 2, 0, 0, DeviceId::MEMORY_CARD_1)));
        CHECK(list.Add(EntryOf("mc1:/a/alpha.elf", "alpha", 3, 0, 0, DeviceId::MEMORY_CARD_2)));
        list.SortByName();

        CHECK(list.At(0).Path == "mc0:/a/Alpha.elf");
        CHECK(list.At(1).Path == "mc1:/a/alpha.elf");
        CHECK(list.At(2).Name == "zed");
        CHECK(list.Find("mass:/b/zed.elf") == 2);
        CHECK(list.Find("missing") == list.Count());
        CHECK(list.CountOf(DeviceId::USB) == 1);

        list.SetFlags(2, APP_MISSING);
        CHECK(list.At(2).Flags == APP_MISSING);

        list.Replace(2, EntryOf("mass:/b/zed.elf", "Zed renamed", 9, 8));
        CHECK(list.At(2).Name == "Zed renamed" && list.At(2).Size == 9);

        const AppList copy = list;
        list.Clear();
        CHECK(copy.Count() == 3 && copy.At(2).Name == "Zed renamed");
        CHECK(list.IsEmpty());

        AppList many;
        for (usize i = 0; i < 5000; i++)
        {
            const std::string path = "mass:/f" + std::to_string(i) + ".elf";
            CHECK(many.Add(EntryOf(path.c_str(), "n", 0, 0)));
        }

        CHECK(many.Count() == 5000);
        CHECK(many.At(4999).Path == "mass:/f4999.elf");
    }

    void TestFolderStack()
    {
        FolderStack stack;
        Path path;
        u8 depth = 0;

        CHECK(stack.IsEmpty());
        CHECK(!stack.Pop(path, depth));
        CHECK(!stack.Push("", 0));
        CHECK(!stack.Push(std::string(256, 'a'), 0));

        CHECK(stack.Push("mass:/", 0));
        CHECK(stack.Push("mass:/APPS", 1));
        CHECK(stack.Push(std::string(255, 'b'), 8));

        CHECK(stack.Pop(path, depth) && path.Size() == 255 && depth == 8);
        CHECK(stack.Pop(path, depth) && path.View() == "mass:/APPS" && depth == 1);
        CHECK(stack.Pop(path, depth) && path.View() == "mass:/" && depth == 0);
        CHECK(stack.IsEmpty());

        usize pushed = 0;
        while (stack.Push(std::string(200, 'c'), 2)) pushed++;

        CHECK(pushed > 1000 && pushed < FolderStack::MAX_BYTES);
        stack.Clear();
        CHECK(stack.IsEmpty());
    }

    void TestVolumeIdentity()
    {
        VolumeIdentity card;
        card.Kind = VolumeKind::MEMORY_CARD;
        card.Port = 0;
        card.Fingerprint = 5;

        VolumeIdentity other = card;
        CHECK(IsSameVolume(card, other));

        other.Port = 1;
        CHECK(!IsSameVolume(card, other));

        other = card;
        other.Fingerprint = 6;
        CHECK(!IsSameVolume(card, other));

        other = card;
        other.Kind = VolumeKind::FAT;
        CHECK(!IsSameVolume(card, other));
        CHECK(!IsSameVolume(VolumeIdentity(), VolumeIdentity()));

        VolumeIdentity stick;
        stick.Kind = VolumeKind::FAT;
        stick.Serial = 0xAAAA;
        stick.Sectors = 100;
        stick.Fingerprint = 1;

        VolumeIdentity moved = stick;
        moved.Fingerprint = 2;
        CHECK(IsSameVolume(stick, moved));

        moved.Sectors = 101;
        CHECK(!IsSameVolume(stick, moved));

        moved = stick;
        moved.Serial = 0xBBBB;
        CHECK(!IsSameVolume(stick, moved));

        VolumeIdentity noSerial = stick;
        noSerial.Serial = 0;
        VolumeIdentity noSerialOther = noSerial;
        CHECK(IsSameVolume(noSerial, noSerialOther));
        noSerialOther.Fingerprint = 9;
        CHECK(!IsSameVolume(noSerial, noSerialOther));
        CHECK(!IsSameVolume(stick, noSerialOther));
    }

    void TestRootFingerprint()
    {
        RootFingerprint first;
        first.Add("APPS", 0, 100);
        first.Add("Boot.ELF", 5000, 200);

        RootFingerprint reordered;
        reordered.Add("boot.elf", 5000, 200);
        reordered.Add("apps", 0, 100);
        CHECK(first.Value() == reordered.Value());

        RootFingerprint otherSize;
        otherSize.Add("APPS", 0, 100);
        otherSize.Add("Boot.ELF", 5001, 200);
        CHECK(first.Value() != otherSize.Value());

        RootFingerprint otherDate;
        otherDate.Add("APPS", 0, 101);
        otherDate.Add("Boot.ELF", 5000, 200);
        CHECK(first.Value() != otherDate.Value());

        RootFingerprint fewer;
        fewer.Add("APPS", 0, 100);
        CHECK(first.Value() != fewer.Value());
        CHECK(RootFingerprint().Value() != fewer.Value());
    }

    AppList ListOf(std::initializer_list<AppEntry> entries)
    {
        AppList list;
        for (const AppEntry& entry : entries) CHECK(list.Add(entry));

        return list;
    }

    void TestMerge()
    {
        const AppList cached = ListOf({EntryOf("p/a.elf", "A", 1, 1, APP_HEADER_CHECKED), EntryOf("p/b.elf", "B", 2, 2),
                                       EntryOf("p/c.elf", "C", 3, 3, APP_HAS_ICON)});
        const AppList walked = ListOf({EntryOf("p/a.elf", "A", 1, 1), EntryOf("p/c.elf", "C", 30, 3),
                                       EntryOf("p/d.elf", "D", 4, 4)});

        AppList partial = MergeApps(cached, walked, true);
        CHECK(partial.Count() == 4);
        CHECK(partial.Find("p/a.elf") != 4 && partial.At(partial.Find("p/a.elf")).Flags == APP_HEADER_CHECKED);
        CHECK(partial.At(partial.Find("p/c.elf")).Size == 30);
        CHECK(partial.At(partial.Find("p/c.elf")).Flags == 0);
        CHECK(partial.Find("p/b.elf") != 4);
        CHECK(partial.Find("p/d.elf") != 4);

        const AppList complete = MergeApps(cached, walked, false);
        CHECK(complete.Count() == 3);
        CHECK(complete.Find("p/b.elf") == 3);

        CHECK(MergeApps(AppList(), AppList(), true).IsEmpty());
        CHECK(MergeApps(cached, AppList(), true).Count() == 3);
        CHECK(MergeApps(cached, AppList(), false).IsEmpty());
        CHECK(MergeApps(AppList(), walked, false).Count() == 3);
    }

    void TestMergeKeepsMissingOnlyForUnseen()
    {
        const AppList cached = ListOf({EntryOf("p/a.elf", "A", 1, 1, APP_MISSING)});
        const AppList walked = ListOf({EntryOf("p/a.elf", "A", 1, 1)});

        CHECK(MergeApps(cached, walked, true).At(0).Flags == 0);
        CHECK(MergeApps(cached, AppList(), true).At(0).Flags == APP_MISSING);
    }

    void TestCompareAndStale()
    {
        const AppList cached = ListOf({EntryOf("p/a.elf", "A", 1, 1), EntryOf("p/b.elf", "B", 2, 2),
                                       EntryOf("p/c.elf", "C", 3, 3)});
        const AppList walked = ListOf({EntryOf("p/a.elf", "A", 1, 1), EntryOf("p/c.elf", "C", 9, 3),
                                       EntryOf("p/d.elf", "D", 4, 4)});

        const CacheDelta part = CompareWithCache(cached, walked, false);
        CHECK(part.Same == 1 && part.Changed == 1 && part.Added == 1 && part.Removed == 0);

        const CacheDelta whole = CompareWithCache(cached, walked, true);
        CHECK(whole.Removed == 1);

        CHECK(!IsCacheStale(whole));
        CHECK(!IsCacheStale(CacheDelta()));

        CacheDelta few;
        few.Changed = MIN_STALE_PROGRAMS - 1;
        CHECK(!IsCacheStale(few));

        CacheDelta half;
        half.Same = 8;
        half.Changed = 8;
        CHECK(!IsCacheStale(half));
        half.Added = 1;
        CHECK(IsCacheStale(half));

        CHECK(CompareWithCache(AppList(), AppList(), true).Same == 0);
        CHECK(CompareWithCache(cached, AppList(), false).Removed == 0);
        CHECK(CompareWithCache(cached, AppList(), true).Removed == 3);
    }

    void TestClonedVolumeIsStale()
    {
        AppList cached;
        AppList walked;

        for (int i = 0; i < 20; i++)
        {
            const std::string path = "mass:/old" + std::to_string(i) + ".elf";
            CHECK(cached.Add(EntryOf(path.c_str(), "Old", 1, 1)));
        }

        for (int i = 0; i < 12; i++)
        {
            const std::string path = "mass:/new" + std::to_string(i) + ".elf";
            CHECK(walked.Add(EntryOf(path.c_str(), "New", 1, 1)));
        }

        CHECK(IsCacheStale(CompareWithCache(cached, walked, false)));
    }
}

int main()
{
    TestRoundTrip();
    TestEmptyImage();
    TestEncodeNeedsRoom();
    TestLayoutBytes();
    TestEveryTruncation();
    TestEveryByteFlip();
    TestTrailingBytes();
    TestHostileHeader();
    TestHostileVolume();
    TestHostileEntry();
    TestZeroSizedAndGarbage();
    TestFullVolume();
    TestPrune();
    TestContentCrc();
    TestContentSignature();
    TestAppList();
    TestFindInFolder();
    TestFolderStack();
    TestVolumeIdentity();
    TestRootFingerprint();
    TestMerge();
    TestMergeKeepsMissingOnlyForUnseen();
    TestCompareAndStale();
    TestClonedVolumeIsStale();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
