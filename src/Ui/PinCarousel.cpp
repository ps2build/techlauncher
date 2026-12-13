#include "Ui/PinCarousel.h"

#include "Gs/Display.h"
#include "Ui/AppColour.h"
#include "Ui/AppIcon.h"
#include "Ui/CubeDraw.h"
#include "Ui/Layout.h"
#include "Ui/Motion.h"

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

        constexpr float MOVE_SECONDS = 0.36f;
        constexpr float FADE_SECONDS = 0.36f;
        constexpr float SHOWN_SECONDS = 0.22f;

        // The CSS curve cubic-bezier(.22, .61, .36, 1) of the move.
        constexpr Curve MOVE_CURVE = {0.22f, 0.61f, 0.36f, 1.0f};

        constexpr float CUBE_SECONDS_PER_TURN = 12.0f;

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

        // The extra height of the held pin, and the time that it takes to rise.
        constexpr float HELD_LIFT = 26.0f;
        constexpr float HELD_SECONDS = 0.18f;

        // The reflection shows on the floor only, down to this distance below the edge of the floor.
        constexpr float REFLECTION_LENGTH = 190.0f;

        // A pin below this opacity is not visible.
        constexpr float MIN_OPACITY = 1.0f / 256.0f;

        struct Targets
        {
            Values<2> Place;
            Values<1> Opacity;
            Values<1> Shown;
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
                     const u32 frame)
        {
            const Values<2> place = ValueOf(motion.Place, MOVE_CURVE);
            const float opacity = ValueOf(motion.Opacity, EASE_IN_OUT)[0];
            if (opacity < MIN_OPACITY) return;

            const float x = CENTRE_X + place[0];
            const float scale = place[1];
            const float turns = TurnsAt(frame, CUBE_SECONDS_PER_TURN);
            const Gs::Color colour = AppColourOf(pin.File);

            const float shown = ValueOf(motion.Shown, EASE_IN_OUT)[0];
            const float lift = LiftOf(scale) + HELD_LIFT * held * shown;
            const Gs::FinePoint centre = FineOf(x, ScaledY(CUBE_CENTRE_Y - lift, scale));
            const CubePose cube = {centre, turns, scale};
            if (DrawAppIcon(list, pin.File, HERO_CUBE, cube, opacity)) return;

            const CubePose reflection = {centre, turns, scale, true, lift};

            const float reach = BOX * scale;
            const ReflectionArea area = {x - reach, FLOOR_EDGE_Y, x + reach, FLOOR_EDGE_Y + REFLECTION_LENGTH * scale};

            DrawCubeReflection(list, HERO_CUBE, reflection, colour, opacity, area);
            DrawGlassCube(list, HERO_CUBE, cube, colour, opacity);
        }

        // The pins one step beyond the visible ones are about to come into view.
        void WantNeighbourIcons(const PinCarousel& carousel, const i32 focus, const PinReorder& order)
        {
            for (usize i = 0; i < carousel.Count; i++)
            {
                if (std::abs(static_cast<i32>(i) - focus) > MAX_STEP + 1) continue;

                const usize pin = static_cast<usize>(ShownIndex(order, static_cast<i32>(i)));
                WantAppIcon(Storage::PinAt(pin).File, IconNeed::SOON);
            }
        }
    }

    void SyncCarousel(PinCarousel& carousel, const usize pinCount, const i32 focus)
    {
        for (usize i = carousel.Count; i < pinCount && i < Storage::MAX_PINS; i++)
        {
            const Targets targets = TargetsOf(i, focus);

            Settle(carousel.Pins[i].Place, targets.Place);
            Settle(carousel.Pins[i].Opacity, targets.Opacity);
            Settle(carousel.Pins[i].Shown, targets.Shown);
        }

        carousel.Count = std::min(pinCount, Storage::MAX_PINS);
    }

    void AdvanceCarousel(PinCarousel& carousel)
    {
        Advance(carousel.Held);

        for (usize i = 0; i < carousel.Count; i++)
        {
            Advance(carousel.Pins[i].Place);
            Advance(carousel.Pins[i].Opacity);
            Advance(carousel.Pins[i].Shown);
        }
    }

    void FocusCarousel(PinCarousel& carousel, const i32 focus)
    {
        for (usize i = 0; i < carousel.Count; i++)
        {
            const Targets targets = TargetsOf(i, focus);

            Retarget(carousel.Pins[i].Place, MOVE_CURVE, targets.Place, MOVE_SECONDS);
            Retarget(carousel.Pins[i].Opacity, EASE_IN_OUT, targets.Opacity, FADE_SECONDS);
            Retarget(carousel.Pins[i].Shown, EASE_IN_OUT, targets.Shown, SHOWN_SECONDS);
        }
    }

    void HoldCarousel(PinCarousel& carousel, const bool isHeld)
    {
        Retarget(carousel.Held, EASE_IN_OUT, {isHeld ? 1.0f : 0.0f}, HELD_SECONDS);
    }

    void DrawCarousel(Gs::DrawList& list, const PinCarousel& carousel, const i32 focus, const PinReorder& order,
                      const u32 frame)
    {
        WantNeighbourIcons(carousel, focus, order);

        const float held = ValueOf(carousel.Held, EASE_IN_OUT)[0];

        for (i32 step = MAX_STEP; step >= 0; step--)
        {
            for (usize i = 0; i < carousel.Count; i++)
            {
                if (StepOf(i, focus) != step) continue;

                const usize pin = static_cast<usize>(ShownIndex(order, static_cast<i32>(i)));
                DrawPin(list, carousel.Pins[i], Storage::PinAt(pin), held, frame);
            }
        }
    }
}
