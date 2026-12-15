#include "Storage/IconAsset.h"

#include "Core/Sort.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>

namespace Storage
{
    namespace
    {
        constexpr float FILE_UNITS_PER_UNIT = 4096.0f;

        // The file y axis points down, as in the view. The file z axis points away from the viewer.
        constexpr float AXIS_SIGNS[3] = {1.0f, 1.0f, -1.0f};

        usize Aligned(const usize value)
        {
            return (value + ICON_ASSET_ALIGNMENT - 1) & ~(ICON_ASSET_ALIGNMENT - 1);
        }

        struct Layout
        {
            usize PositionsAt = 0;
            usize NormalsAt = 0;
            usize UvsAt = 0;
            usize ColoursAt = 0;
            usize TracksAt = 0;
            usize KeysAt = 0;
            usize TextureAt = 0;
            usize Size = 0;
        };

        Layout LayoutOf(const IcnModel& model)
        {
            Layout layout;
            usize at = Aligned(sizeof(IconAssetHeader));

            layout.PositionsAt = at;
            at = Aligned(at + sizeof(IconVec) * model.ShapeCount * model.VertexCount);
            layout.NormalsAt = at;
            at = Aligned(at + sizeof(IconVec) * model.VertexCount);
            layout.UvsAt = at;
            at = Aligned(at + sizeof(IcnUv) * model.VertexCount);
            layout.ColoursAt = at;
            at = Aligned(at + sizeof(IcnColour) * model.VertexCount);
            layout.TracksAt = at;
            at = Aligned(at + sizeof(IconTrack) * model.FrameCount);
            layout.KeysAt = at;
            at = Aligned(at + sizeof(IcnKey) * model.KeyCount);
            layout.TextureAt = at;
            layout.Size = Aligned(at + (model.HasTexture ? ICN_TEXTURE_PIXELS * 2 : 0));

            return layout;
        }

        struct Bounds
        {
            float Centre[3] = {};
            float Radius = 0.0f;
            float Bottom = 0.0f;
        };

        // The sphere around the centre of the box of all vertices of all shapes, in file units on the view axes.
        Bounds BoundsOf(const IcnModel& model)
        {
            float low[3] = {1e30f, 1e30f, 1e30f};
            float high[3] = {-1e30f, -1e30f, -1e30f};

            for (u32 s = 0; s < model.ShapeCount; s++)
            {
                for (u32 v = 0; v < model.VertexCount; v++)
                {
                    const IcnPosition& position = model.PositionAt(s, v);
                    const float values[3] = {static_cast<float>(position.X) * AXIS_SIGNS[0],
                                             static_cast<float>(position.Y) * AXIS_SIGNS[1],
                                             static_cast<float>(position.Z) * AXIS_SIGNS[2]};

                    for (usize axis = 0; axis < 3; axis++)
                    {
                        low[axis] = std::min(low[axis], values[axis]);
                        high[axis] = std::max(high[axis], values[axis]);
                    }
                }
            }

            Bounds bounds;
            for (usize axis = 0; axis < 3; axis++) bounds.Centre[axis] = (low[axis] + high[axis]) * 0.5f;

            for (u32 s = 0; s < model.ShapeCount; s++)
            {
                for (u32 v = 0; v < model.VertexCount; v++)
                {
                    const IcnPosition& position = model.PositionAt(s, v);
                    const float x = static_cast<float>(position.X) * AXIS_SIGNS[0] - bounds.Centre[0];
                    const float y = static_cast<float>(position.Y) * AXIS_SIGNS[1] - bounds.Centre[1];
                    const float z = static_cast<float>(position.Z) * AXIS_SIGNS[2] - bounds.Centre[2];

                    bounds.Radius = std::max(bounds.Radius, std::sqrt(x * x + y * y + z * z));
                }
            }

            bounds.Bottom = high[1] - bounds.Centre[1];
            return bounds;
        }

        constexpr float MIN_SOLID_VOLUME = 1e-6f;

        // The three signed 16-bit coordinates of a position as one number.
        u64 PositionKey(const IcnPosition& position)
        {
            return static_cast<u64>(static_cast<u16>(position.X)) << 32 | static_cast<u64>(static_cast<u16>(position.Y)) << 16 |
                   static_cast<u16>(position.Z);
        }

