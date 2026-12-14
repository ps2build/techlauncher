#include "Ui/PinCarousel.h"

#include "Core/Hash.h"
#include "Gs/Display.h"
#include "Motion/Loop.h"
#include "Motion/Tween.h"
#include "Ui/AppColour.h"
#include "Ui/AppIcon.h"
#include "Ui/CubeDraw.h"
#include "Ui/Layout.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

namespace Ui
{
    namespace
    {
        // The offset of a pin from the focus is at most 3 steps. Farther pins have the values of the third step.
        constexpr i32 MAX_STEP = 3;
        constexpr float OFFSETS[] = {0.0f, 205.0f, 350.0f, 440.0f};
        constexpr float SCALES[] = {1.15f, 0.62f, 0.42f, 0.3f};
        constexpr float FADES[] = {1.0f, 0.9f, 0.55f, 0.0f};

        constexpr float CENTRE_X = static_cast<float>(Layout::SAFE_LEFT + Layout::SAFE_RIGHT) / 2.0f;
        constexpr float BOX = 110.0f;

        // The floor of the scene starts at this line. The scale of a pin is about a point on the line.
        constexpr float FLOOR_EDGE_Y = static_cast<float>(Layout::CONTENT_TOP + 150);
        constexpr float SCALE_ORIGIN_Y = FLOOR_EDGE_Y;

        // The cube stands on the floor. The far corner of its base is at least 38 pixels below its centre in every
        // turn, so the whole base is above the edge of the floor.
        constexpr float BASE_FAR_CORNER = 38.0f;
        constexpr float CUBE_CENTRE_Y = FLOOR_EDGE_Y - BASE_FAR_CORNER;

        // The height of a pin above the floor: the pin that has the focus, the pins next to it, and the other pins.
        constexpr float LIFTS[] = {6.0f, 0.0f, 0.0f, 0.0f};

        // The extra height of the held pin.
        constexpr float HELD_LIFT = 26.0f;

        // The reflection shows on the floor only, down to this distance below the edge of the floor.
        constexpr float REFLECTION_LENGTH = 190.0f;

        // A pin below this opacity is not visible.
        constexpr float MIN_OPACITY = 1.0f / 256.0f;

        struct Targets
        {
            Motion::Values<2> Place;
            Motion::Values<1> Opacity;
            Motion::Values<1> Shown;
        };

        i32 StepOf(const usize index, const i32 focus)
        {
            return std::min(std::abs(static_cast<i32>(index) - focus), MAX_STEP);
        }

        Targets TargetsOf(const usize index, const i32 focus)
        {
            const i32 step = StepOf(index, focus);
            const bool isLeft = static_cast<i32>(index) < focus;
            const float offset = isLeft ? -OFFSETS[step] : OFFSETS[step];

            return {{offset, SCALES[step]}, {FADES[step]}, {step == 0 ? 1.0f : 0.0f}};
        }

        u32 IdentityOf(const usize pinIndex)
        {
            return Core::HashFnv1aLowerCase(HomeEntryAt(pinIndex).File.View());
        }

        Gs::FinePoint FineOf(const float x, const float y)
        {
            const float fine = static_cast<float>(Gs::SUBPIXELS);

            return {static_cast<i32>(std::lround(x * fine)), static_cast<i32>(std::lround(y * fine))};
        }

        // The y position on the screen of a point that is `y` in the column, before the scale.
        float ScaledY(const float y, const float scale)
        {
            return SCALE_ORIGIN_Y + scale * (y - SCALE_ORIGIN_Y);
        }

        // A pin between two places has a height between the heights of those places. The scale tells where it is.
        float LiftOf(const float scale)
        {
            for (usize step = 1; step < std::size(SCALES); step++)
            {
                if (scale < SCALES[step]) continue;

                const float part = std::min((scale - SCALES[step]) / (SCALES[step - 1] - SCALES[step]), 1.0f);
                return LIFTS[step] + (LIFTS[step - 1] - LIFTS[step]) * part;
            }

            return LIFTS[std::size(LIFTS) - 1];
        }

