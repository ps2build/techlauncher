#include "Core/Crc32.h"
#include "Core/Sort.h"
#include "Core/EditBuffer.h"
#include "Storage/BlockRead.h"
#include "Storage/Clipboard.h"
#include "Storage/ConsoleInfoText.h"
#include "Storage/CopyResume.h"
#include "Storage/EntryOrder.h"
#include "Storage/HexWindow.h"
#include "Storage/ItemList.h"
#include "Storage/OperationPlan.h"
#include "Protocol.h"
#include "Storage/Device.h"
#include "Storage/Path.h"
#include "Storage/ReplaceFlow.h"
#include "Storage/SettingsMerge.h"
#include "Storage/SortMode.h"
#include "Storage/TextFile.h"
#include "Storage/TransferRules.h"
#include "Platform/Deadline.h"
#include "Ui/AppsFilter.h"
#include "Ui/ConfirmBody.h"
#include "Ui/HelpRows.h"
#include "Ui/LaunchText.h"
#include "Ui/ConfirmQuestion.h"
#include "Ui/HexViewText.h"
#include "Ui/KeyGrid.h"
#include "Ui/MarkSet.h"
#include "Ui/PendingValue.h"
#include "Ui/SortCarry.h"
#include "Ui/StripFit.h"

#include <cstdio>
#include <cstring>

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

    Storage::Placement PlacementOf(const char* item, const char* folder, const char* target, const Storage::DeviceId device,
                                   const bool exists)
    {
        Storage::Placement placement;
        placement.ItemPath = item;
        placement.DestinationFolder = folder;
        placement.DestinationPath = target;
        placement.HasDevice = true;
        placement.Device = device;
        placement.Exists = exists;
        return placement;
    }

    void TestPercent()
    {
        CHECK(Storage::PercentOf(0, 0) == 0);
        CHECK(Storage::PercentOf(5, 0) == 0);
        CHECK(Storage::PercentOf(0, 100) == 0);
        CHECK(Storage::PercentOf(46, 100) == 46);
        CHECK(Storage::PercentOf(1, 3) == 33);
        CHECK(Storage::PercentOf(2, 3) == 66);
        CHECK(Storage::PercentOf(100, 100) == 100);
        CHECK(Storage::PercentOf(200, 100) == 100);
        CHECK(Storage::PercentOf(4000000000ull, 4294967295ull) == 93);
        CHECK(Storage::PercentOf(8ull << 30, 16ull << 30) == 50);
    }

    void TestRoom()
    {
        CHECK(Storage::HasRoom(100, false, 0));
        CHECK(Storage::HasRoom(100, true, 100));
        CHECK(Storage::HasRoom(100, true, 101));
        CHECK(!Storage::HasRoom(101, true, 100));
        CHECK(Storage::HasRoom(0, true, 0));

        CHECK(Storage::ReplaceRoomNeeded(100, 100) == 100);
        CHECK(Storage::ReplaceRoomNeeded(100, 400) == 100);
        CHECK(Storage::ReplaceRoomNeeded(1000, 100) == 1900);
        CHECK(Storage::ReplaceRoomNeeded(1000000, 100000) == 1900000);
        CHECK(Storage::ReplaceRoomNeeded(0, 50) == 0);

        Storage::TreeStats oneFile;
        oneFile.Bytes = 1;
        oneFile.Files = 1;
        CHECK(Storage::CardRoomNeeded(1, oneFile) == 1 + 1023 + 512 + 1024);

        Storage::TreeStats folder;
        folder.Files = 2;
        folder.Folders = 1;
        CHECK(Storage::CardRoomNeeded(2048, folder) == 2048 + 2 * 1023 + 5 * 512 + 1024);
        CHECK(Storage::HasRoom(Storage::ReplaceRoomNeeded(1000000, 100000), true, 1900000));
        CHECK(!Storage::HasRoom(Storage::ReplaceRoomNeeded(1000000, 100000), true, 1500000));
    }

    void TestClose()
    {
        CHECK(Storage::IsCloseSuccessful(0));
        CHECK(Storage::IsCloseSuccessful(2));
        CHECK(Storage::IsCloseSuccessful(256));
        CHECK(!Storage::IsCloseSuccessful(-1));
        CHECK(!Storage::IsCloseSuccessful(-5));
    }

    void TestResetPlan()
    {
        static Storage::OperationPlan plan;

        plan.Verdicts[0] = Storage::Verdict::EXISTS;
        plan.Verdicts[Storage::MAX_ITEMS - 1] = Storage::Verdict::NAME_INVALID;
        plan.Replaces[5] = true;
        plan.Stats[7].Bytes = 99;
        plan.Stats[Storage::MAX_ITEMS - 1].Files = 3;
        plan.TotalBytes = 10;
        plan.RoomBytes = 20;
        plan.Skipped = 2;

        Storage::ResetPlan(plan);

        bool isReset = true;
        for (usize i = 0; i < Storage::MAX_ITEMS; i++)
        {
            isReset = isReset && plan.Verdicts[i] == Storage::Verdict::OK && !plan.Replaces[i] &&
                      plan.Stats[i].Bytes == 0 && plan.Stats[i].Files == 0;
        }

        CHECK(isReset);
        CHECK(plan.TotalBytes == 0 && plan.RoomBytes == 0 && plan.Skipped == 0);
    }

    void TestStripFit()
    {
        const i32 widths[] = {80, 100, 80, 60};

        CHECK(Ui::CountFittingItems(widths, 18, 1000) == 4);
        CHECK(Ui::CountFittingItems(widths, 18, 80 + 18 + 100 + 18 + 80 + 18 + 60) == 4);
        CHECK(Ui::CountFittingItems(widths, 18, 80 + 18 + 100 + 18 + 80 + 18 + 59) == 3);
        CHECK(Ui::CountFittingItems(widths, 18, 80 + 18 + 100) == 2);
        CHECK(Ui::CountFittingItems(widths, 18, 80 + 18 + 99) == 1);
        CHECK(Ui::CountFittingItems(widths, 18, 80) == 1);
        CHECK(Ui::CountFittingItems(widths, 18, 79) == 0);
        CHECK(Ui::CountFittingItems(widths, 18, 0) == 0);
        CHECK(Ui::CountFittingItems(widths, 18, -5) == 0);
        CHECK(Ui::CountFittingItems({}, 18, 100) == 0);
    }

    void TestSort()
    {
        u16 none[1] = {7};
        Core::Sort(none, 0, [](const u16 left, const u16 right) { return left < right; });
        CHECK(none[0] == 7);

        u32 values[97];
        u32 seed = 12345;
        for (u32& value : values)
        {
            seed = seed * 1103515245u + 12345u;
            value = (seed >> 16) % 50;
        }

        Core::Sort(values, 97, [](const u32 left, const u32 right) { return left < right; });

        bool isOrdered = true;
        for (usize i = 1; i < 97; i++) isOrdered = isOrdered && values[i - 1] <= values[i];
        CHECK(isOrdered);

        u8 falling[5] = {1, 2, 3, 4, 5};
        Core::Sort(falling, 5, [](const u8 left, const u8 right) { return left > right; });
        CHECK(falling[0] == 5 && falling[4] == 1);
    }

    void TestBlockRead()
    {
        CHECK(Storage::ReadPieceOf("mmce0:/APPS/A.ELF", 64 * 1024) == Storage::READ_PIECE_BYTES);
        CHECK(Storage::ReadPieceOf("mmce1:/A.ELF", 1024) == 1024);
        CHECK(Storage::ReadPieceOf("mass:/A.ELF", 64 * 1024) == 64 * 1024);
        CHECK(Storage::ReadPieceOf("mc0:/A.ELF", 64 * 1024) == 64 * 1024);

        const char* const name = "blockread.tmp";
        static unsigned char written[3 * Storage::READ_PIECE_BYTES + 5];
        for (usize i = 0; i < sizeof(written); i++) written[i] = static_cast<unsigned char>(i * 7);

        std::FILE* const out = std::fopen(name, "wb");
        CHECK(out != nullptr);
        if (out == nullptr) return;

        std::fwrite(written, 1, sizeof(written), out);
        std::fclose(out);

        static unsigned char read[sizeof(written) + 10];
        std::FILE* const in = Storage::OpenStream(name);
        CHECK(in != nullptr);
        if (in == nullptr) return;

        CHECK(Storage::ReadStream(in, read, sizeof(read)) == sizeof(written));
        CHECK(std::memcmp(read, written, sizeof(written)) == 0);
        std::fclose(in);
        std::remove(name);
    }

    void TestPaths()
    {
        CHECK(Storage::IsSamePath("mc0:/APPS", "MC0:/apps"));
        CHECK(Storage::IsSamePath("mc0:/APPS/", "mc0:/APPS"));
        CHECK(Storage::IsSamePath("mc0:/", "mc0:/"));
        CHECK(!Storage::IsSamePath("mc0:/", "mc0:"));
        CHECK(!Storage::IsSamePath("mc0:/APPS", "mc0:/APPS2"));

        CHECK(Storage::IsInsidePath("mc0:/A/B", "mc0:/A"));
        CHECK(Storage::IsInsidePath("mc0:/A", "mc0:/A"));
        CHECK(Storage::IsInsidePath("mc0:/a/b", "MC0:/A"));
        CHECK(!Storage::IsInsidePath("mc0:/AB", "mc0:/A"));
        CHECK(!Storage::IsInsidePath("mc0:/A", "mc0:/A/B"));
        CHECK(Storage::IsInsidePath("mc0:/A", "mc0:/"));
    }

    void TestVerdicts()
    {
        using namespace Storage;
        TreeStats stats;
        stats.LongestName = 12;
        stats.LongestRelativePath = 20;

        CHECK(JudgePlacement(PlacementOf("mc0:/SAVE", "mass:/X", "mass:/X/SAVE", DeviceId::USB, false), stats) ==
              Verdict::OK);
        CHECK(JudgePlacement(PlacementOf("mc0:/SAVE", "mass:/X", "mass:/X/SAVE", DeviceId::USB, true), stats) ==
              Verdict::EXISTS);
        CHECK(JudgePlacement(PlacementOf("mc0:/SAVE", "mc0:/SAVE/SUB", "mc0:/SAVE/SUB/SAVE", DeviceId::MEMORY_CARD_1, false),
                             stats) == Verdict::INSIDE_ITSELF);
        CHECK(JudgePlacement(PlacementOf("mc0:/SAVE", "mc0:/SAVE", "mc0:/SAVE/SAVE", DeviceId::MEMORY_CARD_1, false),
                             stats) == Verdict::INSIDE_ITSELF);

        stats.LongestName = 31;
        CHECK(JudgePlacement(PlacementOf("mass:/A", "mc0:/", "mc0:/A", DeviceId::MEMORY_CARD_1, false), stats) ==
              Verdict::OK);
        stats.LongestName = 32;
        CHECK(JudgePlacement(PlacementOf("mass:/A", "mc0:/", "mc0:/A", DeviceId::MEMORY_CARD_1, false), stats) ==
              Verdict::NAME_TOO_LONG);
        CHECK(JudgePlacement(PlacementOf("mass:/A", "mc1:/", "mc1:/A", DeviceId::MEMORY_CARD_2, false), stats) ==
              Verdict::NAME_TOO_LONG);
        CHECK(JudgePlacement(PlacementOf("mc0:/A", "mass:/", "mass:/A", DeviceId::USB, false), stats) == Verdict::OK);
        stats.LongestName = 128;
        CHECK(JudgePlacement(PlacementOf("mc0:/A", "mass:/", "mass:/A", DeviceId::USB, false), stats) ==
              Verdict::NAME_TOO_LONG);

        stats.LongestName = 5;
        stats.Depth = 8;
        CHECK(JudgePlacement(PlacementOf("mc0:/A", "mass:/", "mass:/A", DeviceId::USB, false), stats) == Verdict::OK);
        stats.Depth = 9;
        CHECK(JudgePlacement(PlacementOf("mc0:/A", "mass:/", "mass:/A", DeviceId::USB, false), stats) ==
              Verdict::TOO_DEEP);

        stats.Depth = 1;
        stats.LongestRelativePath = 255 - 7;
        CHECK(JudgePlacement(PlacementOf("mc0:/A", "mass:/", "mass:/A", DeviceId::USB, false), stats) == Verdict::OK);
        stats.LongestRelativePath = 255 - 7 + 1;
        CHECK(JudgePlacement(PlacementOf("mc0:/A", "mass:/", "mass:/A", DeviceId::USB, false), stats) ==
              Verdict::PATH_TOO_LONG);
    }

    void TestSourceRules()
    {
        using namespace Storage;
        TreeStats stats;
        stats.Depth = 8;
        stats.LongestRelativePath = 255 - 6;

        CHECK(JudgeSource("mass:/", stats) == Verdict::OK);
        CHECK(JudgeSource("mass:/A", stats) == Verdict::PATH_TOO_LONG);

        stats.LongestRelativePath = 10;
        stats.Depth = 9;
        CHECK(JudgeSource("mass:/A", stats) == Verdict::TOO_DEEP);
    }

    void TestCopyComplete()
    {
        Storage::TreeStats planned;
        planned.Files = 3;
        planned.Bytes = 5000000000ull;

        CHECK(Storage::IsCopyComplete(planned, 3, 5000000000ull));
        CHECK(!Storage::IsCopyComplete(planned, 2, 5000000000ull));
        CHECK(!Storage::IsCopyComplete(planned, 3, 4999999999ull));
        CHECK(Storage::IsCopyComplete(Storage::TreeStats(), 0, 0));
    }

    void TestSettingsMerge()
    {
        using namespace Storage;
        const Settings defaults;

        Settings user;
        user.Motion = MotionMode::REDUCED;

        Settings file;
        file.Colours = ColourSet::COBALT;
        file.Motion = MotionMode::FULL;

        CHECK(ChangedFields(defaults, defaults) == 0);
        CHECK(ChangedFields(defaults, user) == FIELD_MOTION);

        user.Colours = ColourSet::ICE;
        CHECK(ChangedFields(defaults, user) == (FIELD_MOTION | FIELD_COLOURS));

        const Settings none = MergeLoadedSettings(user, file, 0);
        CHECK(none == file);

        const Settings motionOnly = MergeLoadedSettings(user, file, FIELD_MOTION);
        CHECK(motionOnly.Motion == MotionMode::REDUCED);
        CHECK(motionOnly.Colours == ColourSet::COBALT);

        Settings sortUser;
        sortUser.FilesSort = SortMode::SIZE;
        CHECK(ChangedFields(defaults, sortUser) == FIELD_FILES_SORT);
        CHECK(MergeLoadedSettings(sortUser, file, FIELD_FILES_SORT).FilesSort == SortMode::SIZE);
        CHECK(MergeLoadedSettings(sortUser, file, 0).FilesSort == SortMode::NAME);

        const Settings both = MergeLoadedSettings(user, file, FIELD_MOTION | FIELD_COLOURS);
        CHECK(both == user);

        Settings confirmUser;
        confirmUser.Confirm = ConfirmMode::SWAPPED;
        CHECK(ChangedFields(defaults, confirmUser) == FIELD_CONFIRM);
        CHECK(MergeLoadedSettings(confirmUser, file, FIELD_CONFIRM).Confirm == ConfirmMode::SWAPPED);
        CHECK(MergeLoadedSettings(confirmUser, file, FIELD_MOTION).Confirm == ConfirmMode::REGION);

        Settings iconUser;
        iconUser.IconAnimation = IconAnimationMode::OFF;
        CHECK(ChangedFields(defaults, iconUser) == FIELD_ICON_ANIMATION);
        CHECK(MergeLoadedSettings(iconUser, file, FIELD_ICON_ANIMATION).IconAnimation == IconAnimationMode::OFF);
        CHECK(MergeLoadedSettings(iconUser, file, FIELD_MOTION).IconAnimation == IconAnimationMode::ON);

        Settings positionUser;
        positionUser.Position = {3, -4};
        CHECK(ChangedFields(defaults, positionUser) == FIELD_PICTURE_POSITION);
        CHECK(MergeLoadedSettings(positionUser, file, FIELD_PICTURE_POSITION).Position == PicturePosition({3, -4}));
        CHECK(MergeLoadedSettings(positionUser, file, FIELD_MOTION).Position == PicturePosition());
    }

    void TestItemList()
    {
        static Storage::ItemList items;

        Storage::ResetItems(items, "mc0:/");
        CHECK(items.Count == 0);
        CHECK(Storage::AddItem(items, "icon.sys"));
        CHECK(Storage::AddItem(items, "list.icn"));
        CHECK(items.Count == 2);
        CHECK(items.Names[1].View() == "list.icn");
        CHECK(items.Folder.View() == "mc0:/");

        char longName[200];
        std::memset(longName, 'a', sizeof(longName));
        CHECK(!Storage::AddItem(items, std::string_view(longName, sizeof(longName))));
        CHECK(items.Count == 2);

        for (usize i = items.Count; i < Storage::MAX_ITEMS; i++)
        {
            CHECK(Storage::AddItem(items, "x"));
        }

        CHECK(!Storage::AddItem(items, "full"));
        CHECK(items.Count == Storage::MAX_ITEMS);
    }

    void TestClipboard()
    {
        static Storage::ItemList items;

        CHECK(Storage::IsClipboardEmpty());

        Storage::ResetItems(items, "mass:/APPS");
        Storage::AddItem(items, "one");
        Storage::AddItem(items, "two");
        Storage::SetClipboard(Storage::ClipboardMode::MOVE, items);

        CHECK(!Storage::IsClipboardEmpty());
        CHECK(Storage::ModeOfClipboard() == Storage::ClipboardMode::MOVE);
        CHECK(Storage::ItemsOnClipboard().Count == 2);
        CHECK(Storage::ItemsOnClipboard().Folder.View() == "mass:/APPS");

        Storage::AddItem(items, "three");
        CHECK(Storage::ItemsOnClipboard().Count == 2);

        Storage::SetClipboard(Storage::ClipboardMode::COPY, items);
        CHECK(Storage::ModeOfClipboard() == Storage::ClipboardMode::COPY);
        CHECK(Storage::ItemsOnClipboard().Count == 3);

        Storage::ClearClipboard();
        CHECK(Storage::IsClipboardEmpty());
    }

    Storage::Entry MakeEntry(const char* const name, const bool isDirectory, const u32 size, const u16 year,
                             const u8 month, const u8 day, const u16 id = 0)
    {
        Storage::Entry entry;
        entry.Name.Assign(name);
        entry.IsDirectory = isDirectory;
        entry.Size = size;
        entry.Year = year;
        entry.Month = month;
        entry.Day = day;
        entry.Id = id;
        return entry;
    }

    bool Before(const Storage::SortMode mode, const Storage::Entry& left, const Storage::Entry& right,
                const char* const leftTitle = "", const char* const rightTitle = "")
    {
        return Storage::EntryComesBefore(mode, left, leftTitle, right, rightTitle);
    }

    void TestSortMode()
    {
        using Storage::SortMode;

        CHECK(Storage::StepSortMode(SortMode::NAME, 1) == SortMode::CHANGED);
        CHECK(Storage::StepSortMode(SortMode::CHANGED, 1) == SortMode::SIZE);
        CHECK(Storage::StepSortMode(SortMode::SIZE, 1) == SortMode::TITLE);
        CHECK(Storage::StepSortMode(SortMode::TITLE, 1) == SortMode::NAME);
        CHECK(Storage::StepSortMode(SortMode::NAME, -1) == SortMode::TITLE);
        CHECK(Storage::StepSortMode(SortMode::SIZE, -1) == SortMode::CHANGED);
    }

    void TestEntryOrder()
    {
        using Storage::SortMode;

        const Storage::Entry folderB = MakeEntry("b", true, 0, 2020, 1, 1);
        const Storage::Entry folderZ = MakeEntry("Z", true, 0, 2024, 1, 1);
        const Storage::Entry fileA = MakeEntry("A.elf", false, 10, 2021, 5, 5);
        const Storage::Entry fileC = MakeEntry("c.elf", false, 900, 2023, 5, 5);
        const Storage::Entry fileD = MakeEntry("d.elf", false, 900, 2023, 5, 5);
        const Storage::Entry undated = MakeEntry("a2.elf", false, 5000, 0, 0, 0);

        for (u8 mode = 0; mode < static_cast<u8>(SortMode::COUNT); mode++)
        {
            const SortMode current = static_cast<SortMode>(mode);

            CHECK(Before(current, folderZ, fileA));
            CHECK(!Before(current, fileA, folderZ));
            CHECK(!Before(current, fileA, fileA));
        }

        CHECK(Before(SortMode::NAME, folderB, folderZ));
        CHECK(Before(SortMode::NAME, fileA, fileC));
        CHECK(Before(SortMode::NAME, fileA, undated));

        CHECK(Before(SortMode::CHANGED, fileC, fileA));
        CHECK(Before(SortMode::CHANGED, folderZ, folderB));
        CHECK(Before(SortMode::CHANGED, fileC, undated));
        CHECK(!Before(SortMode::CHANGED, undated, fileA));
        CHECK(Before(SortMode::CHANGED, fileC, fileD));

        CHECK(Before(SortMode::SIZE, undated, fileC));
        CHECK(Before(SortMode::SIZE, fileC, fileA));
        CHECK(Before(SortMode::SIZE, fileC, fileD));
        CHECK(!Before(SortMode::SIZE, fileD, fileC));
        CHECK(Before(SortMode::SIZE, folderB, folderZ));

        CHECK(Before(SortMode::TITLE, fileD, fileA, "Alpha", "Zulu"));
        CHECK(Before(SortMode::TITLE, fileD, fileA, "alpha", "Zulu"));
        CHECK(!Before(SortMode::TITLE, fileA, fileD, "Zulu", "alpha"));
        CHECK(Before(SortMode::TITLE, fileA, fileC, "same", "SAME"));
        CHECK(!Before(SortMode::TITLE, fileC, fileA, "same", "SAME"));
    }

    void TestSortCarry()
    {
        const Storage::Entry before[] = {MakeEntry("a", false, 0, 0, 0, 0, 0), MakeEntry("b", false, 0, 0, 0, 0, 1),
                                         MakeEntry("c", false, 0, 0, 0, 0, 2), MakeEntry("d", false, 0, 0, 0, 0, 3)};
        const Storage::Entry after[] = {before[3], before[1], before[0], before[2]};

        Ui::MarkSet marks;
        Ui::ToggleMark(marks, 0);
        Ui::ToggleMark(marks, 2);

        Ui::SortCarry carry;
        Ui::CaptureCarry(carry, before, 2, marks);
        CHECK(carry.IsValid);

        i32 focus = 2;
        Ui::ApplyCarry(carry, after, focus, marks);
        CHECK(!carry.IsValid);
        CHECK(focus == 3);
        CHECK(marks.Count == 2);
        CHECK(Ui::IsMarked(marks, 2) && Ui::IsMarked(marks, 3));
        CHECK(!Ui::IsMarked(marks, 0) && !Ui::IsMarked(marks, 1));

        Ui::CaptureCarry(carry, before, 1, Ui::MarkSet());
        const Storage::Entry fewer[] = {before[0], before[2]};
        focus = 1;
        Ui::ApplyCarry(carry, fewer, focus, marks);
        CHECK(focus == 1);
        CHECK(marks.Count == 0);

        Ui::CaptureCarry(carry, std::span<const Storage::Entry>(), -1, Ui::MarkSet());
        CHECK(carry.IsValid);
    }

    void TestSortCarryTwoSteps()
    {
        const Storage::Entry orderA[] = {MakeEntry("a", false, 0, 0, 0, 0, 0), MakeEntry("b", false, 0, 0, 0, 0, 1),
                                         MakeEntry("c", false, 0, 0, 0, 0, 2), MakeEntry("d", false, 0, 0, 0, 0, 3)};
        const Storage::Entry orderB[] = {orderA[3], orderA[1], orderA[0], orderA[2]};
        const Storage::Entry orderC[] = {orderA[1], orderA[2], orderA[3], orderA[0]};

        Ui::MarkSet marks;
        Ui::ToggleMark(marks, 0);
        Ui::ToggleMark(marks, 2);

        Ui::SortCarry carry;
        i32 focus = 2;

        Ui::BeginCarry(carry, orderA, focus, marks, true, false);
        CHECK(!carry.IsValid);
        Ui::FinishCarry(carry, orderA, focus, marks, true);
        CHECK(focus == 2 && marks.Count == 2);

        Ui::BeginCarry(carry, orderA, focus, marks, true, true);
        Ui::FinishCarry(carry, orderB, focus, marks, true);
        CHECK(focus == 3);
        CHECK(marks.Count == 2 && Ui::IsMarked(marks, 2) && Ui::IsMarked(marks, 3));

        Ui::BeginCarry(carry, orderB, focus, marks, true, true);
        Ui::FinishCarry(carry, orderC, focus, marks, true);
        CHECK(focus == 1);
        CHECK(marks.Count == 2 && Ui::IsMarked(marks, 1) && Ui::IsMarked(marks, 3));

        Ui::BeginCarry(carry, orderC, focus, marks, false, true);
        CHECK(!carry.IsValid);
        Ui::BeginCarry(carry, orderC, focus, marks, true, true);
        Ui::FinishCarry(carry, orderC, focus, marks, false);
        CHECK(!carry.IsValid);
    }

    void TestMarks()
    {
        Ui::MarkSet marks;

        CHECK(marks.Count == 0);
        CHECK(!Ui::IsMarked(marks, 0));

        Ui::ToggleMark(marks, 0);
        Ui::ToggleMark(marks, 31);
        Ui::ToggleMark(marks, 32);
        Ui::ToggleMark(marks, 255);
        CHECK(marks.Count == 4);
        CHECK(Ui::IsMarked(marks, 0) && Ui::IsMarked(marks, 31) && Ui::IsMarked(marks, 32) && Ui::IsMarked(marks, 255));
        CHECK(!Ui::IsMarked(marks, 1) && !Ui::IsMarked(marks, 33));

        Ui::ToggleMark(marks, 31);
        CHECK(marks.Count == 3);
        CHECK(!Ui::IsMarked(marks, 31));

        Ui::ToggleMark(marks, -1);
        Ui::ToggleMark(marks, static_cast<i32>(Storage::MAX_ENTRIES));
        CHECK(marks.Count == 3);
        CHECK(!Ui::IsMarked(marks, static_cast<i32>(Storage::MAX_ENTRIES)));

        Ui::ClearMarks(marks);
        CHECK(marks.Count == 0);
        CHECK(!Ui::IsMarked(marks, 0) && !Ui::IsMarked(marks, 255));
    }

    void TestCleanupBound()
    {
        Storage::PartialCopy partial;
        CHECK(partial.Entries() == 0);
        CHECK(partial.IsRemovable(true) && partial.IsRemovable(false));

        partial.Folders = 1;
        partial.Files = Storage::CLEANUP_ENTRY_LIMIT - 1;
        CHECK(partial.Entries() == Storage::CLEANUP_ENTRY_LIMIT);
        CHECK(partial.IsRemovable(true));

        partial.Files++;
        CHECK(!partial.IsRemovable(true));
        CHECK(partial.IsRemovable(false));
    }

    void TestFileResume()
    {
        Storage::FileResume resume;
        CHECK(resume.IsOutputSizeValid(0));

        resume.Advance(65536);
        resume.Advance(65536);
        resume.Advance(100);
        CHECK(resume.Offset == 131172);
        CHECK(resume.IsOutputSizeValid(131172));
        CHECK(!resume.IsOutputSizeValid(131071));
        CHECK(!resume.IsOutputSizeValid(0));

        resume.Advance(5ull << 32);
        CHECK(resume.Offset == (5ull << 32) + 131172);
    }

    void TestFolderResume()
    {
        const char* const names[] = {"a", "b", "c", "d", "e"};
        constexpr u32 total = 5;
        u32 position = 0;
        auto next = [&position, &names]() -> const char* { return position < total ? names[position++] : nullptr; };

        using Storage::ResumeCheck;

        position = 0;
        CHECK(Storage::SkipToResume(0, "", next) == ResumeCheck::MATCHED);
        CHECK(position == 0);

        position = 0;
        CHECK(Storage::SkipToResume(3, "c", next) == ResumeCheck::MATCHED);
        CHECK(position == 3);

        position = 0;
        CHECK(Storage::SkipToResume(3, "x", next) == ResumeCheck::CHANGED);

        position = 0;
        CHECK(Storage::SkipToResume(3, "b", next) == ResumeCheck::CHANGED);

        position = 0;
        CHECK(Storage::SkipToResume(total, "e", next) == ResumeCheck::MATCHED);
        CHECK(next() == nullptr);

        position = 0;
        CHECK(Storage::SkipToResume(total + 1, "e", next) == ResumeCheck::TOO_FEW);
    }

    void TestTooWide()
    {
        using namespace Storage;
        TreeStats stats;
        CHECK(JudgeSource("mc0:/A", stats) == Verdict::OK);

        stats.IsTooWide = true;
        CHECK(JudgeSource("mc0:/A", stats) == Verdict::TOO_WIDE);
        CHECK(std::strlen(DescribeVerdict(Verdict::TOO_WIDE)) > 0);
        CHECK(std::strcmp(DescribeVerdict(Verdict::TOO_WIDE), "unknown") != 0);
    }

    void TestCopyPlanMatch()
    {
        Storage::TreeStats planned;
        planned.Files = 4;
        planned.Bytes = 1000;

        CHECK(Storage::IsCopyComplete(planned, 4, 1000));
        CHECK(!Storage::IsCopyComplete(planned, 5, 1000));
        CHECK(!Storage::IsCopyComplete(planned, 4, 1001));
    }

    void TestMemoryCardPath()
    {
        CHECK(Storage::IsMemoryCardPath("mc0:/APPS"));
        CHECK(Storage::IsMemoryCardPath("mc1:/"));
        CHECK(!Storage::IsMemoryCardPath("mass:/APPS"));
        CHECK(!Storage::IsMemoryCardPath("host:/x"));
    }

    void TestDeviceTable()
    {
        Storage::DeviceId id = Storage::DeviceId::USB;
        bool isSlotUsed[MONITOR_DEVICE_COUNT] = {};

        for (usize i = 0; i < Storage::DEVICE_COUNT; i++)
        {
            const Storage::DeviceInfo& info = Storage::Describe(static_cast<Storage::DeviceId>(i));
            if (info.MonitorSlot < 0) continue;

            CHECK(static_cast<u32>(info.MonitorSlot) < MONITOR_DEVICE_COUNT);
            CHECK(!isSlotUsed[info.MonitorSlot]);
            isSlotUsed[info.MonitorSlot] = true;
        }

        CHECK(Storage::IsMonitored(Storage::DeviceId::MEMORY_CARD_2));
        CHECK(!Storage::IsMonitored(Storage::DeviceId::HOST));
        CHECK(Storage::IsMonitored(Storage::DeviceId::DISC));
        CHECK(Storage::Describe(Storage::DeviceId::DISC).MonitorSlot == MONITOR_DEVICE_DISC);
        CHECK(!Storage::Describe(Storage::DeviceId::DISC).IsWritable);
        CHECK(!Storage::HasAppFiles(Storage::DeviceId::DISC));
        CHECK(Storage::HasAppFiles(Storage::DeviceId::MMCE_1));
        CHECK(Storage::Describe(Storage::DeviceId::DISC).IsOptional);
        CHECK(Storage::Describe(Storage::DeviceId::MMCE_1).IsOptional);

        CHECK(Storage::FindDevice("mmce0:/APPS", id) && id == Storage::DeviceId::MMCE_1);
        CHECK(Storage::FindDevice("mmce1:/", id) && id == Storage::DeviceId::MMCE_2);
        CHECK(Storage::FindDevice("mc0:/APPS", id) && id == Storage::DeviceId::MEMORY_CARD_1);
        CHECK(Storage::FindDevice("cdfs:/SYSTEM.CNF", id) && id == Storage::DeviceId::DISC);
        CHECK(!Storage::IsMemoryCardPath("mmce0:/APPS"));

        CHECK(!Storage::IsWritablePath("cdfs:/DATA"));
        CHECK(Storage::IsWritablePath("mmce0:/APPS"));
        CHECK(Storage::IsWritablePath("mass:/"));
        CHECK(Storage::IsWritablePath("unknown:/a"));
    }

    void TestHostPath()
    {
        Storage::DeviceId id = Storage::DeviceId::USB;

        CHECK(Storage::IsHostProgram("host:launcher.elf"));
        CHECK(Storage::IsHostProgram("host:/sub/other.elf"));
        CHECK(!Storage::IsHostProgram("mc0:/APPS/launcher.elf"));
        CHECK(!Storage::IsHostProgram("ghost:launcher.elf"));
        CHECK(!Storage::IsHostProgram(""));

        CHECK(Storage::FindDevice("host:/sub/a.elf", id) && id == Storage::DeviceId::HOST);
        CHECK(Storage::FindDevice("host:/", id) && id == Storage::DeviceId::HOST);
        CHECK(!Storage::IsMemoryCardPath("host:/sub"));
        CHECK(Storage::IsDeviceRoot("host:/"));
        CHECK(Storage::JoinPath("host:/", "sub").View() == "host:/sub");
        CHECK(Storage::JoinPath("host:/sub", "a.elf").View() == "host:/sub/a.elf");
        CHECK(Storage::ParentOf("host:/sub").View() == "host:/");
        CHECK(Storage::ParentOf("host:/sub/a.elf").View() == "host:/sub");
        CHECK(Storage::ParentOf("host:/").IsEmpty());
        CHECK(Storage::SiblingPath("host:launcher.elf", "launcher.cfg").View() == "host:launcher.cfg");

        CHECK(Storage::Describe(Storage::DeviceId::HOST).IsOptional);
        CHECK(!Storage::Describe(Storage::DeviceId::USB).IsOptional);
        CHECK(Storage::Describe(Storage::DeviceId::HOST).CardPort < 0);

        const char* const longName = "a_name_that_is_longer_than_thirty_two_bytes.elf";
        CHECK(Storage::NameLimitOf(true, Storage::DeviceId::HOST) == Storage::LISTED_NAME_LIMIT);
        CHECK(Storage::JudgeName(longName, true, Storage::DeviceId::HOST, false) == Storage::Verdict::OK);
        CHECK(Storage::JudgeName(longName, true, Storage::DeviceId::MEMORY_CARD_1, false) ==
              Storage::Verdict::NAME_TOO_LONG);
    }

    void TestHexWindow()
    {
        CHECK(Storage::HexMaxTop(0, 18) == 0);
        CHECK(Storage::HexMaxTop(288, 18) == 0);
        CHECK(Storage::HexMaxTop(289, 18) == 16);
        CHECK(Storage::HexMaxTop(1000, 18) == 45 * 16);

        CHECK(Storage::HexMovedTop(0, -1, 1000, 18) == 0);
        CHECK(Storage::HexMovedTop(0, 1, 1000, 18) == 16);
        CHECK(Storage::HexMovedTop(0, 18, 1000, 18) == 288);
        CHECK(Storage::HexMovedTop(700, 18, 1000, 18) == 720);
        CHECK(Storage::HexMovedTop(16, -18, 1000, 18) == 0);
        CHECK(Storage::HexMovedTop(0, 5, 100, 18) == 0);

        CHECK(Storage::HexWindowCovers(0, 512, 0, 18, 100000));
        CHECK(Storage::HexWindowCovers(0, 512, 224, 18, 100000));
        CHECK(!Storage::HexWindowCovers(0, 512, 240, 18, 100000));
        CHECK(!Storage::HexWindowCovers(512, 512, 496, 18, 100000));
        CHECK(Storage::HexWindowCovers(0, 100, 0, 18, 100));
        CHECK(!Storage::HexWindowCovers(0, 64, 0, 18, 100));
        CHECK(Storage::HexWindowCovers(0, 0, 0, 18, 0));
        CHECK(Storage::HexWindowCovers(4294967200u, 95, 4294967200u, 18, 4294967295u));
    }

    void TestHexText()
    {
        const u8 bytes[] = {0x00, 0x1F, 0xA0, 0xFF, 0x41, 0x7E, 0x7F, 0x20};

        CHECK(Ui::HexOffsetText(0).View() == "00000000");
        CHECK(Ui::HexOffsetText(0x1A2B3C4Du).View() == "1A2B3C4D");
        CHECK(Ui::HexGroupText(std::span<const u8>(bytes, 4)).View() == "00 1F A0 FF");
        CHECK(Ui::HexGroupText(std::span<const u8>(bytes, 2)).View() == "00 1F");
        CHECK(Ui::HexGroupText(std::span<const u8>(bytes, 0)).IsEmpty());
        CHECK(Ui::AsciiText(std::span<const u8>(bytes, 8)).View() == "....A~. ");
    }

    void TestRomVersion()
    {
        Storage::ConsoleInfo info;

        CHECK(Storage::ParseRomVersion("0250EC20100210\r\n", info));
        CHECK(info.Version.View() == "2.50");
        CHECK(info.Region == "Europe");
        CHECK(info.Kind == "Console");
        CHECK(info.Date.View() == "2010-02-10");
        CHECK(info.Raw.View() == "0250EC20100210");

        Storage::ConsoleInfo second;
        CHECK(Storage::ParseRomVersion("0100JT20000117", second));
        CHECK(second.Version.View() == "1.00");
        CHECK(second.Region == "Japan");
        CHECK(second.Kind == "Tool");

        Storage::ConsoleInfo kept;
        CHECK(!Storage::ParseRomVersion("0250EC2010021", kept));
        CHECK(!Storage::ParseRomVersion("02X0EC20100210", kept));
        CHECK(!Storage::ParseRomVersion("0250EC2010021X", kept));
        CHECK(!Storage::ParseRomVersion("", kept));
        CHECK(kept.Version.IsEmpty());

        Storage::ConsoleInfo unknown;
        CHECK(Storage::ParseRomVersion("0300ZZ20200101", unknown));
        CHECK(unknown.Region == "Unknown");
        CHECK(unknown.Kind == "Unknown");
    }

    void TestFolderRenameRules()
    {
        using namespace Storage;

        TreeStats stats;
        stats.Folders = 2;
        stats.Files = 3;
        stats.LongestName = 8;
        stats.LongestRelativePath = 20;
        stats.Depth = 2;

        CHECK(JudgePlacement(PlacementOf("mc0:/SAVE", "mc0:/", "mc0:/SAVE2", DeviceId::MEMORY_CARD_1, false), stats) ==
              Verdict::OK);
        CHECK(JudgePlacement(PlacementOf("mass:/Work", "mass:/", "mass:/Best", DeviceId::USB, true), stats) ==
              Verdict::EXISTS);
        CHECK(JudgePlacement(PlacementOf("mass:/Work", "mass:/", "mass:/Best", DeviceId::USB, false), stats) ==
              Verdict::OK);

        stats.LongestName = 32;
        CHECK(JudgePlacement(PlacementOf("mc0:/SAVE", "mc0:/", "mc0:/SAVE2", DeviceId::MEMORY_CARD_1, false), stats) ==
              Verdict::NAME_TOO_LONG);

        CHECK(JudgeName("BESLES-12345GAME", true, DeviceId::MEMORY_CARD_1, false) == Verdict::OK);
        CHECK(JudgeName("BESLES-12345GAME", true, DeviceId::MEMORY_CARD_1, true) == Verdict::EXISTS);
        CHECK(JudgeName("My Folder", true, DeviceId::MEMORY_CARD_1, false) == Verdict::OK);
        CHECK(JudgeName("My Folder.", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("BA*DATA", true, DeviceId::MEMORY_CARD_1, false) == Verdict::NAME_INVALID);
    }

    void TestNameRules()
    {
        using namespace Storage;

        CHECK(JudgeName("SAVE", true, DeviceId::MEMORY_CARD_1, false) == Verdict::OK);
        CHECK(JudgeName("My Game 1.elf", true, DeviceId::USB, false) == Verdict::OK);
        CHECK(JudgeName("", true, DeviceId::USB, false) == Verdict::NAME_EMPTY);
        CHECK(JudgeName("A", true, DeviceId::USB, true) == Verdict::EXISTS);
        CHECK(JudgeName("A:B", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A/B", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A\\B", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A*", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A?", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A\"B", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A<B>", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A|B", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A\tB", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("\xC3\xA9", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName(".", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("..", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A.", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName("A ", true, DeviceId::USB, false) == Verdict::NAME_INVALID);
        CHECK(JudgeName(" A", true, DeviceId::USB, false) == Verdict::NAME_INVALID);

        const std::string_view thirtyOne = "1234567890123456789012345678901";
        CHECK(JudgeName(thirtyOne, true, DeviceId::MEMORY_CARD_1, false) == Verdict::OK);
        CHECK(JudgeName("12345678901234567890123456789012", true, DeviceId::MEMORY_CARD_1, false) ==
              Verdict::NAME_TOO_LONG);
        CHECK(JudgeName("12345678901234567890123456789012", true, DeviceId::MEMORY_CARD_2, false) ==
              Verdict::NAME_TOO_LONG);
        CHECK(JudgeName("123456789012345678901234567890123", true, DeviceId::USB, false) == Verdict::OK);
        CHECK(JudgeName("A:B", true, DeviceId::USB, true) == Verdict::NAME_INVALID);
        CHECK(JudgeName("123456789012345678901234567890123", true, DeviceId::MEMORY_CARD_1, true) ==
              Verdict::NAME_TOO_LONG);

        CHECK(IsNameCharacterValid('a'));
        CHECK(IsNameCharacterValid(' '));
        CHECK(IsNameCharacterValid('~'));
        CHECK(!IsNameCharacterValid('|'));
        CHECK(!IsNameCharacterValid(127));
        CHECK(std::strcmp(DescribeVerdict(Verdict::NAME_INVALID), "unknown") != 0);
    }

    void TestEditBuffer()
    {
        Core::EditBuffer<16> buffer;
        buffer.Reset("ab", 4);
        CHECK(buffer.View() == "ab");
        CHECK(buffer.Cursor() == 2);

        CHECK(buffer.Insert("c", nullptr));
        CHECK(buffer.View() == "abc");

        buffer.MoveCursor(-2);
        CHECK(buffer.Cursor() == 1);
        CHECK(buffer.Insert("X", nullptr));
        CHECK(buffer.View() == "aXbc");
        CHECK(buffer.Cursor() == 2);

        CHECK(!buffer.Insert("Z", nullptr));
        CHECK(buffer.View() == "aXbc");

        buffer.Backspace();
        CHECK(buffer.View() == "abc");
        CHECK(buffer.Cursor() == 1);

        buffer.MoveCursor(-5);
        CHECK(buffer.Cursor() == 0);
        buffer.Backspace();
        CHECK(buffer.View() == "abc");
        buffer.MoveCursor(9);
        CHECK(buffer.Cursor() == 3);

        buffer.Reset("", 8);
        CHECK(!buffer.Insert("a:b", Storage::IsNameCharacterValid));
        CHECK(buffer.View() == "ab");

        buffer.Reset("0123456789", 100);
        CHECK(buffer.Limit() == 16);
        CHECK(buffer.Size() == 10);
        CHECK(!buffer.Insert("0123456789", nullptr));
        CHECK(buffer.Size() == 16);
    }

    void TestCrc()
    {
        const u8 text[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};

        CHECK(Core::FinishCrc32(Core::UpdateCrc32(Core::CRC32_START, text)) == 0xCBF43926u);
        CHECK(Core::FinishCrc32(Core::CRC32_START) == 0);

        const u32 split = Core::UpdateCrc32(Core::UpdateCrc32(Core::CRC32_START, {text, 4}), {text + 4, 5});
        CHECK(Core::FinishCrc32(split) == 0xCBF43926u);
    }

    Storage::ReplaceFlow RunTo(const Storage::ReplaceStage stage)
    {
        Storage::ReplaceFlow flow;
        while (flow.Stage != stage) Storage::FinishStage(flow, true);
        return flow;
    }

    void TestReplaceFlow()
    {
        using namespace Storage;

        ReplaceFlow flow;
        const ReplaceStage order[] = {ReplaceStage::COPY_TEMP,  ReplaceStage::VERIFY,      ReplaceStage::REMOVE_OLD,
                                      ReplaceStage::COPY_FINAL, ReplaceStage::VERIFY_FINAL, ReplaceStage::REMOVE_TEMP,
                                      ReplaceStage::ENDED};

        for (const ReplaceStage stage : order)
        {
            CHECK(flow.Stage == stage);
            FinishStage(flow, true);
        }

        CHECK(IsReplaceEnded(flow));
        CHECK(flow.Outcome == ReplaceOutcome::REPLACED);

        flow = RunTo(ReplaceStage::COPY_TEMP);
        FinishStage(flow, false);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::OLD_KEPT && !flow.IsOldRemoved);

        flow = RunTo(ReplaceStage::VERIFY);
        FinishStage(flow, false);
        CHECK(flow.Stage == ReplaceStage::DISCARD_TEMP && flow.Outcome == ReplaceOutcome::OLD_KEPT);
        FinishStage(flow, false);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::OLD_KEPT && !flow.IsOldRemoved);

        flow = RunTo(ReplaceStage::REMOVE_OLD);
        FinishStage(flow, false);
        CHECK(flow.Stage == ReplaceStage::DISCARD_TEMP && !flow.IsOldRemoved);
        FinishStage(flow, true);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::OLD_KEPT);

        flow = RunTo(ReplaceStage::COPY_FINAL);
        CHECK(flow.IsOldRemoved);
        FinishStage(flow, false);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::TEMP_KEPT);

        flow = RunTo(ReplaceStage::VERIFY_FINAL);
        FinishStage(flow, false);
        CHECK(flow.Stage == ReplaceStage::REMOVE_FINAL);
        FinishStage(flow, true);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::TEMP_KEPT);

        flow = RunTo(ReplaceStage::REMOVE_TEMP);
        FinishStage(flow, false);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::REPLACED);

        FinishStage(flow, true);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::REPLACED);
    }

    void TestReplaceAbort()
    {
        using namespace Storage;

        ReplaceFlow flow = RunTo(ReplaceStage::COPY_TEMP);
        AbortReplace(flow);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::OLD_KEPT);

        flow = RunTo(ReplaceStage::VERIFY);
        AbortReplace(flow);
        CHECK(flow.Stage == ReplaceStage::DISCARD_TEMP && flow.Outcome == ReplaceOutcome::OLD_KEPT);
        AbortReplace(flow);
        CHECK(flow.Stage == ReplaceStage::DISCARD_TEMP);

        flow = RunTo(ReplaceStage::REMOVE_OLD);
        AbortReplace(flow);
        CHECK(flow.Stage == ReplaceStage::DISCARD_TEMP);

        flow = RunTo(ReplaceStage::COPY_FINAL);
        AbortReplace(flow);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::TEMP_KEPT);

        flow = RunTo(ReplaceStage::VERIFY_FINAL);
        AbortReplace(flow);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::TEMP_KEPT);

        flow = RunTo(ReplaceStage::REMOVE_TEMP);
        AbortReplace(flow);
        CHECK(flow.Stage == ReplaceStage::DISCARD_TEMP && flow.Outcome == ReplaceOutcome::REPLACED);
        FinishStage(flow, true);
        CHECK(IsReplaceEnded(flow) && flow.Outcome == ReplaceOutcome::REPLACED);
    }

    void TestReplaceCritical()
    {
        using namespace Storage;

        CHECK(!IsReplaceCritical(RunTo(ReplaceStage::COPY_TEMP)));
        CHECK(!IsReplaceCritical(RunTo(ReplaceStage::VERIFY)));
        CHECK(IsReplaceCritical(RunTo(ReplaceStage::REMOVE_OLD)));
        CHECK(IsReplaceCritical(RunTo(ReplaceStage::COPY_FINAL)));
        CHECK(IsReplaceCritical(RunTo(ReplaceStage::VERIFY_FINAL)));
        CHECK(!IsReplaceCritical(RunTo(ReplaceStage::REMOVE_TEMP)));
        CHECK(!IsReplaceCritical(RunTo(ReplaceStage::ENDED)));
    }

    void TestTemporaryName()
    {
        using namespace Storage;

        CHECK(TemporaryName(0).View() == "~TMP0000");
        CHECK(TemporaryName(42).View() == "~TMP0042");
        CHECK(TemporaryName(10042).View() == "~TMP0042");
        CHECK(JudgeName(TemporaryName(9999).View(), true, DeviceId::MEMORY_CARD_1, false) == Verdict::OK);
        CHECK(JudgeName(TemporaryName(1).View(), true, DeviceId::USB, false) == Verdict::OK);
    }
}