        // An edge between two positions. `Direction` is 1 if the triangle goes from `Low` to `High`, else -1.
        struct Edge
        {
            u64 Low;
            u64 High;
            i32 Direction;
        };

        bool EdgeComesBefore(const Edge& left, const Edge& right)
        {
            return left.Low != right.Low ? left.Low < right.Low : left.High < right.High;
        }

        usize CollectEdges(const IcnModel& model, Edge* const edges)
        {
            usize count = 0;

            for (u32 v = 0; v < model.VertexCount; v += 3)
            {
                for (u32 k = 0; k < 3; k++)
                {
                    const u64 from = PositionKey(model.PositionAt(0, v + k));
                    const u64 to = PositionKey(model.PositionAt(0, v + (k + 1) % 3));

                    if (from == to) continue;

                    edges[count++] = from < to ? Edge{from, to, 1} : Edge{to, from, -1};
                }
            }

            return count;
        }

        // A solid may have open edges, at most one directed edge in `MAX_OPEN_EDGE_SHARE`.
        constexpr usize MAX_OPEN_EDGE_SHARE = 24;

        // True if each shared edge belongs to two triangles that go along it in opposite directions, and few edges
        // are open.
        bool IsNearlyClosedSolid(const IcnModel& model)
        {
            const std::unique_ptr<Edge[]> edgeStorage(new (std::nothrow) Edge[model.VertexCount]);
            if (!edgeStorage) return false;

            Edge* const edges = edgeStorage.get();
            const usize count = CollectEdges(model, edges);
            Core::Sort(edges, count, EdgeComesBefore);

            usize openCount = 0;
            usize at = 0;
            while (at < count)
            {
                const bool isShared =
                    at + 1 < count && edges[at].Low == edges[at + 1].Low && edges[at].High == edges[at + 1].High;
                if (!isShared)
                {
                    openCount++;
                    at++;
                    continue;
                }

                if (edges[at].Direction == edges[at + 1].Direction) return false;

                const bool isTriple = at + 2 < count && edges[at + 2].Low == edges[at].Low && edges[at + 2].High == edges[at].High;
                if (isTriple) return false;

                at += 2;
            }

            return count > 0 && openCount * MAX_OPEN_EDGE_SHARE <= count;
        }

        // Six times the volume of the triangles, in the unit space of the header. The sign tells which way the corners go.
        float SixVolumes(const IcnModel& model, const IconAssetHeader& header)
        {
            float volume = 0.0f;

            for (u32 v = 0; v < model.VertexCount; v += 3)
            {
                float corner[3][3];
                for (u32 k = 0; k < 3; k++)
                {
                    const IcnPosition& position = model.PositionAt(0, v + k);
                    const float values[3] = {static_cast<float>(position.X), static_cast<float>(position.Y),
                                             static_cast<float>(position.Z)};

                    for (usize axis = 0; axis < 3; axis++)
                    {
                        corner[k][axis] = values[axis] * header.PositionScale[axis] + header.PositionOffset[axis];
                    }
                }

                const float crossX = corner[1][1] * corner[2][2] - corner[1][2] * corner[2][1];
                const float crossY = corner[1][2] * corner[2][0] - corner[1][0] * corner[2][2];
                const float crossZ = corner[1][0] * corner[2][1] - corner[1][1] * corner[2][0];

                volume += corner[0][0] * crossX + corner[0][1] * crossY + corner[0][2] * crossZ;
            }

            return volume;
        }

        i32 OrientationOf(const IcnModel& model, const IconAssetHeader& header)
        {
            if (!IsNearlyClosedSolid(model)) return 0;

            const float volume = SixVolumes(model, header);
            if (std::fabs(volume) < MIN_SOLID_VOLUME) return 0;

            return volume > 0.0f ? 1 : -1;
        }

