#include "Storage/Pins.h"

#include <cstdio>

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

    Storage::Pin PinOf(const char* const file)
    {
        Storage::Pin pin;
        pin.File.Assign(file);
        return pin;
    }

    void Fill(const std::initializer_list<const char*> files)
    {
        Storage::Pin pins[Storage::MAX_PINS];
        usize count = 0;

        for (const char* const file : files) pins[count++] = PinOf(file);

        Storage::ReplacePins({pins, count});
    }

    void TestRemoveInside()
    {
        Fill({"mass:/APPS/Test/test.elf", "mass:/APPS/Other/a.elf", "mc0:/APPS/Test/b.elf", "mass:/APPS/Test2/c.elf"});
        const u32 before = Storage::PinVersion();

        CHECK(Storage::RemovePinsInside("mass:/APPS/Test") == 1);
        CHECK(Storage::PinCount() == 3);
        CHECK(!Storage::IsPinned("mass:/APPS/Test/test.elf"));
        CHECK(Storage::IsPinned("mass:/APPS/Test2/c.elf"));
        CHECK(Storage::IsPinned("mc0:/APPS/Test/b.elf"));
        CHECK(Storage::PinVersion() != before);
        CHECK(Storage::PinAt(0).File.View() == "mass:/APPS/Other/a.elf");
        CHECK(Storage::PinAt(1).File.View() == "mc0:/APPS/Test/b.elf");
        CHECK(Storage::PinAt(2).File.View() == "mass:/APPS/Test2/c.elf");
    }

    void TestRemoveKeepsVersion()
    {
        Fill({"mass:/APPS/Other/a.elf"});
        const u32 before = Storage::PinVersion();

        CHECK(Storage::RemovePinsInside("mass:/APPS/Test") == 0);
        CHECK(Storage::PinVersion() == before);
        CHECK(Storage::PinCount() == 1);
    }

    void TestRemoveLetterCaseAndDepth()
    {
        Fill({"mass:/apps/TEST/Deep/Deeper/x.elf", "mass:/APPS/Test/y.elf", "mass:/APPS/Tes/z.elf"});

        CHECK(Storage::RemovePinsInside("mass:/APPS/Test/") == 2);
        CHECK(Storage::PinCount() == 1);
        CHECK(Storage::IsPinned("mass:/APPS/Tes/z.elf"));
    }

    void TestRemoveAll()
    {
        Fill({"mc0:/A/a.elf", "mc0:/A/b.elf"});

        CHECK(Storage::RemovePinsInside("mc0:/A") == 2);
        CHECK(Storage::PinCount() == 0);
    }
}

int main()
{
    TestRemoveInside();
    TestRemoveKeepsVersion();
    TestRemoveLetterCaseAndDepth();
    TestRemoveAll();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