namespace
{
    void TestConfirmQuestion()
    {
        using namespace Ui;

        Question pending = Question::DELETE_ITEMS;

        for (u32 frame = 0; frame < 60; frame++)
        {
            CHECK(TakeAcceptedQuestion(pending, ConfirmChoice::NONE) == Question::NONE);
        }

        CHECK(pending == Question::DELETE_ITEMS);
        CHECK(TakeAcceptedQuestion(pending, ConfirmChoice::ACCEPT) == Question::DELETE_ITEMS);
        CHECK(pending == Question::NONE);
        CHECK(TakeAcceptedQuestion(pending, ConfirmChoice::ACCEPT) == Question::NONE);

        pending = Question::REPLACE_ITEMS;
        CHECK(TakeAcceptedQuestion(pending, ConfirmChoice::NONE) == Question::NONE);
        CHECK(TakeAcceptedQuestion(pending, ConfirmChoice::ACCEPT) == Question::REPLACE_ITEMS);

        pending = Question::REPLACE_ITEMS;
        CHECK(TakeAcceptedQuestion(pending, ConfirmChoice::DECLINE) == Question::NONE);
        CHECK(pending == Question::NONE);
    }

    void TestKeyGrid()
    {
        using namespace Ui;

        CHECK(KeyAt(KeyPage::LOWER, 1, 0) == 'q');
        CHECK(KeyAt(KeyPage::SYMBOLS, 3, 0) == ' ');

        KeyFocus focus = SettleKeyFocus(KeyPage::SYMBOLS, {3, 4});
        CHECK(focus.Row == FUNCTION_ROW);

        focus = SettleKeyFocus(KeyPage::SYMBOLS, {2, 7});
        CHECK(focus.Row == 2 && focus.Column == 2);

        focus = MoveKeyFocus(KeyPage::SYMBOLS, {1, 8}, 1, 0);
        CHECK(focus.Row == 2 && focus.Column == 2);

        focus = MoveKeyFocus(KeyPage::SYMBOLS, {2, 2}, 1, 0);
        CHECK(focus.Row == FUNCTION_ROW);

        focus = MoveKeyFocus(KeyPage::SYMBOLS, {FUNCTION_ROW, 3}, -1, 0);
        CHECK(focus.Row == 2 && KeyAt(KeyPage::SYMBOLS, focus.Row, focus.Column) != ' ');

        focus = MoveKeyFocus(KeyPage::SYMBOLS, {2, 2}, 0, 1);
        CHECK(focus.Row == 2 && focus.Column == 0);

        focus = MoveKeyFocus(KeyPage::SYMBOLS, {2, 0}, 0, -1);
        CHECK(focus.Row == 2 && focus.Column == 2);

        for (i32 row = 0; row <= FUNCTION_ROW; row++)
        {
            for (i32 column = 0; column < ColumnsOfRow(row); column++)
            {
                for (i32 stepRow = -1; stepRow <= 1; stepRow++)
                {
                    for (i32 stepColumn = -1; stepColumn <= 1; stepColumn++)
                    {
                        const KeyFocus start = SettleKeyFocus(KeyPage::SYMBOLS, {row, column});
                        const KeyFocus moved = MoveKeyFocus(KeyPage::SYMBOLS, start, stepRow, stepColumn);
                        const bool isKey = moved.Row == FUNCTION_ROW || KeyAt(KeyPage::SYMBOLS, moved.Row, moved.Column) != ' ';

                        CHECK(isKey);
                    }
                }
            }
        }
    }

