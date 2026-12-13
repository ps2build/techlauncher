#include "Core/MoveItem.h"
#include "Platform/PadMapping.h"
#include "Storage/RomRegion.h"
#include "Ui/ButtonMap.h"
#include "Ui/PinReorder.h"

#include <array>
#include <cstdio>

namespace
{
    int failures = 0;

    void Check(const bool condition, const char* const what, const int line)
    {
        if (condition) return;

        std::printf("FAIL line %d: %s\n", line, what);
        failures++;
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    using Platform::Button;

    constexpr u16 Bit(const Button button)
    {
        return static_cast<u16>(button);
    }

    void GateTests()
    {
        const u16 triangle = Bit(Button::TRIANGLE);
        const u16 cross = Bit(Button::CROSS);

        Platform::ReleaseGate gate;
        for (u32 frame = 0; frame < Platform::GATE_FRAMES + 20; frame++)
        {
            CHECK(Platform::AdvanceGate(gate, triangle) == 0);
        }

        CHECK(Platform::AdvanceGate(gate, 0) == 0);
        CHECK(Platform::AdvanceGate(gate, triangle) == triangle);

        Platform::ReleaseGate late;
        CHECK(Platform::AdvanceGate(late, 0) == 0);
        CHECK(Platform::AdvanceGate(late, triangle) == 0);
        CHECK(Platform::AdvanceGate(late, triangle | cross) == 0);

        for (u32 frame = 0; frame < Platform::GATE_FRAMES; frame++)
        {
            (void)Platform::AdvanceGate(late, cross);
        }

        CHECK(Platform::AdvanceGate(late, triangle) == triangle);
        CHECK(Platform::AdvanceGate(late, triangle | cross) == (triangle | cross));

        Platform::ReleaseGate clear;
        for (u32 frame = 0; frame < Platform::GATE_FRAMES; frame++)
        {
            CHECK(Platform::AdvanceGate(clear, 0) == 0);
        }

        CHECK(Platform::AdvanceGate(clear, cross) == cross);
        CHECK(Platform::AdvanceGate(clear, cross | triangle) == (cross | triangle));
    }

    void StickTests()
    {
        const Platform::StickAxes centre;
        CHECK(Platform::StickDirections(centre, 0) == 0);

        CHECK(Platform::StickDirections({128, 0}, 0) == Bit(Button::UP));
        CHECK(Platform::StickDirections({128, 255}, 0) == Bit(Button::DOWN));
        CHECK(Platform::StickDirections({0, 128}, 0) == Bit(Button::LEFT));
        CHECK(Platform::StickDirections({255, 128}, 0) == Bit(Button::RIGHT));

        CHECK(Platform::StickDirections({128, 128 - 63}, 0) == 0);
        CHECK(Platform::StickDirections({128, 128 - 64}, 0) == Bit(Button::UP));

        const u16 up = Bit(Button::UP);
        CHECK(Platform::StickDirections({128, 128 - 41}, up) == up);
        CHECK(Platform::StickDirections({128, 128 - 40}, up) == up);
        CHECK(Platform::StickDirections({128, 128 - 39}, up) == 0);
        CHECK(Platform::StickDirections({128, 128 - 50}, 0) == 0);

        CHECK(Platform::StickDirections({128 + 100, 128 - 70}, 0) == Bit(Button::RIGHT));
        CHECK(Platform::StickDirections({128 + 70, 128 - 100}, 0) == Bit(Button::UP));
        CHECK(Platform::StickDirections({128 + 90, 128 - 90}, 0) == Bit(Button::UP));
        CHECK(Platform::StickDirections({128 + 90, 128 + 20}, 0) == Bit(Button::RIGHT));
    }

    void RepeatTests()
    {
        Platform::RepeatTimer dpad;
        const u16 down = Bit(Button::DOWN);

        CHECK(Platform::AdvanceRepeat(dpad, down, Platform::REPEAT_DELAY, Platform::REPEAT_INTERVAL) == 0);

        u32 firstRepeat = 0;
        u32 secondRepeat = 0;
        for (u32 frame = 1; frame < 60 && secondRepeat == 0; frame++)
        {
            const u16 repeated = Platform::AdvanceRepeat(dpad, down, Platform::REPEAT_DELAY, Platform::REPEAT_INTERVAL);
            if (repeated == 0) continue;

            (firstRepeat == 0 ? firstRepeat : secondRepeat) = frame;
        }

        CHECK(firstRepeat == Platform::REPEAT_DELAY);
        CHECK(secondRepeat == Platform::REPEAT_DELAY + Platform::REPEAT_INTERVAL);

        CHECK(Platform::AdvanceRepeat(dpad, 0, Platform::REPEAT_DELAY, Platform::REPEAT_INTERVAL) == 0);

        Platform::RepeatTimer scroll;
        const u16 first = Platform::AdvanceScroll(scroll, down);
        CHECK(first == down);

        u32 repeats = 0;
        for (u32 frame = 1; frame <= 20; frame++)
        {
            if (Platform::AdvanceScroll(scroll, down) != 0) repeats++;
        }

        CHECK(repeats > 20 / Platform::REPEAT_INTERVAL);
        CHECK(Platform::SCROLL_INTERVAL < Platform::REPEAT_INTERVAL);
        CHECK(Platform::SCROLL_DELAY < Platform::REPEAT_DELAY);
    }

    void ConfirmTests()
    {
        const u16 cross = Bit(Button::CROSS);
        const u16 circle = Bit(Button::CIRCLE);
        const u16 square = Bit(Button::SQUARE);

        CHECK(Platform::SwapConfirmButtons(cross) == circle);
        CHECK(Platform::SwapConfirmButtons(circle) == cross);
        CHECK(Platform::SwapConfirmButtons(cross | circle) == (cross | circle));
        CHECK(Platform::SwapConfirmButtons(square | cross) == (square | circle));
        CHECK(Platform::SwapConfirmButtons(0) == 0);

        using Storage::ConfirmMode;
        using Storage::RomRegion;

        CHECK(Ui::ConfirmButtonOf(RomRegion::OTHER, ConfirmMode::REGION) == Button::CROSS);
        CHECK(Ui::ConfirmButtonOf(RomRegion::UNKNOWN, ConfirmMode::REGION) == Button::CROSS);
        CHECK(Ui::ConfirmButtonOf(RomRegion::EUROPE, ConfirmMode::REGION) == Button::CROSS);
        CHECK(Ui::ConfirmButtonOf(RomRegion::JAPAN, ConfirmMode::REGION) == Button::CIRCLE);
        CHECK(Ui::ConfirmButtonOf(RomRegion::OTHER, ConfirmMode::SWAPPED) == Button::CIRCLE);
        CHECK(Ui::ConfirmButtonOf(RomRegion::JAPAN, ConfirmMode::SWAPPED) == Button::CROSS);

        CHECK(Ui::HintSymbolOf("X", Button::CROSS) == "X");
        CHECK(Ui::HintSymbolOf("X", Button::CIRCLE) == "O");
        CHECK(Ui::HintSymbolOf("O", Button::CIRCLE) == "X");
        CHECK(Ui::HintSymbolOf("T", Button::CIRCLE) == "T");
        CHECK(Ui::HintSymbolOf("S", Button::CIRCLE) == "S");
        CHECK(Ui::ButtonNameOf("Cross", Button::CIRCLE) == "Circle");
        CHECK(Ui::ButtonNameOf("Circle", Button::CIRCLE) == "Cross");
        CHECK(Ui::ButtonNameOf("Cross", Button::CROSS) == "Cross");
        CHECK(Ui::ButtonNameOf("START", Button::CIRCLE) == "START");
    }

    void RegionTests()
    {
        using Storage::ParseRomRegion;
        using Storage::RomRegion;

        CHECK(ParseRomRegion("0250JC20010704") == RomRegion::JAPAN);
        CHECK(ParseRomRegion("0250EC20010704") == RomRegion::EUROPE);
        CHECK(ParseRomRegion("0100AC20000117\n") == RomRegion::OTHER);
        CHECK(ParseRomRegion("0220HC20030208") == RomRegion::OTHER);
        CHECK(ParseRomRegion("") == RomRegion::UNKNOWN);
        CHECK(ParseRomRegion("0250") == RomRegion::UNKNOWN);
        CHECK(ParseRomRegion("02501C20010704") == RomRegion::UNKNOWN);
    }

    void ReorderTests()
    {
        Ui::PinReorder reorder;

        CHECK(Ui::ShownIndex(reorder, 2) == 2);
        CHECK(!Ui::IsMoved(reorder));

        Ui::MoveHeld(reorder, 3, 5);
        CHECK(!reorder.IsHeld && reorder.Target == 0);

        Ui::PickUp(reorder, 1);
        CHECK(reorder.IsHeld && !Ui::IsMoved(reorder));

        Ui::MoveHeld(reorder, 3, 5);
        CHECK(Ui::IsMoved(reorder));

        const std::array<i32, 5> right = {0, 2, 3, 1, 4};
        for (i32 slot = 0; slot < 5; slot++)
        {
            CHECK(Ui::ShownIndex(reorder, slot) == right[static_cast<usize>(slot)]);
        }

        Ui::MoveHeld(reorder, 0, 5);
        const std::array<i32, 5> left = {1, 0, 2, 3, 4};
        for (i32 slot = 0; slot < 5; slot++)
        {
            CHECK(Ui::ShownIndex(reorder, slot) == left[static_cast<usize>(slot)]);
        }

        Ui::MoveHeld(reorder, 9, 5);
        CHECK(reorder.Target == 4);
        Ui::MoveHeld(reorder, -3, 5);
        CHECK(reorder.Target == 0);

        Ui::Release(reorder);
        CHECK(!reorder.IsHeld && Ui::ShownIndex(reorder, 1) == 1);
    }

    // The shown order must equal the list after `MoveItem` for every pair of places.
    void MoveItemTests()
    {
        for (i32 from = 0; from < 5; from++)
        {
            for (i32 to = 0; to < 5; to++)
            {
                std::array<i32, 5> items = {0, 1, 2, 3, 4};
                Core::MoveItem(std::span<i32>(items), static_cast<usize>(from), static_cast<usize>(to));

                Ui::PinReorder reorder;
                Ui::PickUp(reorder, from);
                Ui::MoveHeld(reorder, to, 5);

                for (i32 slot = 0; slot < 5; slot++)
                {
                    CHECK(items[static_cast<usize>(slot)] == Ui::ShownIndex(reorder, slot));
                }
            }
        }

        std::array<i32, 1> single = {7};
        Core::MoveItem(std::span<i32>(single), 0, 0);
        CHECK(single[0] == 7);
    }
}

int main()
{
    GateTests();
    StickTests();
    RepeatTests();
    ConfirmTests();
    RegionTests();
    ReorderTests();
    MoveItemTests();

    if (failures != 0)
    {
        std::printf("%d checks failed\n", failures);
        return 1;
    }

    std::printf("All input checks passed\n");
    return 0;
}