        void DrawPin(Gs::DrawList& list, const PinMotion& motion, const Storage::Pin& pin, const float held,
                     const bool isFocused)
        {
            const Motion::Values<2> place = Motion::ValueOf(motion.Place);
            const float opacity = Motion::ValueOf(motion.Opacity)[0];
            if (opacity < MIN_OPACITY) return;

            const float x = CENTRE_X + place[0];
            const float scale = place[1];
            const float turns = motion.Turn.Turns;
            const Gs::Color colour = AppColourOf(pin.File);

            const float shown = Motion::ValueOf(motion.Shown)[0];
            const float lift = LiftOf(scale) + HELD_LIFT * held * shown;
            const Gs::FinePoint centre = FineOf(x, ScaledY(CUBE_CENTRE_Y - lift, scale));
            const CubePose cube = {centre, turns, scale};

            const float reach = BOX * scale;
            const ReflectionArea area = {x - reach, FLOOR_EDGE_Y, x + reach, FLOOR_EDGE_Y + REFLECTION_LENGTH * scale};
            const CubePose reflection = {centre, turns, scale, true, lift};

            if (IsDiscEntry(pin))
            {
                DrawDiscReflection(list, HERO_CUBE, reflection, opacity, area);
                DrawDisc(list, HERO_CUBE, cube, opacity);
                return;
            }

            if (DrawAppIcon(list, pin.File, HERO_CUBE, cube, opacity, isFocused, {FLOOR_EDGE_Y, area})) return;

            DrawCubeReflection(list, HERO_CUBE, reflection, colour, opacity, area);
            DrawGlassCube(list, HERO_CUBE, cube, colour, opacity);
        }

        // The pins one step beyond the visible ones are about to come into view.
        void WantNeighbourIcons(const PinCarousel& carousel, const i32 focus, const PinReorder& order)
        {
            for (usize i = 0; i < carousel.Count; i++)
            {
                if (std::abs(static_cast<i32>(i) - focus) > MAX_STEP + 1) continue;

                const Storage::Pin& entry = HomeEntryAt(static_cast<usize>(ShownIndex(order, static_cast<i32>(i))));
                if (!IsDiscEntry(entry)) WantAppIcon(entry.File, IconNeed::SOON);
            }
        }
    }

    void SyncCarousel(PinCarousel& carousel, const usize pinCount, const i32 focus)
    {
        for (usize i = carousel.Count; i < pinCount && i < MAX_HOME_ENTRIES; i++)
        {
            const Targets targets = TargetsOf(i, focus);

            Motion::Settle(carousel.Pins[i].Place, targets.Place);
            Motion::Settle(carousel.Pins[i].Opacity, targets.Opacity);
            Motion::Settle(carousel.Pins[i].Shown, targets.Shown);
            carousel.Pins[i].Identity = IdentityOf(i);
        }

        carousel.Count = std::min(pinCount, MAX_HOME_ENTRIES);
    }

    void RebuildCarousel(PinCarousel& carousel, const usize pinCount, const i32 focus)
    {
        const PinCarousel previous = carousel;

        carousel = PinCarousel();
        SyncCarousel(carousel, pinCount, focus);
        CarryTurns(std::span<PinMotion>(carousel.Pins, carousel.Count),
                   std::span<const PinMotion>(previous.Pins, previous.Count));
    }

    void RestampCarousel(PinCarousel& carousel)
    {
        u32 identities[MAX_HOME_ENTRIES];
        const usize count = std::min(carousel.Count, HomeEntryCount());

        for (usize i = 0; i < count; i++)
        {
            identities[i] = IdentityOf(i);
        }

        StampIdentities(std::span<PinMotion>(carousel.Pins, count), std::span<const u32>(identities, count));
    }

    void TurnCarousel(PinCarousel& carousel, const i32 focus)
    {
        for (usize i = 0; i < carousel.Count; i++)
        {
            const bool isFocus = static_cast<i32>(i) == focus;

            Motion::Advance(carousel.Pins[i].Turn,
                            isFocus ? Motion::Token::HERO_CUBE_FOCUSED : Motion::Token::HERO_CUBE);
        }
    }

    void FocusCarousel(PinCarousel& carousel, const i32 focus)
    {
        for (usize i = 0; i < carousel.Count; i++)
        {
            const Targets targets = TargetsOf(i, focus);

            Motion::Start(carousel.Pins[i].Place, Motion::Token::ROW_MOVE, targets.Place);
            Motion::Start(carousel.Pins[i].Opacity, Motion::Token::ROW_FADE, targets.Opacity);
            Motion::Start(carousel.Pins[i].Shown, Motion::Token::CAPTION_FADE, targets.Shown);
        }
    }

    void HoldCarousel(PinCarousel& carousel, const bool isHeld)
    {
        Motion::Start(carousel.Held, Motion::Token::PIN_LIFT, Motion::Values<1>{isHeld ? 1.0f : 0.0f});
    }

    void DrawCarousel(Gs::DrawList& list, const PinCarousel& carousel, const i32 focus, const PinReorder& order)
    {
        WantNeighbourIcons(carousel, focus, order);

        const float held = Motion::ValueOf(carousel.Held)[0];

        for (i32 step = MAX_STEP; step >= 0; step--)
        {
            for (usize i = 0; i < carousel.Count; i++)
            {
                if (StepOf(i, focus) != step) continue;

                const usize pin = static_cast<usize>(ShownIndex(order, static_cast<i32>(i)));
                DrawPin(list, carousel.Pins[i], HomeEntryAt(pin), held, step == 0);
            }
        }
    }
}