    void TestDeadline()
    {
        using namespace Platform;

        CHECK(!HasElapsed(0, 0, 1));
        CHECK(!HasElapsed(100, 100 + 5 * TICKS_PER_MILLISECOND - 1, 5));
        CHECK(HasElapsed(100, 100 + 5 * TICKS_PER_MILLISECOND, 5));
        CHECK(HasElapsed(0xFFFFFFF0u, 0xFFFFFFF0u + 6 * TICKS_PER_MILLISECOND, 5));
        CHECK(!HasElapsed(0xFFFFFFF0u, 0xFFFFFFF0u + 4 * TICKS_PER_MILLISECOND, 5));
    }
    void TestAppsFilter()
    {
        constexpr u32 ALL_READY = 0b111;
        constexpr u32 ONLY_USB = 0b100;
        constexpr u32 CARD_1_AND_USB = 0b101;

        CHECK(Ui::IsShownByFilter(Ui::FILTER_ALL, Storage::DeviceId::USB));
        CHECK(Ui::IsShownByFilter(2, Storage::DeviceId::USB));
        CHECK(!Ui::IsShownByFilter(0, Storage::DeviceId::USB));

        CHECK(Ui::ValidFilter(Ui::FILTER_ALL, 0) == Ui::FILTER_ALL);
        CHECK(Ui::ValidFilter(2, ALL_READY) == 2);
        CHECK(Ui::ValidFilter(1, ONLY_USB) == Ui::FILTER_ALL);
        CHECK(Ui::ValidFilter(7, ALL_READY) == Ui::FILTER_ALL);

        CHECK(Ui::StepFilter(Ui::FILTER_ALL, 1, ALL_READY) == 0);
        CHECK(Ui::StepFilter(2, 1, ALL_READY) == Ui::FILTER_ALL);
        CHECK(Ui::StepFilter(Ui::FILTER_ALL, -1, ALL_READY) == 2);
        CHECK(Ui::StepFilter(Ui::FILTER_ALL, 1, CARD_1_AND_USB) == 0);
        CHECK(Ui::StepFilter(0, 1, CARD_1_AND_USB) == 2);
        CHECK(Ui::StepFilter(2, -1, CARD_1_AND_USB) == 0);
        CHECK(Ui::StepFilter(Ui::FILTER_ALL, 1, 0) == Ui::FILTER_ALL);
        CHECK(Ui::StepFilter(1, 1, ONLY_USB) == 2);

        constexpr u32 USB_AND_HOST = 0b1100;
        constexpr i32 HOST = static_cast<i32>(Storage::DeviceId::HOST);

        CHECK(Ui::IsShownByFilter(HOST, Storage::DeviceId::HOST));
        CHECK(!Ui::IsShownByFilter(HOST, Storage::DeviceId::USB));
        CHECK(Ui::ValidFilter(HOST, USB_AND_HOST) == HOST);
        CHECK(Ui::ValidFilter(HOST, ONLY_USB) == Ui::FILTER_ALL);
        CHECK(Ui::StepFilter(2, 1, USB_AND_HOST) == HOST);
        CHECK(Ui::StepFilter(HOST, 1, USB_AND_HOST) == Ui::FILTER_ALL);
        CHECK(Ui::StepFilter(Ui::FILTER_ALL, -1, USB_AND_HOST) == HOST);

        const u16 before[] = {0, 1, 2, 3, 300};
        const u16 after[] = {1, 3, 300};

        CHECK(Ui::FocusAfterFilter(before, 3, after) == 1);
        CHECK(Ui::FocusAfterFilter(before, 1, after) == 0);
        CHECK(Ui::FocusAfterFilter(before, 2, after) == 0);
        CHECK(Ui::FocusAfterFilter(before, 9, after) == 0);
        CHECK(Ui::FocusAfterFilter(before, 4, after) == 2);
        CHECK(Ui::FocusAfterFilter({}, 0, after) == 0);
    }
    void TestConfirmBody()
    {
        Storage::ItemList items;
        Storage::ResetItems(items, "mass:/APPS");

        Storage::AddItem(items, "icon.sys");
        CHECK(Ui::DeleteBody(items, "USB drive").View() == "icon.sys will be removed from USB drive. This cannot be undone.");

        Storage::AddItem(items, "list.icn");
        CHECK(Ui::DeleteBody(items, "Host").View() == "icon.sys and list.icn will be removed from Host. This cannot be undone.");

        Storage::AddItem(items, "copy.icn");
        CHECK(Ui::DeleteBody(items, "USB drive").View() ==
              "icon.sys, list.icn and copy.icn will be removed from USB drive. This cannot be undone.");

        Storage::AddItem(items, "a");
        Storage::AddItem(items, "b");
        CHECK(Ui::DeleteBody(items, "Host").View() ==
              "icon.sys, list.icn, copy.icn and 2 more will be removed from Host. This cannot be undone.");
        CHECK(Ui::ReplaceBody(items, "Host").View() ==
              "icon.sys, list.icn, copy.icn and 2 more will replace the items with the same names on Host.");

        Storage::ResetItems(items, "mass:/");
        Storage::AddItem(items, "x");
        CHECK(Ui::ReplaceBody(items, "Host").View() == "x will replace the item with the same name on Host.");
    }
    void TestSkipText()
    {
        CHECK(std::strcmp(Storage::ShortVerdict(Storage::Verdict::EXISTS), "Name exists") == 0);
        CHECK(std::strcmp(Storage::ShortVerdict(Storage::Verdict::TOO_WIDE), "Too many folders") == 0);
        CHECK(Storage::DescribeSkips(0, Storage::Verdict::EXISTS).IsEmpty());
        CHECK(Storage::DescribeSkips(2, Storage::Verdict::EXISTS).View() == "2 skipped, Name exists");
    }
    void TestHelpRows()
    {
        Ui::HelpRow rows[Ui::MAX_HELP_ROWS];

        const usize home = Ui::HelpRowsOf(Ui::HelpPage::HOME, rows);
        CHECK(home == 7);
        CHECK(rows[0].Keys == "Left / Right");
        CHECK(rows[home - 1].Keys == "SELECT");

        const usize other = Ui::HelpRowsOf(Ui::HelpPage::OTHER, rows);
        CHECK(other == 3);
        CHECK(rows[0].Keys == "L1 / R1");

        CHECK(Ui::HelpRowsOf(Ui::HelpPage::APPS, rows) == 6);
        CHECK(Ui::HelpRowsOf(Ui::HelpPage::FILES, rows) == 9);
        CHECK(Ui::HelpRowsOf(Ui::HelpPage::SETTINGS, rows) == 8);
    }
    void TestMissingText()
    {
        CHECK(Ui::MissingText("mc0:/APPS/PS2Link.ELF").View() == "PS2Link is missing from Memory card 1");
        CHECK(Ui::MissingText("host:/titled/BOOT.ELF").View() == "titled is missing from Host");
        CHECK(Ui::MissingText("host:/a/two.elf").View() == "two is missing from Host");
    }
    void TestMissingFileError()
    {
        CHECK(Storage::IsMissingFileError("mc0:/APPS/icon.sys", 4));
        CHECK(Storage::IsMissingFileError("mc1:/a", 2));
        CHECK(!Storage::IsMissingFileError("mc0:/a", 5));
        CHECK(Storage::IsMissingFileError("host:/input.script", 5));
        CHECK(Storage::IsMissingFileError("host:/launcher.cfg", 19));
        CHECK(!Storage::IsMissingFileError("mc0:/a", 19));
        CHECK(!Storage::IsMissingFileError("mass:/a", 19));
        CHECK(Storage::IsNoDeviceError("host:/launcher.cfg", 19));
        CHECK(!Storage::IsNoDeviceError("host:/launcher.cfg", 5));
        CHECK(!Storage::IsNoDeviceError("mc0:/launcher.cfg", 19));
        CHECK(!Storage::IsMissingFileError("host:/input.script", 4));
        CHECK(Storage::IsMissingFileError("mass:/a", 4));
        CHECK(!Storage::IsMissingFileError("mass:/a", 5));
    }