        void FillHeader(const IcnModel& model, const IconSys& system, const Layout& layout, IconAssetHeader& header)
        {
            const Bounds bounds = BoundsOf(model);
            const float inverseRadius = bounds.Radius > 0.0f ? 1.0f / bounds.Radius : 1.0f;

            header.VertexCount = model.VertexCount;
            header.ShapeCount = model.ShapeCount;
            header.TrackCount = model.FrameCount;
            header.KeyCount = model.KeyCount;
            header.HasTexture = model.HasTexture ? 1 : 0;
            header.FrameLength = static_cast<float>(model.FrameLength);
            header.AnimationSpeed = model.AnimationSpeed;
            header.PlayOffset = static_cast<float>(model.PlayOffset);

            for (usize axis = 0; axis < 3; axis++)
            {
                header.PositionScale[axis] = AXIS_SIGNS[axis] * inverseRadius;
                header.PositionOffset[axis] = -bounds.Centre[axis] * inverseRadius;
                header.NormalScale[axis] = AXIS_SIGNS[axis] / FILE_UNITS_PER_UNIT;
                header.Ambient[axis] = system.Ambient[axis];

                for (usize light = 0; light < 3; light++)
                {
                    header.LightDirection[light][axis] = system.LightDirection[light][axis] * AXIS_SIGNS[axis];
                    header.LightColour[light][axis] = system.LightColour[light][axis];
                }
            }

            header.Orientation = OrientationOf(model, header);
            header.Bottom = std::clamp(bounds.Bottom * inverseRadius, 0.0f, 1.0f);

            header.PositionsAt = static_cast<u32>(layout.PositionsAt);
            header.NormalsAt = static_cast<u32>(layout.NormalsAt);
            header.UvsAt = static_cast<u32>(layout.UvsAt);
            header.ColoursAt = static_cast<u32>(layout.ColoursAt);
            header.TracksAt = static_cast<u32>(layout.TracksAt);
            header.KeysAt = static_cast<u32>(layout.KeysAt);
            header.TextureAt = static_cast<u32>(layout.TextureAt);
            header.Size = static_cast<u32>(layout.Size);
        }

        void WriteVertices(const IcnModel& model, u8* const out, const Layout& layout)
        {
            IconVec* const positions = reinterpret_cast<IconVec*>(out + layout.PositionsAt);
            IconVec* const normals = reinterpret_cast<IconVec*>(out + layout.NormalsAt);

            for (u32 s = 0; s < model.ShapeCount; s++)
            {
                for (u32 v = 0; v < model.VertexCount; v++)
                {
                    const IcnPosition& position = model.PositionAt(s, v);

                    positions[s * model.VertexCount + v] = {position.X, position.Y, position.Z};
                }
            }

            for (u32 v = 0; v < model.VertexCount; v++)
            {
                normals[v] = {model.Normals[v].X, model.Normals[v].Y, model.Normals[v].Z};
            }

            std::memcpy(out + layout.UvsAt, model.Uvs.get(), sizeof(IcnUv) * model.VertexCount);
            std::memcpy(out + layout.ColoursAt, model.Colours.get(), sizeof(IcnColour) * model.VertexCount);
        }

        void WriteAnimation(const IcnModel& model, u8* const out, const Layout& layout)
        {
            IconTrack* const tracks = reinterpret_cast<IconTrack*>(out + layout.TracksAt);

            for (u32 f = 0; f < model.FrameCount; f++)
            {
                const IcnFrame& frame = model.Frames[f];

                tracks[f] = {static_cast<u16>(frame.ShapeIndex), static_cast<u16>(frame.FirstKey),
                             static_cast<u16>(frame.KeyCount), 0};
            }

            std::memcpy(out + layout.KeysAt, model.Keys, sizeof(IcnKey) * model.KeyCount);
        }

        bool IsInside(const usize at, const usize count, const usize elementSize, const usize size)
        {
            return at <= size && count <= (size - at) / elementSize;
        }
    }

    IconBytes IconBytes::Allocate(const usize size)
    {
        IconBytes bytes;
        bytes._owner.reset(new (std::nothrow) u8[size + ICON_ASSET_ALIGNMENT - 1]);
        if (!bytes._owner) return bytes;

        const std::uintptr_t address = reinterpret_cast<std::uintptr_t>(bytes._owner.get());
        bytes._data = bytes._owner.get() + (Aligned(address) - address);
        bytes._size = size;
        return bytes;
    }

