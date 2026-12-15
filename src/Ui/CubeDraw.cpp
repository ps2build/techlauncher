#include "Ui/CubeDraw.h"

#include "Core/Round.h"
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
            return {Core::RoundToInt(point.X), Core::RoundToInt(point.Y)};
        }

        u8 ToAlpha(const float weight)
        {
            return static_cast<u8>(Core::RoundToInt(std::clamp(weight, 0.0f, 1.0f) * ALPHA_OPAQUE));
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
        constexpr usize DISC_SLICES = 36;
        constexpr float HOLE_RADIUS = 0.13f;
        constexpr float HUB_RADIUS = 0.34f;
        constexpr float RIM_RADIUS = 0.97f;
        constexpr float SILVER[3] = {0.78f, 0.80f, 0.85f};

        // The glass look of the disc: the alpha value of each part when it faces the viewer, and the part that the
        // Fresnel weight adds when it turns away. A bright diffraction colour adds alpha.
        constexpr float HUB_ALPHA = 0.10f;
        constexpr float DATA_ALPHA = 0.22f;
        constexpr float RIM_ALPHA = 0.55f;
        constexpr float FRESNEL_ALPHA = 0.30f;
        constexpr float COLOUR_ALPHA = 0.75f;
        constexpr float AMBIENT = 0.55f;
        constexpr float DIFFUSE = 0.50f;

        // The grooves are circles with this spacing in nanometres (a CD has 1600). A point shows the wavelength
        // `PITCH` * |s| / m in order m, where s is the part of light + view along the radius. The colour shows only
        // where the part along the groove is small: `GROOVE_WIDTH` sets how fast it fades.
        constexpr float GROOVE_PITCH_NM = 1600.0f;
        constexpr float VIOLET_NM = 400.0f;
        constexpr float RED_NM = 700.0f;
        constexpr float GROOVE_WIDTH = 0.60f;
        constexpr float COLOUR_STRENGTH = 1.40f;
        constexpr float SECOND_ORDER = 0.5f;

        // The grooves split the key light of the glass and two room lights: to the right and above, and to the left
        // and behind. With one light only, the colour shows at about a third of the turn angles.
        constexpr usize DISC_LIGHT_COUNT = 3;
        constexpr Vec3 ROOM_LIGHTS[DISC_LIGHT_COUNT - 1] = {{0.80f, -0.45f, 0.40f}, {-0.75f, -0.60f, -0.30f}};

        // The radii of the rings from the hole to the edge. Ring 0 is the clear hub and the last ring is the rim. The
        // rings between them are the data area.
        constexpr std::array<float, 8> RING_EDGES = {HOLE_RADIUS, HUB_RADIUS, 0.47f, 0.60f, 0.72f, 0.85f, RIM_RADIUS,
                                                     1.0f};
        constexpr usize RING_COUNT = RING_EDGES.size() - 1;
        constexpr usize RIM_RING = RING_COUNT - 1;
        constexpr usize DISC_VERTICES = RING_COUNT * DISC_SLICES * 6;
        constexpr usize RIM_POINTS = DISC_SLICES;

        // The frame thread is the only user. The buffer is too large for the stack of the frame thread.
        std::array<Gs::MeshVertex, DISC_VERTICES> discVertices;

        Vec3 Scaled(const Vec3 axis, const float amount)
        {
            return {axis.X * amount, axis.Y * amount, axis.Z * amount};
        }

        Vec3 Sum(const Vec3 a, const Vec3 b)
        {
            return {a.X + b.X, a.Y + b.Y, a.Z + b.Z};
        }

        float DotOf(const Vec3 a, const Vec3 b)
        {
            return a.X * b.X + a.Y * b.Y + a.Z * b.Z;
        }

        Vec3 Unit(const Vec3 v)
        {
            return Scaled(v, 1.0f / std::sqrt(DotOf(v, v)));
        }

        Gs::FinePoint ProjectFine(const CubeShape& shape, const CubePose& pose, const Vec3 point)
        {
            const float scale = pose.Scale * shape.Perspective / (shape.Perspective - point.Z) *
                                static_cast<float>(Gs::SUBPIXELS);

            return {Core::RoundToInt(static_cast<float>(pose.Centre.X) + point.X * scale),
                    Core::RoundToInt(static_cast<float>(pose.Centre.Y) + point.Y * scale)};
        }

        // The colour of the wavelength, with the amounts from 0 to 1. The ends of the spectrum fade to black.
        std::array<float, 3> SpectrumOf(const float nanometres)
        {
            const float part = (nanometres - VIOLET_NM) / (RED_NM - VIOLET_NM);
            if (part <= 0.0f || part >= 1.0f) return {0.0f, 0.0f, 0.0f};

            // Red is hue 0 and violet is hue 0.75.
            const float h = (1.0f - part) * 0.75f * 6.0f;
            const float edge = std::min(std::min(part, 1.0f - part) * 8.0f, 1.0f);
            const float r = std::clamp(std::abs(h - 3.0f) - 1.0f, 0.0f, 1.0f);
            const float g = std::clamp(2.0f - std::abs(h - 2.0f), 0.0f, 1.0f);
            const float b = std::clamp(2.0f - std::abs(h - 4.0f), 0.0f, 1.0f);

            return {r * edge, g * edge, b * edge};
        }

        struct DiscPoint
        {
            Vec3 Position;
            Vec3 Radial;
            Vec3 Groove;
        };

        struct DiscLook
        {
            Vec3 Normal;
            Vec3 ToLights[DISC_LIGHT_COUNT];
            float Brightness = 1.0f;

            // The viewer, from the centre of the disc. The viewer is in front of the middle of the frame.
            Vec3 Viewer;
        };

        // The face of the disc that the viewer sees is lit by the cosine to the light.
        DiscLook LookOfDisc(const CubeShape& shape, const CubePose& pose, const CubeBasis& basis)
        {
            const Vec3 normal = Scaled(basis.AxisZ, basis.AxisZ.Z < 0.0f ? -1.0f : 1.0f);
            const Vec3 toLight = Unit({GlassLook::LIGHT_X, GlassLook::LIGHT_Y, GlassLook::LIGHT_Z});

            const float fine = static_cast<float>(Gs::SUBPIXELS);
            const float offsetX = (static_cast<float>(pose.Centre.X) / fine - Gs::FRAME_WIDTH / 2.0f) / pose.Scale;
            const float offsetY = (static_cast<float>(pose.Centre.Y) / fine - Gs::FRAME_HEIGHT / 2.0f) / pose.Scale;
            const Vec3 viewer = {-offsetX, -offsetY, shape.Perspective};

            DiscLook look = {normal, {toLight, Unit(ROOM_LIGHTS[0]), Unit(ROOM_LIGHTS[1])},
                             AMBIENT + DIFFUSE * std::max(DotOf(normal, toLight), 0.0f), viewer};
            return look;
        }

        // The grating colour at the point and its weight from 0 to 1.
        // A cheap stand-in for exp(-`x`), close for the small values that show colour.
        float FalloffOf(const float x)
        {
            return 1.0f / (1.0f + x + 0.5f * x * x);
        }

        std::array<float, 4> DiffractionAt(const DiscPoint& point, const Vec3 toViewer, const DiscLook& look)
        {
            std::array<float, 4> total = {};

            for (const Vec3 toLight : look.ToLights)
            {
                const Vec3 half = Sum(toLight, toViewer);
                const float along = DotOf(half, point.Groove) / GROOVE_WIDTH;
                const float weight = FalloffOf(along * along);
                const float path = GROOVE_PITCH_NM * std::abs(DotOf(half, point.Radial));
                const std::array<float, 3> first = SpectrumOf(path);
                const std::array<float, 3> second = SpectrumOf(path / 2.0f);

                for (usize c = 0; c < 3; c++)
                {
                    total[c] += weight * (first[c] + SECOND_ORDER * second[c]);
                }

                total[3] = std::max(total[3], weight);
            }

            // The colour is kept apart from its weight, so that the strongest light sets the weight.
            const float scale = total[3] > 0.0f ? 1.0f / total[3] : 0.0f;
            for (usize c = 0; c < 3; c++)
            {
                total[c] = std::min(total[c] * scale, 1.0f);
            }

            return total;
        }

        // A point of the disc mesh after the projection, with the parts of its colour that do not depend on the ring.
        struct GridPoint
        {
            Gs::FinePoint Position;
            float Fade = 1.0f;
            float Facing = 1.0f;
            std::array<float, 4> Light = {};
        };

        constexpr usize GRID_RADII = RING_EDGES.size();

        // The frame thread is the only user. The grid is too large for the stack of the frame thread.
        GridPoint discGrid[GRID_RADII][DISC_SLICES];

        Gs::Color DiscColourAt(const usize ring, const GridPoint& point, const DiscLook& look, const float weight)
        {
            const bool isData = ring != 0 && ring != RIM_RING;
            const std::array<float, 4> light = isData ? point.Light : std::array<float, 4>{};
            const float colourWeight = std::min(light[3] * std::max({light[0], light[1], light[2]}), 1.0f);

            const float fresnel = FRESNEL_ALPHA * (1.0f - point.Facing);
            const float partAlpha = ring == 0 ? HUB_ALPHA : (ring == RIM_RING ? RIM_ALPHA : DATA_ALPHA);
            const float alpha = partAlpha + fresnel + COLOUR_ALPHA * colourWeight;

            const auto channel = [&](const usize c)
            {
                const float silver = SILVER[c] * look.Brightness;
                const float mixed = silver * (1.0f - colourWeight) + light[c] * light[3] * COLOUR_STRENGTH;

                return static_cast<u8>(Core::RoundToInt(std::clamp(mixed, 0.0f, 1.0f) * WHITE));
            };

            return {channel(0), channel(1), channel(2), ToAlpha(alpha * weight * point.Fade)};
        }

        DiscPoint DiscPointAt(const CubeShape& shape, const CubeBasis& basis, const float c, const float s,
                              const float radius)
        {
            const Vec3 radial = Sum(Scaled(basis.AxisX, c), Scaled(basis.AxisY, s));
            const Vec3 groove = Sum(Scaled(basis.AxisX, -s), Scaled(basis.AxisY, c));

            return {Sum(Scaled(radial, radius * shape.HalfEdge), basis.Shift), radial, groove};
        }

        struct SliceTurn
        {
            float Cos = 1.0f;
            float Sin = 0.0f;
        };

        // The frame thread is the only user. The table is filled at the first draw.
        std::array<SliceTurn, DISC_SLICES> sliceTurns;
        bool hasSliceTurns = false;

        const std::array<SliceTurn, DISC_SLICES>& SliceTurns()
        {
            if (hasSliceTurns) return sliceTurns;

            for (usize slice = 0; slice < DISC_SLICES; slice++)
            {
                const float angle = FULL_TURN_RADIANS * static_cast<float>(slice) / static_cast<float>(DISC_SLICES);
                sliceTurns[slice] = {std::cos(angle), std::sin(angle)};
            }

            hasSliceTurns = true;
            return sliceTurns;
        }

        // The hub has no grooves, thus only the radii from the hub edge to the rim get the grating colour.
        void FillGrid(const CubeShape& shape, const CubePose& pose, const CubeBasis& basis, const DiscLook& look,
                      const ReflectionArea* const fade)
        {
            const std::array<SliceTurn, DISC_SLICES>& turns = SliceTurns();

            for (usize slice = 0; slice < DISC_SLICES; slice++)
            {
                for (usize edge = 0; edge < GRID_RADII; edge++)
                {
                    const SliceTurn turn = turns[slice];
                    const DiscPoint point = DiscPointAt(shape, basis, turn.Cos, turn.Sin, RING_EDGES[edge]);
                    const Vec3 toViewer = Unit(Sum(look.Viewer, Scaled(point.Position, -1.0f)));
                    const bool hasGrooves = edge >= 1 && edge <= GRID_RADII - 2;

                    GridPoint& grid = discGrid[edge][slice];
                    grid.Position = ProjectFine(shape, pose, point.Position);
                    grid.Fade = fade ? FadeAt(*fade, static_cast<float>(grid.Position.Y)) : 1.0f;
                    grid.Facing = std::abs(DotOf(look.Normal, toViewer));
                    grid.Light = hasGrooves ? DiffractionAt(point, toViewer, look) : std::array<float, 4>{};
                }
            }
        }

        // The disc as Gouraud triangles. `fade` gives each vertex the weight of the mirror image if it is set.
        usize BuildDisc(const CubeShape& shape, const CubePose& pose, const float weight, const ReflectionArea* const fade,
                        std::array<Gs::MeshVertex, DISC_VERTICES>& vertices)
        {
            const CubeBasis basis = MakeBasis(shape, pose);
            const DiscLook look = LookOfDisc(shape, pose, basis);
            FillGrid(shape, pose, basis, look, fade);

            usize count = 0;
            std::array<Gs::MeshVertex, DISC_SLICES> inner;
            std::array<Gs::MeshVertex, DISC_SLICES> outer;

            // A ring shares each vertex between two slices, thus its colour is made once for the row.
            const auto fillRow = [&](std::array<Gs::MeshVertex, DISC_SLICES>& row, const usize ring, const usize edge)
            {
                for (usize slice = 0; slice < DISC_SLICES; slice++)
                {
                    const GridPoint& point = discGrid[edge][slice];
                    row[slice].Position = point.Position;
                    row[slice].Tint = DiscColourAt(ring, point, look, weight);
                }
            };

            for (usize ring = 0; ring < RING_COUNT; ring++)
            {
                fillRow(inner, ring, ring);
                fillRow(outer, ring, ring + 1);

                for (usize slice = 0; slice < DISC_SLICES; slice++)
                {
                    const usize next = (slice + 1) % DISC_SLICES;
                    const Gs::MeshVertex& innerA = inner[slice];
                    const Gs::MeshVertex& innerB = inner[next];
                    const Gs::MeshVertex& outerA = outer[slice];
                    const Gs::MeshVertex& outerB = outer[next];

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

        // The thin line along the outer edge, like the edges of a glass cube.
        void DrawDiscEdge(Gs::DrawList& list, const CubeShape& shape, const CubePose& pose, const float opacity)
        {
            const CubeBasis basis = MakeBasis(shape, pose);

            static_assert(RIM_POINTS == DISC_SLICES, "the rim uses the slice angles");
            const std::array<SliceTurn, DISC_SLICES>& turns = SliceTurns();

            std::array<Gs::FinePoint, RIM_POINTS> points;
            for (usize i = 0; i < RIM_POINTS; i++)
            {
                const DiscPoint point = DiscPointAt(shape, basis, turns[i].Cos, turns[i].Sin, 1.0f);
                points[i] = ProjectFine(shape, pose, point.Position);
            }

            const float silver = SILVER[2] * WHITE;
            const u8 tone = static_cast<u8>(Core::RoundToInt(silver + (WHITE - silver) * GlassLook::EDGE_WHITE));
            list.DrawOutline(points, {tone, tone, tone, ToAlpha(GlassLook::EDGE_ALPHA * opacity)});
        }

        void DrawEdges(Gs::DrawList& list, const CubePanels& panels, const Gs::Color tint, const float opacity)
        {
            const auto channel = [](const u8 value)
            {
                const float mixed = static_cast<float>(value) + (WHITE - static_cast<float>(value)) * GlassLook::EDGE_WHITE;

                return static_cast<u8>(Core::RoundToInt(mixed));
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
        DrawDiscEdge(list, shape, pose, opacity);
    }

    void DrawDiscReflection(Gs::DrawList& list, const CubeShape& shape, const CubePose& pose, const float opacity,
                            const ReflectionArea& area)
    {
        const Gs::Rect clip = FrameRectOf(area);
        if (clip.Width <= 0 || clip.Height <= 0) return;

        const float weight = opacity * FloorReflectance(shape, pose);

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

        const i32 mirrorY = Core::RoundToInt(2.0f * floorY * static_cast<float>(Gs::SUBPIXELS));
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