    void TestPendingValue()
    {
        using Gs::VideoModeId;

        Ui::PendingValue<VideoModeId> pending;
        VideoModeId active = VideoModeId::SD_480I;
        VideoModeId taken = VideoModeId::SD_480I;

        CHECK(!pending.IsPending);
        CHECK(Ui::ShownValue(pending, active) == VideoModeId::SD_480I);
        CHECK(!Ui::TakePending(pending, active, taken));

        Ui::ShowPending(pending, VideoModeId::HD_720P, active);
        CHECK(pending.IsPending);
        CHECK(Ui::ShownValue(pending, active) == VideoModeId::HD_720P);

        Ui::ShowPending(pending, VideoModeId::HD_1080I, active);
        CHECK(Ui::ShownValue(pending, active) == VideoModeId::HD_1080I);

        Ui::ShowPending(pending, VideoModeId::SD_480I, active);
        CHECK(!pending.IsPending);
        CHECK(!Ui::TakePending(pending, active, taken));

        Ui::ShowPending(pending, VideoModeId::ED_480P, active);
        Ui::DiscardPending(pending);
        CHECK(!pending.IsPending);
        CHECK(Ui::ShownValue(pending, active) == VideoModeId::SD_480I);
        CHECK(!Ui::TakePending(pending, active, taken));

        Ui::ShowPending(pending, VideoModeId::ED_480P, active);
        CHECK(Ui::TakePending(pending, active, taken) && taken == VideoModeId::ED_480P);
        CHECK(!pending.IsPending);
        CHECK(!Ui::TakePending(pending, active, taken));

        Ui::ShowPending(pending, VideoModeId::HD_720P, active);
        active = VideoModeId::HD_720P;
        CHECK(!Ui::TakePending(pending, active, taken));
        CHECK(!pending.IsPending);
    }
}

int main()
{
    TestPercent();
    TestRoom();
    TestClose();
    TestStripFit();
    TestResetPlan();
    TestSort();
    TestBlockRead();
    TestPaths();
    TestVerdicts();
    TestSourceRules();
    TestCopyComplete();
    TestSettingsMerge();
    TestItemList();
    TestClipboard();
    TestMarks();
    TestSortMode();
    TestEntryOrder();
    TestSortCarry();
    TestSortCarryTwoSteps();
    TestCleanupBound();
    TestFileResume();
    TestFolderResume();
    TestMemoryCardPath();
    TestHostPath();
    TestDeviceTable();
    TestTooWide();
    TestCopyPlanMatch();
    TestHexWindow();
    TestHexText();
    TestRomVersion();
    TestNameRules();
    TestFolderRenameRules();
    TestEditBuffer();
    TestCrc();
    TestReplaceFlow();
    TestReplaceAbort();
    TestReplaceCritical();
    TestConfirmQuestion();
    TestKeyGrid();
    TestDeadline();
    TestTemporaryName();
    TestAppsFilter();
    TestConfirmBody();
    TestSkipText();
    TestHelpRows();
    TestMissingText();
    TestMissingFileError();
    TestPendingValue();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
