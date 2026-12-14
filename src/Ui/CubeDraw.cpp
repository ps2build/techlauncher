#include "Ui/CubeDraw.h"

#include "Ui/CubePanels.h"
#include "Ui/GlassLook.h"

#include <algorithm>
#include <array>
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

        constexpr float FULL_TURN_RADIANS = 6.2831853f;

        // The disc: radii as parts of the outer radius, the number of slices of the ring, and the colours (0 to 1).
        constexpr usize DISC_SLICES = 32;
        constexpr float HOLE_RADIUS = 0.13f;
        constexpr float HUB_RADIUS = 0.34f;
        constexpr float RIM_RADIUS = 0.97f;
        constexpr float SILVER[3] = {0.70f, 0.72f, 0.77f};
        constexpr float HUB_ALPHA = 0.30f;
        constexpr float SHEEN_BASE = 0.06f;
        constexpr float SHEEN_STREAK = 0.55f;
        constexpr float STREAK_SHARPNESS = 6.0f;
        constexpr float STREAK_DRIFT = 1.5f;
        constexpr float AMBIENT = 0.55f;
        constexpr float DIFFUSE = 0.50f;

        // The radii of the rings from the hole to the edge. Ring 0 is the clear hub and the last ring is the rim. The
        // rings between them are the data area. They give the rainbow its steps along the radius.
        constexpr std::array<float, 7> RING_EDGES = {HOLE_RADIUS, HUB_RADIUS, 0.50f, 0.65f, 0.81f, RIM_RADIUS, 1.0f};
        constexpr usize RING_COUNT = RING_EDGES.size() - 1;
        constexpr usize RIM_RING = RING_COUNT - 1;
        constexpr float HUE_SPAN = 0.80f;
        constexpr usize DISC_VERTICES = RING_COUNT * DISC_SLICES * 6;

        // The frame thread is the only user. The buffer is too large for the stack of the frame thread.
        std::array<Gs::MeshVertex, DISC_VERTICES> discVertices;

        struct DiscLight
        {
            float Brightness = 1.0f;
            float Turns = 0.0f;
        };

        Vec3 Scaled(const Vec3 axis, const float amount)
        {
            return {axis.X * amount, axis.Y * amount, axis.Z * amount};
        }

        Vec3 Sum(const Vec3 a, const Vec3 b)
        {
            return {a.X + b.X, a.Y + b.Y, a.Z + b.Z};
        }

        Gs::FinePoint ProjectFine(const CubeShape& shape, const CubePose& pose, const Vec3 point)
        {
            const float scale = pose.Scale * shape.Perspective / (shape.Perspective - point.Z) *
                                static_cast<float>(Gs::SUBPIXELS);

            return {static_cast<i32>(std::lround(static_cast<float>(pose.Centre.X) + point.X * scale)),
                    static_cast<i32>(std::lround(static_cast<float>(pose.Centre.Y) + point.Y * scale))};
        }

        // A colour of the rainbow for `hue` from 0 to 1, with the amounts from 0 to 1.
        std::array<float, 3> RainbowOf(const float hue)
        {
            const float h = (hue - std::floor(hue)) * 6.0f;
            const float r = std::clamp(std::abs(h - 3.0f) - 1.0f, 0.0f, 1.0f);
            const float g = std::clamp(2.0f - std::abs(h - 2.0f), 0.0f, 1.0f);
            const float b = std::clamp(2.0f - std::abs(h - 4.0f), 0.0f, 1.0f);

            return {r, g, b};
        }

        // The face of the disc that the viewer sees is lit by the cosine to the light.
        DiscLight LightOfDisc(const CubeBasis& basis, const CubePose& pose)
        {
            const float toViewer = basis.AxisZ.Z < 0.0f ? -1.0f : 1.0f;
            const Vec3 normal = Scaled(basis.AxisZ, toViewer);
            const float length = std::sqrt(GlassLook::LIGHT_X * GlassLook::LIGHT_X +
                                           GlassLook::LIGHT_Y * GlassLook::LIGHT_Y +
                                           GlassLook::LIGHT_Z * GlassLook::LIGHT_Z);
            const float lit = (normal.X * GlassLook::LIGHT_X + normal.Y * GlassLook::LIGHT_Y +
                               normal.Z * GlassLook::LIGHT_Z) / length;

            return {AMBIENT + DIFFUSE * std::max(lit, 0.0f), pose.Turns};
        }

        Gs::Color DiscColourAt(const usize ring, const float angle, const float radius, const DiscLight& light,
                               const float weight)
        {
            // Two rainbow streaks lie across the centre, and they move as the disc turns. The hue goes along the radius.
            const float phase = light.Turns * STREAK_DRIFT * FULL_TURN_RADIANS;
            const float streak = std::pow(std::abs(std::cos(angle - phase)), STREAK_SHARPNESS);
            const std::array<float, 3> rainbow = RainbowOf((radius - HUB_RADIUS) / (RIM_RADIUS - HUB_RADIUS) * HUE_SPAN);
            const bool isData = ring != 0 && ring != RIM_RING;
            const float sheen = isData ? SHEEN_BASE + SHEEN_STREAK * streak : 0.0f;
            const float shine = ring == RIM_RING ? 1.25f : 1.0f;
            const float alpha = ring == 0 ? HUB_ALPHA : 1.0f;

            const auto channel = [&](const usize c)
            {
                const float mixed = (SILVER[c] * (1.0f - sheen) + rainbow[c] * sheen) * light.Brightness * shine;

                return static_cast<u8>(std::lround(std::clamp(mixed, 0.0f, 1.0f) * WHITE));
            };

            return {channel(0), channel(1), channel(2), ToAlpha(alpha * weight)};
        }

        // The disc as Gouraud triangles. `fade` gives each vertex the weight of the mirror image if it is set.
        usize BuildDisc(const CubeShape& shape, const CubePose& pose, const float weight, const ReflectionArea* const fade,
                        std::array<Gs::MeshVertex, DISC_VERTICES>& vertices)
        {
            const CubeBasis basis = MakeBasis(shape, pose);
            const DiscLight light = LightOfDisc(basis, pose);
            usize count = 0;

            const auto vertexAt = [&](const usize ring, const usize slice, const float radius)
            {
                const float angle = FULL_TURN_RADIANS * static_cast<float>(slice) / static_cast<float>(DISC_SLICES);
                const float x = std::cos(angle) * radius * shape.HalfEdge;
                const float y = std::sin(angle) * radius * shape.HalfEdge;
                const Vec3 point = Sum(Sum(Scaled(basis.AxisX, x), Scaled(basis.AxisY, y)), basis.Shift);

                Gs::MeshVertex vertex;
                vertex.Position = ProjectFine(shape, pose, point);
                const float vertexFade = fade ? FadeAt(*fade, static_cast<float>(vertex.Position.Y)) : 1.0f;
                vertex.Tint = DiscColourAt(ring, angle, radius, light, weight * vertexFade);
                return vertex;
            };

            for (usize ring = 0; ring < RING_COUNT; ring++)
            {
                for (usize slice = 0; slice < DISC_SLICES; slice++)
                {
                    const Gs::MeshVertex innerA = vertexAt(ring, slice, RING_EDGES[ring]);
                    const Gs::MeshVertex innerB = vertexAt(ring, slice + 1, RING_EDGES[ring]);
                    const Gs::MeshVertex outerA = vertexAt(ring, slice, RING_EDGES[ring + 1]);
                    const Gs::MeshVertex outerB = vertexAt(ring, slice + 1, RING_EDGES[ring + 1]);

                    vertices[count++] = innerA;
                    vertices[count++] = outerA;
                    vertices[count++] = outerB;
                    vertices[count++] = innerA;
                    vertices[count++] = outerB;
                    vertices[count++] = innerB;
                }
            }

            return count;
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

    void DrawDisc(Gs::DrawList& list, const CubeShape& shape, const CubePose& pose, const float opacity)
    {
        const usize count = BuildDisc(shape, pose, opacity, nullptr, discVertices);

        list.DrawTriangles(Gs::Image(), std::span<const Gs::MeshVertex>(discVertices.data(), count));
    }

    void DrawDiscReflection(Gs::DrawList& list, const CubeShape& shape, const CubePose& pose, const float opacity,
                            const ReflectionArea& area)
    {
        const Gs::Rect clip = FrameRectOf(area);
        if (clip.Width <= 0 || clip.Height <= 0) return;

        const float weight = opacity * FloorReflectance(shape, pose) * GlassLook::OPAQUE_REFLECTION_ALPHA;

        const usize count = BuildDisc(shape, pose, weight, &area, discVertices);

        list.SetClip(clip);
        list.DrawTriangles(Gs::Image(), std::span<const Gs::MeshVertex>(discVertices.data(), count));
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
