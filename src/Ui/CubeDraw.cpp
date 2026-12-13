#include "Ui/CubeDraw.h"

#include "Ui/CubePanels.h"
#include "Ui/GlassLook.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr float ALPHA_OPAQUE = 128.0f;
        constexpr float WHITE = 255.0f;

        Gs::Rect FrameRectOf(const ReflectionArea& area)
        {
            const i32 left = area.Left < 0.0f ? 0 : static_cast<i32>(area.Left);
            const i32 top = area.Top < 0.0f ? 0 : static_cast<i32>(area.Top);
            const i32 right = area.Right > static_cast<float>(Gs::FRAME_WIDTH) ? Gs::FRAME_WIDTH : static_cast<i32>(area.Right);
            const i32 bottom = area.Bottom > static_cast<float>(Gs::FRAME_HEIGHT) ? Gs::FRAME_HEIGHT : static_cast<i32>(area.Bottom);

            return {left, top, right - left, bottom - top};
        }

        // The weight of the mirror image from the top of the area, where it is 1, to the bottom, where it is 0.
        float FadeAt(const ReflectionArea& area, const float fineY)
        {
            const float y = fineY / static_cast<float>(Gs::SUBPIXELS);

            return std::clamp((area.Bottom - y) / (area.Bottom - area.Top), 0.0f, 1.0f);
        }

        float FloorReflectance(const CubeShape& shape, const CubePose& pose)
        {
            const float fine = static_cast<float>(Gs::SUBPIXELS);
            const float root = (GlassLook::FLOOR_REFRACTIVE_INDEX - 1.0f) / (GlassLook::FLOOR_REFRACTIVE_INDEX + 1.0f);
            const float base = root * root;
            const float cosine = FloorIncidenceCosine(shape, pose, static_cast<float>(pose.Centre.X) / fine,
                                                      static_cast<float>(pose.Centre.Y) / fine);
            const float rest = 1.0f - cosine;

            return GlassLook::FLOOR_REFLECTION_GAIN * (base + (1.0f - base) * rest * rest * rest * rest * rest);
        }

        Gs::FinePoint ToFine(const ScreenPoint point)
        {
            return {static_cast<i32>(std::lround(point.X)), static_cast<i32>(std::lround(point.Y))};
        }

        u8 ToAlpha(const float weight)
        {
            return static_cast<u8>(std::lround(std::clamp(weight, 0.0f, 1.0f) * ALPHA_OPAQUE));
        }

        void FillPanel(Gs::DrawList& list, const Panel& panel, const float weight, const ReflectionArea* const fade)
        {
            Gs::FineVertex vertices[MAX_PANEL_CORNERS];
            bool isVisible = false;

            for (usize i = 0; i < panel.Count; i++)
            {
                const float vertexFade = fade ? FadeAt(*fade, panel.Corners[i].Y) : 1.0f;
                const u8 alpha = ToAlpha(panel.Alpha * weight * vertexFade);

                isVisible = isVisible || alpha != 0;
                vertices[i] = {ToFine(panel.Corners[i]), {panel.Tint.R, panel.Tint.G, panel.Tint.B, alpha}};
            }

            if (isVisible) list.FillConvexPolygon({vertices, panel.Count});
        }

        void FillPanels(Gs::DrawList& list, const CubePanels& panels, const float weight, const ReflectionArea* const fade)
        {
            for (usize i = 0; i < panels.Count; i++)
            {
                FillPanel(list, panels.Items[i], weight, fade);
            }
        }

        void DrawEdges(Gs::DrawList& list, const CubePanels& panels, const Gs::Color tint, const float opacity)
        {
            const auto channel = [](const u8 value)
            {
                const float mixed = static_cast<float>(value) + (WHITE - static_cast<float>(value)) * GlassLook::EDGE_WHITE;

                return static_cast<u8>(std::lround(mixed));
            };
            for (usize i = 0; i < panels.OutlineCount; i++)
            {
                const Gs::Color color = {channel(tint.R), channel(tint.G), channel(tint.B),
                                         ToAlpha(GlassLook::EDGE_ALPHA * opacity * panels.OutlineWeights[i])};

                Gs::FinePoint points[4];
                for (usize k = 0; k < 4; k++)
                {
                    points[k] = ToFine(panels.Outlines[i][k]);
                }

                list.DrawOutline(points, color);
            }
        }
    }

    void DrawGlassCube(Gs::DrawList& list, const CubeShape& shape, const CubePose& pose, const Gs::Color color,
                       const float opacity)
    {
        const CubePanels panels = BuildCubePanels(shape, pose, color);

        FillPanels(list, panels, opacity, nullptr);
        DrawEdges(list, panels, color, opacity);
    }

    void DrawCube(Gs::DrawList& list, const i32 centreX, const i32 centreY, const Gs::Color color, const float turns)
    {
        const CubePose pose = {{centreX * Gs::SUBPIXELS, centreY * Gs::SUBPIXELS}, turns};

        DrawGlassCube(list, TILE_CUBE, pose, color, 1.0f);
    }

    void DrawCubeReflection(Gs::DrawList& list, const CubeShape& shape, const CubePose& pose, const Gs::Color color,
                            const float opacity, const ReflectionArea& area)
    {
        const Gs::Rect clip = FrameRectOf(area);
        if (clip.Width <= 0 || clip.Height <= 0) return;

        const CubePanels panels = BuildCubePanels(shape, pose, color);

        list.SetClip(clip);
        FillPanels(list, panels, opacity * FloorReflectance(shape, pose), &area);
        list.ClearClip();
    }

    void DrawTexturedReflection(Gs::DrawList& list, const Gs::Image& texture, const std::span<Gs::MeshVertex> vertices,
                                const CubeShape& shape, const CubePose& pose, const float floorY,
                                const ReflectionArea& area)
    {
        const Gs::Rect clip = FrameRectOf(area);
        if (clip.Width <= 0 || clip.Height <= 0) return;

        const i32 mirrorY = static_cast<i32>(std::lround(2.0f * floorY * static_cast<float>(Gs::SUBPIXELS)));
        const float reflectance = FloorReflectance(shape, pose) * GlassLook::OPAQUE_REFLECTION_ALPHA;

        for (Gs::MeshVertex& vertex : vertices)
        {
            vertex.Position.Y = mirrorY - vertex.Position.Y;

            const float weight = static_cast<float>(vertex.Tint.A) / ALPHA_OPAQUE;
            vertex.Tint.A = ToAlpha(weight * reflectance * FadeAt(area, static_cast<float>(vertex.Position.Y)));
        }

        list.SetClip(clip);
        list.DrawTriangles(texture, vertices);
        list.ClearClip();
    }
}
