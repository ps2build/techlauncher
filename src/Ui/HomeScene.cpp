#include "Ui/HomeScene.h"

#include "Gs/Display.h"
#include "Motion/Curve.h"
#include "Ui/Motion.h"
#include "Ui/Palette.h"

#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr float FRAME_W = static_cast<float>(Gs::FRAME_WIDTH);
        constexpr float FRAME_H = static_cast<float>(Gs::FRAME_HEIGHT);
        constexpr Gs::ClipBox WHOLE_FRAME = {0.0f, 0.0f, FRAME_W, FRAME_H};

        constexpr float ALPHA_OPAQUE = 128.0f;
        constexpr float DEGREES_TO_RADIANS = 0.017453293f;

        // The horizon is at 41% of the frame height. The floor below it is dark.
        constexpr float HORIZON_Y = 221.4f;
        constexpr float FLOOR_Y = 222.48f;
        constexpr float FLOOR_OPACITY = 0.3f;

        // The floor goes from the horizon to half of the height below the horizon. The last part fades out.
        constexpr float FLOOR_END_Y = (HORIZON_Y + FRAME_H) / 2.0f;
        constexpr float FLOOR_FADE_Y = FLOOR_END_Y - 70.0f;

        // The glow is an ellipse at the horizon. The opacity falls linearly from the centre to the edge.
        struct Glow
        {
            float RadiusX;
            float RadiusY;
            float Opacity;
        };

        constexpr Glow SOFT_GLOW = {364.8f, 27.0f, 0.22f};
        constexpr Glow FAINT_GLOW = {672.0f, 129.6f, 0.07f};
        constexpr usize GLOW_SEGMENTS = 40;
        constexpr float TURN_RADIANS = 6.2831853f;

        // A light shaft is a parallelogram with a vertical gradient from `SHAFT_OPACITY` of the glow to nothing.
        struct Shaft
        {
            float Left;
            float Top;
            float Width;
            float Height;
            float Opacity;

            // The animation starts this many seconds before the program starts.
            float HeadStartSeconds;
        };

        constexpr Shaft SHAFTS[] = {
            {150.0f, -60.0f, 150.0f, 330.0f, 0.28f, 0.0f},
            {610.0f, -60.0f, 90.0f, 310.0f, 0.2f, 7.0f},
        };

        constexpr float SHAFT_GLOW_OPACITY = 0.22f;
        constexpr float SWAY_SECONDS = 16.0f;
        constexpr float SKEW_REST_DEGREES = -22.0f;
        constexpr float SKEW_SWAY_DEGREES = -14.0f;
        constexpr float SWAY_SHIFT = 40.0f;

        // The CSS blur of 10 pixels does not exist on the GS. Each long edge has an alpha ramp that is this wide, with
        // the shaft edge in the middle.
        constexpr float EDGE_RAMP = 10.0f;

        constexpr float HORIZON_LINE_Y = 221.0f;
        constexpr float HORIZON_LINE_OPACITY = 0.7f;
        constexpr float HORIZON_FADE_START = 0.04f * FRAME_W;
        constexpr float HORIZON_FADE_END = 0.96f * FRAME_W;
        constexpr float HORIZON_MIDDLE = 0.5f * FRAME_W;

        struct Dot
        {
            float X;
            float Y;
            float Size;
            float HeadStartSeconds;
        };

        constexpr Dot DOTS[] = {
            {90.0f, 300.0f, 3.0f, 0.0f},  {210.0f, 360.0f, 2.0f, 3.0f}, {330.0f, 330.0f, 3.0f, 6.0f},
            {470.0f, 380.0f, 2.0f, 1.0f}, {560.0f, 310.0f, 3.0f, 4.0f}, {680.0f, 350.0f, 2.0f, 7.0f},
            {790.0f, 320.0f, 3.0f, 2.0f}, {860.0f, 370.0f, 2.0f, 5.0f}, {140.0f, 390.0f, 2.0f, 8.0f},
        };

        constexpr float RISE_SECONDS = 9.0f;
        constexpr float RISE_DISTANCE = 190.0f;
        constexpr float RISE_PEAK_AT = 0.2f;
        constexpr float RISE_PEAK_OPACITY = 0.9f;

        constexpr Gs::Color BLACK = {0, 0, 0};

        void FillBox(Gs::DrawList& list, const Gs::Color color, const float left, const float top, const float right,
                     const float bottom, const float leftAlpha, const float rightAlpha, const float topAlpha,
                     const float bottomAlpha)
        {
            const Gs::AlphaVertex corners[] = {
                {left, top, topAlpha * leftAlpha},
                {right, top, topAlpha * rightAlpha},
                {right, bottom, bottomAlpha * rightAlpha},
                {left, bottom, bottomAlpha * leftAlpha},
            };

            list.FillAlphaPolygon(color, corners, WHOLE_FRAME);
        }

        void DrawGlow(Gs::DrawList& list, const Glow& glow)
        {
            const float centreX = FRAME_W / 2.0f;
            const Gs::AlphaVertex centre = {centreX, HORIZON_Y, glow.Opacity * ALPHA_OPAQUE};

            for (usize i = 0; i < GLOW_SEGMENTS; i++)
            {
                const float from = static_cast<float>(i) / static_cast<float>(GLOW_SEGMENTS) * TURN_RADIANS;
                const float to = static_cast<float>(i + 1) / static_cast<float>(GLOW_SEGMENTS) * TURN_RADIANS;
                const Gs::AlphaVertex triangle[] = {
                    centre,
                    {centreX + std::cos(from) * glow.RadiusX, HORIZON_Y + std::sin(from) * glow.RadiusY, 0.0f},
                    {centreX + std::cos(to) * glow.RadiusX, HORIZON_Y + std::sin(to) * glow.RadiusY, 0.0f},
                };

                list.FillAlphaPolygon(Palette::GLOW, triangle, WHOLE_FRAME);
            }
        }

        void DrawFloorAndGlow(Gs::DrawList& list)
        {
            const float floorAlpha = FLOOR_OPACITY * ALPHA_OPAQUE;

            FillBox(list, BLACK, 0.0f, HORIZON_Y, FRAME_W, FLOOR_Y, 1.0f, 1.0f, 0.0f, floorAlpha);
            FillBox(list, BLACK, 0.0f, FLOOR_Y, FRAME_W, FLOOR_FADE_Y, 1.0f, 1.0f, floorAlpha, floorAlpha);
            FillBox(list, BLACK, 0.0f, FLOOR_FADE_Y, FRAME_W, FLOOR_END_Y, 1.0f, 1.0f, floorAlpha, 0.0f);

            DrawGlow(list, FAINT_GLOW);
            DrawGlow(list, SOFT_GLOW);
        }

        // 0 at rest and 1 at the farthest sway, after `frame` frames. The sway eases in and out in both directions.
        float SwayAt(const u32 frame, const float headStartSeconds)
        {
            const float phase = TurnsAt(frame + static_cast<u32>(FramesOf(headStartSeconds)), SWAY_SECONDS);

            if (phase < 0.5f) return Motion::Ease(Motion::EASE_IN_OUT, phase * 2.0f);

            return 1.0f - Motion::Ease(Motion::EASE_IN_OUT, phase * 2.0f - 1.0f);
        }

        void DrawShaft(Gs::DrawList& list, const Shaft& shaft, const u32 frame)
        {
            const float sway = SwayAt(frame, shaft.HeadStartSeconds);
            const float skew =
                std::tan((SKEW_REST_DEGREES + (SKEW_SWAY_DEGREES - SKEW_REST_DEGREES) * sway) * DEGREES_TO_RADIANS);
            const float shift = SWAY_SHIFT * sway;
            const float centreY = shaft.Top + shaft.Height / 2.0f;
            const float bottom = shaft.Top + shaft.Height;
            const float topAlpha = SHAFT_GLOW_OPACITY * shaft.Opacity * ALPHA_OPAQUE;

            // The x position at height `y` of the point that is `offset` pixels right of the left edge.
            const auto xAt = [&](const float offset, const float y)
            { return shaft.Left + offset + shift + skew * (y - centreY); };

            const auto section = [&](const float from, const float to, const float fromAlpha, const float toAlpha)
            {
                const Gs::AlphaVertex corners[] = {
                    {xAt(from, shaft.Top), shaft.Top, topAlpha * fromAlpha},
                    {xAt(to, shaft.Top), shaft.Top, topAlpha * toAlpha},
                    {xAt(to, bottom), bottom, 0.0f},
                    {xAt(from, bottom), bottom, 0.0f},
                };

                list.FillAlphaPolygon(Palette::GLOW, corners, WHOLE_FRAME);
            };

            const float half = EDGE_RAMP / 2.0f;

            section(-half, half, 0.0f, 1.0f);
            section(half, shaft.Width - half, 1.0f, 1.0f);
            section(shaft.Width - half, shaft.Width + half, 1.0f, 0.0f);
        }

        void DrawHorizonLine(Gs::DrawList& list)
        {
            const float peak = HORIZON_LINE_OPACITY * ALPHA_OPAQUE;
            const float bottom = HORIZON_LINE_Y + 1.0f;

            FillBox(list, Palette::GLOW, HORIZON_FADE_START, HORIZON_LINE_Y, HORIZON_MIDDLE, bottom, 0.0f, 1.0f, peak,
                    peak);
            FillBox(list, Palette::GLOW, HORIZON_MIDDLE, HORIZON_LINE_Y, HORIZON_FADE_END, bottom, 1.0f, 0.0f, peak,
                    peak);
        }

        // The opacity of a dot at `phase` of its rise: it grows to the peak and then fades out, in straight lines.
        float DotOpacityAt(const float phase)
        {
            if (phase < RISE_PEAK_AT) return RISE_PEAK_OPACITY * phase / RISE_PEAK_AT;

            return RISE_PEAK_OPACITY * (1.0f - phase) / (1.0f - RISE_PEAK_AT);
        }

        void DrawDot(Gs::DrawList& list, const Dot& dot, const u32 frame)
        {
            const float phase = TurnsAt(frame + static_cast<u32>(FramesOf(dot.HeadStartSeconds)), RISE_SECONDS);
            const float top = dot.Y - RISE_DISTANCE * phase;
            const float alpha = DotOpacityAt(phase) * ALPHA_OPAQUE;

            FillBox(list, Palette::GLOW, dot.X, top, dot.X + dot.Size, top + dot.Size, 1.0f, 1.0f, alpha, alpha);
        }
    }

    void DrawHomeScene(Gs::DrawList& list, const u32 frame)
    {
        DrawFloorAndGlow(list);

        for (const Shaft& shaft : SHAFTS)
        {
            DrawShaft(list, shaft, frame);
        }

        DrawHorizonLine(list);

        for (const Dot& dot : DOTS)
        {
            DrawDot(list, dot, frame);
        }
    }
}
