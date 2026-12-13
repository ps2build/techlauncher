#include "Core/SlotPool.h"
#include "Storage/IcnModel.h"
#include "Storage/IconAsset.h"
#include "Storage/IconSys.h"
#include "Ui/IconMesh.h"

#include <cmath>
#include <cstdio>
#include <cstring>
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
#define CHECK_NEAR(value, expected, tolerance) \
    Check(std::fabs(static_cast<double>(value) - static_cast<double>(expected)) <= (tolerance), #value " near " #expected, __LINE__)

    using Bytes = std::vector<u8>;

    struct Point3
    {
        i16 X, Y, Z;
    };

    struct Key
    {
        float Time;
        float Value;
    };

    struct Track
    {
        u32 Shape;
        std::vector<Key> Keys;
    };

    struct IconSpec
    {
        // `Shapes[s][v]` is the position of vertex `v` in shape `s`.
        std::vector<std::vector<Point3>> Shapes;
        i16 NormalZ = 4096;
        std::vector<Storage::IcnColour> Colours;
        std::vector<Storage::IcnUv> Uvs;
        u32 FrameLength = 0;
        float Speed = 1.0f;
        std::vector<Track> Tracks;
        bool HasTexture = false;
    };

    void AppendU16(Bytes& bytes, const u32 value)
    {
        bytes.push_back(static_cast<u8>(value));
        bytes.push_back(static_cast<u8>(value >> 8));
    }

    void AppendU32(Bytes& bytes, const u32 value)
    {
        AppendU16(bytes, value & 0xFFFF);
        AppendU16(bytes, value >> 16);
    }

    void AppendFloat(Bytes& bytes, const float value)
    {
        u32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        AppendU32(bytes, bits);
    }

    void AppendVertex(Bytes& bytes, const IconSpec& spec, const usize v)
    {
        for (const std::vector<Point3>& shape : spec.Shapes)
        {
            AppendU16(bytes, static_cast<u16>(shape[v].X));
            AppendU16(bytes, static_cast<u16>(shape[v].Y));
            AppendU16(bytes, static_cast<u16>(shape[v].Z));
            AppendU16(bytes, 0);
        }

        AppendU16(bytes, 0);
        AppendU16(bytes, 0);
        AppendU16(bytes, static_cast<u16>(spec.NormalZ));
        AppendU16(bytes, 0);

        const Storage::IcnUv uv = v < spec.Uvs.size() ? spec.Uvs[v] : Storage::IcnUv{0, 0};
        AppendU16(bytes, static_cast<u16>(uv.U));
        AppendU16(bytes, static_cast<u16>(uv.V));

        const Storage::IcnColour colour = v < spec.Colours.size() ? spec.Colours[v] : Storage::IcnColour{128, 128, 128, 128};
        bytes.push_back(colour.R);
        bytes.push_back(colour.G);
        bytes.push_back(colour.B);
        bytes.push_back(colour.A);
    }

    Bytes MakeIcn(const IconSpec& spec)
    {
        const usize vertices = spec.Shapes[0].size();

        Bytes bytes;
        AppendU32(bytes, 0x00010000);
        AppendU32(bytes, static_cast<u32>(spec.Shapes.size()));
        AppendU32(bytes, spec.HasTexture ? 0x04 : 0x00);
        AppendU32(bytes, 0);
        AppendU32(bytes, static_cast<u32>(vertices));

        for (usize v = 0; v < vertices; v++) AppendVertex(bytes, spec, v);

        AppendU32(bytes, 1);
        AppendU32(bytes, spec.FrameLength);
        AppendFloat(bytes, spec.Speed);
        AppendU32(bytes, 0);
        AppendU32(bytes, static_cast<u32>(spec.Tracks.size()));

        for (const Track& track : spec.Tracks)
        {
            AppendU32(bytes, track.Shape);
            AppendU32(bytes, static_cast<u32>(track.Keys.size()));

            for (const Key& key : track.Keys)
            {
                AppendFloat(bytes, key.Time);
                AppendFloat(bytes, key.Value);
            }
        }

        if (spec.HasTexture)
        {
            for (usize i = 0; i < Storage::ICN_TEXTURE_PIXELS; i++) AppendU16(bytes, static_cast<u32>(i & 0x7FFF));
        }

        return bytes;
    }

    void PutFloat(Bytes& bytes, const usize at, const float value)
    {
        std::memcpy(bytes.data() + at, &value, sizeof(value));
    }

    // Light 0 is white-orange and has the direction -z of the file, to the viewer. Light 1 has the direction +z. Ambient
    // is 0.1.
    Bytes MakeIconSys()
    {
        Bytes bytes(Storage::ICON_SYS_SIZE, 0);
        std::memcpy(bytes.data(), "PS2D", 4);
        std::memcpy(bytes.data() + 260, "list.icn", 8);

        PutFloat(bytes, 80 + 8, -1.0f);
        PutFloat(bytes, 96 + 8, 1.0f);
        PutFloat(bytes, 128, 1.0f);
        PutFloat(bytes, 132, 0.5f);
        PutFloat(bytes, 136, 0.25f);
        PutFloat(bytes, 144, 1.0f);
        PutFloat(bytes, 148, 1.0f);
        PutFloat(bytes, 152, 1.0f);
        PutFloat(bytes, 176, 0.1f);
        PutFloat(bytes, 180, 0.1f);
        PutFloat(bytes, 184, 0.1f);
        return bytes;
    }

    // The packed icon and the bytes that it points into. The bytes need 16 byte alignment.
    struct PackedIcon
    {
        Storage::IconBytes Bytes;
        usize Size = 0;
        Storage::IconView View;
        Storage::IcnResult Parsed = Storage::IcnResult::OK;
    };

    Storage::IcnModel model;
    u16 texture[Storage::ICN_TEXTURE_PIXELS];

    void Pack(const IconSpec& spec, PackedIcon& packed)
    {
        const Bytes icn = MakeIcn(spec);
        const Bytes sysBytes = MakeIconSys();

        Storage::IconSys system;
        CHECK(Storage::ParseIconSys(std::span<const u8>(sysBytes), system) == Storage::IconSysResult::OK);

        packed.Parsed = Storage::ParseIcn(std::span<const u8>(icn), model, texture);
        CHECK(packed.Parsed == Storage::IcnResult::OK);
        packed.Bytes = Storage::IconBytes::Allocate(Storage::IconAssetSize(model));
        CHECK(static_cast<bool>(packed.Bytes));
        CHECK(Storage::PackIconAsset(model, system, texture, packed.Bytes.Span(), packed.Size));
        CHECK(packed.Size == packed.Bytes.Size());

        packed.View = Storage::ViewIconAsset(packed.Bytes.Span());
        CHECK(static_cast<bool>(packed.View));
    }

    IconSpec TriangleSpec()
    {
        IconSpec spec;
        spec.Shapes = {{{-1000, -1000, 0}, {1000, -1000, 0}, {0, 1000, 0}}};
        spec.NormalZ = -4096;
        spec.Colours = {{128, 128, 128, 128}, {255, 255, 255, 128}, {100, 0, 50, 128}};
        spec.Uvs = {{0, 0}, {4096, 0}, {2048, 4096}};
        return spec;
    }

    Ui::IconPlacement PlacementAt(const float turns, const float frames)
    {
        Ui::IconPlacement placement;
        placement.Shape = {20.0f, 100.0f};
        placement.Pose.Centre = {480 * Gs::SUBPIXELS, 270 * Gs::SUBPIXELS};
        placement.Pose.Turns = turns;
        placement.Frames = frames;
        return placement;
    }

    Ui::IconScratch scratch;
    Ui::IconMesh mesh;

    void TestSlotPool()
    {
        Core::SlotPool<3> pool;
        u32 evicted = 9;
        const auto none = [](const u32) { return false; };

        CHECK(pool.Acquire(10, 1, none, evicted) == 0 && evicted == 0);
        CHECK(pool.Acquire(11, 2, none, evicted) == 1 && evicted == 0);
        CHECK(pool.Acquire(12, 3, none, evicted) == 2 && evicted == 0);
        CHECK(!pool.HasFree());

        pool.Touch(0, 4);
        CHECK(pool.Acquire(13, 5, none, evicted) == 1 && evicted == 11);
        CHECK(pool.Find(13) == 1 && pool.Find(11) == Core::SlotPool<3>::NONE);

        const auto lockOldest = [](const u32 owner) { return owner == 12; };
        CHECK(pool.Acquire(14, 6, lockOldest, evicted) == 0 && evicted == 10);

        const auto lockAll = [](const u32) { return true; };
        CHECK(pool.Acquire(15, 7, lockAll, evicted) == Core::SlotPool<3>::NONE && evicted == 0);

        pool.Release(2);
        CHECK(pool.HasFree() && pool.Acquire(16, 8, lockAll, evicted) == 2);

        Core::SlotPool<4> grown(1);
        CHECK(grown.Usable() == 1 && grown.CanGrow());
        CHECK(grown.Acquire(1, 1, none, evicted) == 0);
        CHECK(!grown.HasFree() && grown.Acquire(2, 2, lockAll, evicted) == Core::SlotPool<4>::NONE);
        grown.Grow();
        CHECK(grown.HasFree() && grown.Acquire(2, 3, lockAll, evicted) == 1);
    }

    void TestTransform()
    {
        PackedIcon packed;
        Pack(TriangleSpec(), packed);

        CHECK(packed.View.Header->VertexCount == 3 && packed.View.Header->Orientation == 0);
        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        CHECK(mesh.TriangleCount == 1 && mesh.Source[0] == 0);

        const Gs::MeshVertex* const v = mesh.Vertices.get();
        CHECK(v[0].Position.X == 7386 && v[0].Position.Y == 3956);
        CHECK(v[1].Position.X == 7974 && v[1].Position.Y == 3956);
        CHECK(v[2].Position.X == 7680 && v[2].Position.Y == 4544);
        CHECK(scratch.Z[0] == 0.0f && scratch.Z[1] == 0.0f && scratch.Z[2] == 0.0f);
    }

    void TestAxes()
    {
        IconSpec spec;
        spec.Shapes = {{{-1000, -1000, 0}, {1000, -1000, 0}, {0, 1000, 0}, {0, 0, -1000}, {0, 0, 1000}, {0, 500, 500}}};

        PackedIcon packed;
        Pack(spec, packed);

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        CHECK(scratch.X[0] < scratch.X[1]);
        CHECK(scratch.Y[0] < scratch.Y[2]);
        CHECK(scratch.Z[3] > scratch.Z[4]);
    }

    void TestTurnOnly()
    {
        PackedIcon packed;
        Pack(TriangleSpec(), packed);

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        const i32 top = mesh.Vertices[0].Position.Y;
        const i32 bottom = mesh.Vertices[2].Position.Y;

        const float turns[3] = {0.125f, 0.5f, 0.875f};
        for (const float turn : turns)
        {
            CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(turn, 0.0f), scratch, mesh));
            CHECK(mesh.TriangleCount == 1);
            CHECK(mesh.Vertices[0].Position.Y == top && mesh.Vertices[1].Position.Y == top);
            CHECK(mesh.Vertices[2].Position.Y == bottom);
        }

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.5f, 0.0f), scratch, mesh));
        CHECK(mesh.Vertices[0].Position.X == 7974 && mesh.Vertices[1].Position.X == 7386);

        Ui::IconPlacement far = PlacementAt(0.125f, 0.0f);
        far.Shape.Perspective = 10000.0f;
        CHECK(Ui::BuildIconMesh(packed.View, far, scratch, mesh));
        const i32 farLeft = mesh.Vertices[0].Position.X;

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.125f, 0.0f), scratch, mesh));
        CHECK(mesh.Vertices[0].Position.X == farLeft);
    }

    void TestLighting()
    {
        PackedIcon packed;
        Pack(TriangleSpec(), packed);
        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));

        const Gs::MeshVertex* const v = mesh.Vertices.get();
        CHECK(v[0].Tint.R == 128);
        CHECK_NEAR(v[0].Tint.G, 77, 1);
        CHECK_NEAR(v[0].Tint.B, 45, 1);
        CHECK(v[1].Tint.R == 255);
        CHECK_NEAR(v[1].Tint.G, 153, 1);
        CHECK_NEAR(v[1].Tint.B, 89, 1);
        CHECK_NEAR(v[2].Tint.R, 100, 1);
        CHECK(v[2].Tint.G == 0);
        CHECK_NEAR(v[2].Tint.B, 18, 1);

        const u8 sources[3][3] = {{128, 128, 128}, {255, 255, 255}, {100, 0, 50}};
        for (usize i = 0; i < 3; i++)
        {
            CHECK(v[i].Tint.R <= sources[i][0] && v[i].Tint.G <= sources[i][1] && v[i].Tint.B <= sources[i][2]);
        }

        for (usize i = 0; i < 3; i++) CHECK(v[i].Tint.A == 128);

        Ui::IconPlacement faded = PlacementAt(0.0f, 0.0f);
        faded.Opacity = 0.5f;
        CHECK(Ui::BuildIconMesh(packed.View, faded, scratch, mesh));
        CHECK(mesh.Vertices[0].Tint.A == 64 && mesh.Vertices[0].Tint.R == v[0].Tint.R);
    }

    void TestTextureCoordinates()
    {
        PackedIcon packed;
        Pack(TriangleSpec(), packed);
        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));

        const Gs::MeshVertex* const v = mesh.Vertices.get();
        CHECK(v[0].U == 0 && v[0].V == 0);
        CHECK(v[1].U == 2048 && v[1].V == 0);
        CHECK(v[2].U == 1024 && v[2].V == 2048);

        IconSpec textured = TriangleSpec();
        textured.HasTexture = true;
        PackedIcon withTexture;
        Pack(textured, withTexture);

        CHECK(withTexture.View.Texture != nullptr);
        CHECK(withTexture.View.Texture[0] == 0 && withTexture.View.Texture[1000] == 1000);
        CHECK(reinterpret_cast<std::uintptr_t>(withTexture.View.Texture) % 16 == 0);
        CHECK(packed.View.Texture == nullptr);
    }

    // The four faces of a tetrahedron. Face `i` is opposite corner `i`. `reversed` swaps the winding.
    IconSpec TetrahedronSpec(const bool reversed)
    {
        const Point3 corner[4] = {{1000, 1000, 1000}, {1000, -1000, -1000}, {-1000, 1000, -1000}, {-1000, -1000, 1000}};
        const int outward[4][3] = {{1, 3, 2}, {0, 2, 3}, {0, 3, 1}, {0, 1, 2}};

        IconSpec spec;
        spec.Shapes.resize(1);

        for (const auto& face : outward)
        {
            spec.Shapes[0].push_back(corner[face[0]]);
            spec.Shapes[0].push_back(corner[face[reversed ? 2 : 1]]);
            spec.Shapes[0].push_back(corner[face[reversed ? 1 : 2]]);
        }

        return spec;
    }

    bool IsSource(const usize index)
    {
        for (usize i = 0; i < mesh.TriangleCount; i++)
        {
            if (mesh.Source[i] == index) return true;
        }

        return false;
    }

    void TestSolidCulling()
    {
        PackedIcon outward;
        PackedIcon reversed;
        Pack(TetrahedronSpec(false), outward);
        Pack(TetrahedronSpec(true), reversed);

        CHECK(outward.View.Header->Orientation == -1);
        CHECK(reversed.View.Header->Orientation == 1);

        CHECK(Ui::BuildIconMesh(outward.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        CHECK(mesh.TriangleCount == 2 && IsSource(0) && IsSource(3));

        CHECK(Ui::BuildIconMesh(reversed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        CHECK(mesh.TriangleCount == 2 && IsSource(0) && IsSource(3));

        CHECK(Ui::BuildIconMesh(outward.View, PlacementAt(0.5f, 0.0f), scratch, mesh));
        CHECK(mesh.TriangleCount == 2 && IsSource(1) && IsSource(2));
    }

    void TestOpenMesh()
    {
        IconSpec quad;
        quad.Shapes = {{{-1000, -1000, 0}, {1000, -1000, 0}, {1000, 1000, 0}, {-1000, -1000, 0}, {1000, 1000, 0}, {-1000, 1000, 0}}};

        PackedIcon packed;
        Pack(quad, packed);
        CHECK(packed.View.Header->Orientation == 0);

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh) && mesh.TriangleCount == 2);
        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.5f, 0.0f), scratch, mesh) && mesh.TriangleCount == 2);

        IconSpec doubled = TetrahedronSpec(false);
        doubled.Shapes[0].push_back({1, 2, 3});
        doubled.Shapes[0].push_back({4, 5, 6});
        doubled.Shapes[0].push_back({7, 8, 9});

        PackedIcon withExtra;
        Pack(doubled, withExtra);
        CHECK(withExtra.View.Header->Orientation == 0);
    }

    // A closed grid of quads on a box, with outward winding.
    IconSpec BoxSpec(const int cells)
    {
        IconSpec spec;
        spec.Shapes.resize(1);

        const auto corner = [cells](const int face, const int u, const int v) {
            const i16 a = static_cast<i16>(-1000 + 2000 * u / cells);
            const i16 b = static_cast<i16>(-1000 + 2000 * v / cells);
            const i16 s = face % 2 == 0 ? 1000 : -1000;
            const Point3 points[3] = {{s, a, b}, {b, s, a}, {a, b, s}};
            const Point3 flipped[3] = {{s, b, a}, {a, s, b}, {b, a, s}};
            return face % 2 == 0 ? points[face / 2] : flipped[face / 2];
        };

        for (int face = 0; face < 6; face++)
        {
            for (int u = 0; u < cells; u++)
            {
                for (int v = 0; v < cells; v++)
                {
                    const Point3 p00 = corner(face, u, v), p10 = corner(face, u + 1, v);
                    const Point3 p11 = corner(face, u + 1, v + 1), p01 = corner(face, u, v + 1);
                    spec.Shapes[0].insert(spec.Shapes[0].end(), {p00, p10, p11, p00, p11, p01});
                }
            }
        }

        return spec;
    }

    void TestNearlyClosedSolid()
    {
        PackedIcon closed;
        Pack(BoxSpec(4), closed);
        CHECK(closed.View.Header->Orientation != 0);

        IconSpec holed = BoxSpec(4);
        holed.Shapes[0].erase(holed.Shapes[0].begin(), holed.Shapes[0].begin() + 3);
        PackedIcon holedPacked;
        Pack(holed, holedPacked);
        CHECK(holedPacked.View.Header->Orientation == closed.View.Header->Orientation);

        IconSpec open = BoxSpec(1);
        open.Shapes[0].erase(open.Shapes[0].begin(), open.Shapes[0].begin() + 6);
        PackedIcon openPacked;
        Pack(open, openPacked);
        CHECK(openPacked.View.Header->Orientation == 0);

        IconSpec sheet;
        sheet.Shapes.resize(1);
        for (int u = 0; u < 16; u++)
        {
            for (int v = 0; v < 16; v++)
            {
                const auto at = [](const int a, const int b) {
                    return Point3{static_cast<i16>(-1000 + 125 * a), static_cast<i16>(-1000 + 125 * b), 0};
                };
                sheet.Shapes[0].insert(sheet.Shapes[0].end(),
                                       {at(u, v), at(u + 1, v), at(u + 1, v + 1), at(u, v), at(u + 1, v + 1), at(u, v + 1)});
            }
        }
        PackedIcon sheetPacked;
        Pack(sheet, sheetPacked);
        CHECK(sheetPacked.View.Header->Orientation == 0);

        IconSpec mixed = BoxSpec(4);
        std::swap(mixed.Shapes[0][4], mixed.Shapes[0][5]);
        PackedIcon mixedPacked;
        Pack(mixed, mixedPacked);
        CHECK(mixedPacked.View.Header->Orientation == 0);
    }

    void TestDepthOrder()
    {
        IconSpec spec;
        spec.Shapes = {{{-900, -900, 900}, {-100, -900, 900}, {-500, -100, 900}, {100, 100, -900}, {900, 100, -900}, {500, 900, -900}}};

        PackedIcon packed;
        Pack(spec, packed);

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        CHECK(mesh.TriangleCount == 2 && mesh.Source[0] == 0 && mesh.Source[1] == 1);

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.5f, 0.0f), scratch, mesh));
        CHECK(mesh.TriangleCount == 2 && mesh.Source[0] == 1 && mesh.Source[1] == 0);
    }

    IconSpec AnimatedSpec()
    {
        IconSpec spec;
        spec.Shapes = {{{-1000, -1000, 0}, {1000, -1000, 0}, {0, 1000, 0}}, {{0, -1000, 0}, {2000, -1000, 0}, {1000, 1000, 0}}};
        spec.FrameLength = 11;
        spec.Speed = 2.0f;
        spec.Tracks = {{0, {{1.0f, 1.0f}, {11.0f, 0.0f}}}, {1, {{1.0f, 0.0f}, {11.0f, 1.0f}}}};
        return spec;
    }

    void TestAnimation()
    {
        PackedIcon packed;
        Pack(AnimatedSpec(), packed);

        const Ui::ShapeWeights half = Ui::WeightsAt(packed.View, 3.0f);
        CHECK(half.Count == 2 && half.Shape[0] == 0 && half.Shape[1] == 1);
        CHECK_NEAR(half.Weight[0], 0.5, 1e-5);
        CHECK_NEAR(half.Weight[1], 0.5, 1e-5);

        const Ui::ShapeWeights later = Ui::WeightsAt(packed.View, 8.0f);
        CHECK_NEAR(later.Weight[0], 0.6, 1e-5);
        CHECK_NEAR(later.Weight[1], 0.4, 1e-5);

        const Ui::ShapeWeights start = Ui::WeightsAt(packed.View, 0.0f);
        CHECK(start.Count == 1 && start.Shape[0] == 0 && start.Weight[0] == 1.0f);

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 3.0f), scratch, mesh));
        CHECK_NEAR(mesh.Vertices[0].Position.X, 7449, 1);
        CHECK_NEAR(mesh.Vertices[1].Position.X, 7911, 1);
        CHECK_NEAR(mesh.Vertices[2].Position.X, 7680, 1);
        CHECK_NEAR(mesh.Vertices[0].Position.Y, 4082, 1);
        CHECK_NEAR(mesh.Vertices[2].Position.Y, 4544, 1);

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 8.0f), scratch, mesh));
        CHECK_NEAR(mesh.Vertices[0].Position.X, 7426, 1);
        CHECK_NEAR(mesh.Vertices[2].Position.X, 7656, 1);

        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        CHECK_NEAR(mesh.Vertices[0].Position.X, 7334, 1);
        CHECK_NEAR(mesh.Vertices[2].Position.X, 7565, 1);
    }

    void TestOutsideFrame()
    {
        PackedIcon packed;
        Pack(TriangleSpec(), packed);

        Ui::IconPlacement placement = PlacementAt(0.0f, 0.0f);
        placement.Pose.Centre.X = -20 * Gs::SUBPIXELS;

        CHECK(!Ui::BuildIconMesh(packed.View, placement, scratch, mesh));
        CHECK(mesh.TriangleCount == 0);
    }

    // `triangles` small triangles side by side that do not touch.
    IconSpec ManyTrianglesSpec(const u32 triangles)
    {
        IconSpec spec;
        spec.Shapes.resize(1);

        for (u32 t = 0; t < triangles; t++)
        {
            const i16 x = static_cast<i16>(-1000 + static_cast<i32>(t % 64) * 30);
            const i16 y = static_cast<i16>(-1000 + static_cast<i32>(t / 64) * 30);

            spec.Shapes[0].push_back({x, y, 0});
            spec.Shapes[0].push_back({static_cast<i16>(x + 20), y, 0});
            spec.Shapes[0].push_back({x, static_cast<i16>(y + 20), 0});
        }

        return spec;
    }

    void TestLargeIcon()
    {
        const u32 limit = Storage::ICN_MAX_VERTICES;

        PackedIcon packed;
        Pack(ManyTrianglesSpec(limit / 3), packed);

        CHECK(packed.View.Header->VertexCount == limit);
        CHECK(Ui::BuildIconMesh(packed.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        CHECK(mesh.TriangleCount == limit / 3 && scratch.Capacity >= limit && mesh.Capacity >= limit / 3);

        PackedIcon small;
        Pack(TriangleSpec(), small);
        CHECK(Ui::BuildIconMesh(small.View, PlacementAt(0.0f, 0.0f), scratch, mesh));
        CHECK(mesh.TriangleCount == 1 && scratch.Capacity >= limit);

        Storage::IconAssetHeader header;
        std::memcpy(&header, packed.Bytes.Data(), sizeof(header));
        header.VertexCount = limit + 3;
        std::memcpy(packed.Bytes.Data(), &header, sizeof(header));
        CHECK(!Storage::ViewIconAsset(packed.Bytes.Span()));

        const Bytes tooMany = MakeIcn(ManyTrianglesSpec(limit / 3 + 1));
        CHECK(Storage::ParseIcn(std::span<const u8>(tooMany), model, texture) == Storage::IcnResult::TOO_MANY_VERTICES);
    }

    void TestAssetValidation()
    {
        PackedIcon packed;
        Pack(TetrahedronSpec(false), packed);

        Storage::IconAssetHeader header;
        std::memcpy(&header, packed.Bytes.Data(), sizeof(header));
        header.Orientation = 2;
        std::memcpy(packed.Bytes.Data(), &header, sizeof(header));

        CHECK(!Storage::ViewIconAsset(packed.Bytes.Span()));
    }
}

int main()
{
    TestSlotPool();
    TestTransform();
    TestAxes();
    TestTurnOnly();
    TestLighting();
    TestTextureCoordinates();
    TestSolidCulling();
    TestOpenMesh();
    TestNearlyClosedSolid();
    TestDepthOrder();
    TestAnimation();
    TestOutsideFrame();
    TestAssetValidation();
    TestLargeIcon();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