    usize IconAssetSize(const IcnModel& model)
    {
        return LayoutOf(model).Size;
    }

    bool PackIconAsset(const IcnModel& model, const IconSys& system, const std::span<const u16> texture,
                       const std::span<u8> out, usize& size)
    {
        const Layout layout = LayoutOf(model);

        if (layout.Size > out.size()) return false;
        if (reinterpret_cast<std::uintptr_t>(out.data()) % ICON_ASSET_ALIGNMENT != 0) return false;
        if (model.HasTexture && texture.size() < ICN_TEXTURE_PIXELS) return false;

        std::memset(out.data(), 0, layout.Size);

        IconAssetHeader header = {};
        FillHeader(model, system, layout, header);
        std::memcpy(out.data(), &header, sizeof(header));

        WriteVertices(model, out.data(), layout);
        WriteAnimation(model, out.data(), layout);

        if (model.HasTexture) std::memcpy(out.data() + layout.TextureAt, texture.data(), ICN_TEXTURE_PIXELS * 2);

        size = layout.Size;
        return true;
    }

    IconView ViewIconAsset(const std::span<const u8> bytes)
    {
        if (bytes.size() < sizeof(IconAssetHeader)) return {};
        if (reinterpret_cast<std::uintptr_t>(bytes.data()) % ICON_ASSET_ALIGNMENT != 0) return {};

        const IconAssetHeader* const header = reinterpret_cast<const IconAssetHeader*>(bytes.data());
        const usize size = bytes.size();
        const usize vertices = header->VertexCount;
        const usize textureCount = header->HasTexture ? ICN_TEXTURE_PIXELS : 0;

        if (header->Size > size || vertices == 0 || vertices > ICN_MAX_VERTICES) return {};
        if (header->ShapeCount == 0 || header->ShapeCount > ICN_MAX_SHAPES) return {};
        if (header->TrackCount > ICN_MAX_FRAMES || header->KeyCount > ICN_MAX_KEYS) return {};
        if (header->Orientation < -1 || header->Orientation > 1) return {};
        if (!(header->Bottom >= 0.0f && header->Bottom <= 1.0f)) return {};

        const bool isInside = IsInside(header->PositionsAt, vertices * header->ShapeCount, sizeof(IconVec), size) &&
                              IsInside(header->NormalsAt, vertices, sizeof(IconVec), size) &&
                              IsInside(header->UvsAt, vertices, sizeof(IcnUv), size) &&
                              IsInside(header->ColoursAt, vertices, sizeof(IcnColour), size) &&
                              IsInside(header->TracksAt, header->TrackCount, sizeof(IconTrack), size) &&
                              IsInside(header->KeysAt, header->KeyCount, sizeof(IcnKey), size) &&
                              IsInside(header->TextureAt, textureCount, sizeof(u16), size);
        if (!isInside) return {};

        for (u32 t = 0; t < header->TrackCount; t++)
        {
            const IconTrack& track = reinterpret_cast<const IconTrack*>(bytes.data() + header->TracksAt)[t];
            const bool isValid = track.Shape < header->ShapeCount && track.FirstKey + track.KeyCount <= header->KeyCount;

            if (!isValid) return {};
        }

        IconView view;
        view.Header = header;
        view.Positions = reinterpret_cast<const IconVec*>(bytes.data() + header->PositionsAt);
        view.Normals = reinterpret_cast<const IconVec*>(bytes.data() + header->NormalsAt);
        view.Uvs = reinterpret_cast<const IcnUv*>(bytes.data() + header->UvsAt);
        view.Colours = reinterpret_cast<const IcnColour*>(bytes.data() + header->ColoursAt);
        view.Tracks = reinterpret_cast<const IconTrack*>(bytes.data() + header->TracksAt);
        view.Keys = reinterpret_cast<const IcnKey*>(bytes.data() + header->KeysAt);
        view.Texture = header->HasTexture ? reinterpret_cast<const u16*>(bytes.data() + header->TextureAt) : nullptr;

        return view;
    }
}
