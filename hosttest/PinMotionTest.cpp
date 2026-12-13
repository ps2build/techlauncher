#include "Core/MoveItem.h"
#include "Ui/PinMotion.h"

#include <cstdio>
#include <span>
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

    constexpr usize SLOTS = 6;

    // Slot `i` has identity 10 + i and turn (i + 1) / 10.
    void FillSlots(Ui::PinMotion (&slots)[SLOTS])
    {
        for (usize i = 0; i < SLOTS; i++)
        {
            slots[i].Identity = 10 + static_cast<u32>(i);
            slots[i].Turn.Turns = static_cast<float>(i + 1) / 10.0f;
        }
    }

    std::vector<u32> IdentitiesOf(const Ui::PinMotion (&slots)[SLOTS])
    {
        std::vector<u32> identities;

        for (const Ui::PinMotion& slot : slots) identities.push_back(slot.Identity);

        return identities;
    }

    // The cubes stay in their slots when a pin moves, so the pin list moves and the slots take the new identities.
    std::vector<u32> DropMove(Ui::PinMotion (&slots)[SLOTS], const usize from, const usize to)
    {
        std::vector<u32> list = IdentitiesOf(slots);

        Core::MoveItem(std::span<u32>(list), from, to);
        Ui::StampIdentities(slots, list);

        return list;
    }

    float TurnOfIdentity(const Ui::PinMotion (&slots)[SLOTS], const u32 identity)
    {
        for (const Ui::PinMotion& slot : slots)
        {
            if (slot.Identity == identity) return slot.Turn.Turns;
        }

        return -1.0f;
    }

    void TestTurnsFollowPinIdentity()
    {
        Ui::PinMotion before[3];
        before[0].Identity = 11;
        before[0].Turn.Turns = 0.25f;
        before[1].Identity = 22;
        before[1].Turn.Turns = 0.5f;
        before[2].Identity = 33;
        before[2].Turn.Turns = 0.75f;

        Ui::PinMotion after[3];
        after[0].Identity = 33;
        after[1].Identity = 44;
        after[2].Identity = 11;

        Ui::CarryTurns(after, before);

        CHECK(after[0].Turn.Turns == 0.75f);
        CHECK(after[1].Turn.Turns == 0.0f);
        CHECK(after[2].Turn.Turns == 0.25f);
    }

    void TestReorderThenRemoveKeepsTurns()
    {
        Ui::PinMotion slots[SLOTS];
        FillSlots(slots);

        std::vector<u32> list = DropMove(slots, 3, 5);
        std::vector<float> turnOf;
        for (const u32 identity : list) turnOf.push_back(TurnOfIdentity(slots, identity));

        list.erase(list.begin() + 5);
        turnOf.erase(turnOf.begin() + 5);

        Ui::PinMotion next[SLOTS - 1];
        for (usize i = 0; i < list.size(); i++) next[i].Identity = list[i];

        Ui::CarryTurns(next, std::span<const Ui::PinMotion>(slots, SLOTS));

        for (usize i = 0; i < list.size(); i++) CHECK(next[i].Turn.Turns == turnOf[i]);
    }

    void TestReorderThenAddKeepsTurns()
    {
        Ui::PinMotion slots[SLOTS];
        FillSlots(slots);

        const std::vector<u32> list = DropMove(slots, 1, 4);

        Ui::PinMotion next[SLOTS + 1];
        for (usize i = 0; i < list.size(); i++) next[i].Identity = list[i];
        next[SLOTS].Identity = 99;

        Ui::CarryTurns(next, std::span<const Ui::PinMotion>(slots, SLOTS));

        for (usize i = 0; i < list.size(); i++) CHECK(next[i].Turn.Turns == slots[i].Turn.Turns);
        CHECK(next[SLOTS].Turn.Turns == 0.0f);
    }

    void TestStampStopsAtShorterSide()
    {
        Ui::PinMotion slots[2];
        const u32 identities[3] = {5, 6, 7};

        Ui::StampIdentities(slots, identities);

        CHECK(slots[0].Identity == 5);
        CHECK(slots[1].Identity == 6);
    }
}

int main()
{
    TestTurnsFollowPinIdentity();
    TestReorderThenRemoveKeepsTurns();
    TestReorderThenAddKeepsTurns();
    TestStampStopsAtShorterSide();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
