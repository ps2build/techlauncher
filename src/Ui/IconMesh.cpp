#include "Ui/IconMesh.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace Ui
{
    namespace
    {
        constexpr float MIN_WEIGHT = 1e-4f;
        constexpr float MIN_DEPTH_GAP = 1.0f;
        constexpr float COLOUR_MAXIMUM = 255.0f;
        constexpr float ALPHA_OPAQUE = 128.0f;

        // The file has texture coordinates with 4096 for the whole texture. The GS has 16 steps for each texel.
        constexpr float UV_TO_FINE = static_cast<float>(Storage::ICN_TEXTURE_SIDE) * 16.0f / 4096.0f;
        constexpr float UV_MAXIMUM = 16383.0f;

        constexpr usize DEPTH_BINS = 256;

        float At(const Vec3& vector, const usize axis)
        {
            return axis == 0 ? vector.X : axis == 1 ? vector.Y : vector.Z;
        }

        i32 RoundToInt(const float value)
        {
            return static_cast<i32>(value >= 0.0f ? value + 0.5f : value - 0.5f);
        }

        float KeyedWeight(const Storage::IconView& icon, const Storage::IconTrack& track, const float time)
        {
            if (track.KeyCount == 0) return 0.0f;

            const Storage::IcnKey* const keys = icon.Keys + track.FirstKey;
            if (time <= keys[0].Time) return keys[0].Value;

            for (usize i = 1; i < track.KeyCount; i++)
            {
                if (time > keys[i].Time) continue;

                const float span = keys[i].Time - keys[i - 1].Time;
                if (span <= 0.0f) return keys[i].Value;

                const float part = (time - keys[i - 1].Time) / span;
                return keys[i - 1].Value + (keys[i].Value - keys[i - 1].Value) * part;
            }

            return keys[track.KeyCount - 1].Value;
        }

        float ClockTime(const Storage::IconAssetHeader& header, const float frames)
        {
            if (header.FrameLength < 1.0f) return 0.0f;

            const float time = std::fmod(header.PlayOffset + frames * header.AnimationSpeed, header.FrameLength);

            return time < 0.0f ? time + header.FrameLength : time;
        }

        // The icon turned to the view: `view = Matrix * (file position, blended) + Offset`.
        struct Transform
        {
            float Matrix[3][3];
            float Offset[3];

            // The cosine of a light and a normal is the sum of these values times the file normal.
            float LightOnNormal[3][3];

            // The view depth of one file normal unit along each file axis.
            float NormalDepth[3];

            float Centre[2];
            float Perspective;
            float ScaleBase;
        };

        Transform MakeTransform(const Storage::IconAssetHeader& header, const IconPlacement& placement)
        {
            const CubeBasis basis = MakeBasis(placement.Shape, placement.Pose);
            const float radius = placement.Shape.HalfEdge * ICON_RADIUS_PER_HALF_EDGE;
            const Vec3 axes[3] = {basis.AxisX, basis.AxisY, basis.AxisZ};

            Transform transform = {};
            for (usize row = 0; row < 3; row++)
            {
                transform.Offset[row] = At(basis.Shift, row);

                for (usize column = 0; column < 3; column++)
                {
                    const float axis = At(axes[column], row) * radius;

                    transform.Matrix[row][column] = axis * header.PositionScale[column];
                    transform.Offset[row] += axis * header.PositionOffset[column];
                }
            }

            for (usize column = 0; column < 3; column++)
            {
                transform.NormalDepth[column] = header.NormalScale[column] * axes[column].Z;

                for (usize light = 0; light < 3; light++)
                {
                    float along = 0.0f;
                    for (usize row = 0; row < 3; row++) along += At(axes[column], row) * header.LightDirection[light][row];

                    transform.LightOnNormal[light][column] = header.NormalScale[column] * along;
                }
            }

            const float fine = static_cast<float>(Gs::SUBPIXELS);

            transform.Centre[0] = static_cast<float>(placement.Pose.Centre.X);
            transform.Centre[1] = static_cast<float>(placement.Pose.Centre.Y);
            transform.Perspective = placement.Shape.Perspective;
            transform.ScaleBase = placement.Pose.Scale * placement.Shape.Perspective * fine;
            return transform;
        }

        // Fills `X`, `Y` and `Z` of the scratch. Returns false if a vertex is not in the frame.
        bool ProjectVertices(const Storage::IconView& icon, const Transform& transform, const ShapeWeights& weights,
                             IconScratch& scratch)
        {
            const float fine = static_cast<float>(Gs::SUBPIXELS);
            const float maxX = static_cast<float>(Gs::FRAME_WIDTH) * fine;
            const float maxY = static_cast<float>(Gs::FRAME_HEIGHT) * fine;
            const u32 count = icon.Header->VertexCount;
            const float(&m)[3][3] = transform.Matrix;

            bool isInside = true;
            for (u32 v = 0; v < count; v++)
            {
                float blended[3] = {};
                for (u32 k = 0; k < weights.Count; k++)
                {
                    const Storage::IconVec& position = icon.Positions[weights.Shape[k] * count + v];
                    const float weight = weights.Weight[k];

                    blended[0] += weight * static_cast<float>(position.X);
                    blended[1] += weight * static_cast<float>(position.Y);
                    blended[2] += weight * static_cast<float>(position.Z);
                }

                const float x = m[0][0] * blended[0] + m[0][1] * blended[1] + m[0][2] * blended[2] + transform.Offset[0];
                const float y = m[1][0] * blended[0] + m[1][1] * blended[1] + m[1][2] * blended[2] + transform.Offset[1];
                const float z = m[2][0] * blended[0] + m[2][1] * blended[1] + m[2][2] * blended[2] + transform.Offset[2];

                const float distance = transform.Perspective - z;
                if (distance < MIN_DEPTH_GAP) return false;

                const float scale = transform.ScaleBase / distance;

                scratch.X[v] = transform.Centre[0] + x * scale;
                scratch.Y[v] = transform.Centre[1] + y * scale;
                scratch.Z[v] = z;

                isInside = isInside && scratch.X[v] >= 0.0f && scratch.X[v] < maxX && scratch.Y[v] >= 0.0f && scratch.Y[v] < maxY;
            }

            return isInside;
        }

        // Twice the area of the triangle on the screen. The y axis points down.
        float ScreenArea(const IconScratch& scratch, const u32 first)
        {
            const u32 b = first + 1;
            const u32 c = first + 2;

            return (scratch.X[b] - scratch.X[first]) * (scratch.Y[c] - scratch.Y[first]) -
                   (scratch.X[c] - scratch.X[first]) * (scratch.Y[b] - scratch.Y[first]);
        }

        // Stores the triangles to draw in `Selected`, with the depth bin of each, and returns how many.
        usize SelectTriangles(const Storage::IconView& icon, const Transform& transform, const float radius, IconScratch& scratch)
        {
            const float orientation = static_cast<float>(icon.Header->Orientation);
            const float nearest = transform.Offset[2] + radius;
            const float farthest = transform.Offset[2] - radius;
            const float binScale = static_cast<float>(DEPTH_BINS) / (3.0f * (nearest - farthest));
            const u32 triangles = icon.Header->VertexCount / 3;

            usize selected = 0;

            for (u32 t = 0; t < triangles; t++)
            {
                const float area = ScreenArea(scratch, t * 3);
                const bool isDrawn = orientation == 0.0f ? area != 0.0f : area * orientation > 0.0f;
                if (!isDrawn) continue;

                const float depth = scratch.Z[t * 3] + scratch.Z[t * 3 + 1] + scratch.Z[t * 3 + 2] - 3.0f * farthest;
                const i32 bin = std::clamp(static_cast<i32>(depth * binScale), 0, static_cast<i32>(DEPTH_BINS) - 1);

                scratch.Selected[selected] = static_cast<u16>(t);
                scratch.Bin[selected] = static_cast<u8>(bin);
                selected++;
            }

            return selected;
        }

        // `starts[bin]` is the place of the first triangle of the bin when the triangles go from far to near.
        void BinStarts(const IconScratch& scratch, const usize selected, usize (&starts)[DEPTH_BINS])
        {
            std::fill(starts, starts + DEPTH_BINS, usize{0});

            for (usize i = 0; i < selected; i++)
            {
                if (scratch.Bin[i] + 1u < DEPTH_BINS) starts[scratch.Bin[i] + 1]++;
            }

            for (usize bin = 1; bin < DEPTH_BINS; bin++) starts[bin] += starts[bin - 1];
        }

        u8 ToChannel(const float value)
        {
            return static_cast<u8>(std::min(value, COLOUR_MAXIMUM) + 0.5f);
        }

        u16 ToFineTexel(const i16 coordinate)
        {
            return static_cast<u16>(std::clamp(static_cast<float>(coordinate) * UV_TO_FINE, 0.0f, UV_MAXIMUM));
        }

        void LightVertex(const Storage::IconView& icon, const Transform& transform, const IconScratch& scratch, const u32 v,
                         const u8 alpha, Gs::MeshVertex& out)
        {
            const Storage::IconAssetHeader& header = *icon.Header;
            const Storage::IconVec& normal = icon.Normals[v];
            const float nx = static_cast<float>(normal.X);
            const float ny = static_cast<float>(normal.Y);
            const float nz = static_cast<float>(normal.Z);

            const float depth = transform.NormalDepth[0] * nx + transform.NormalDepth[1] * ny + transform.NormalDepth[2] * nz;
            const float side = header.Orientation == 0 && depth < 0.0f ? -1.0f : 1.0f;

            float lit[3] = {header.Ambient[0], header.Ambient[1], header.Ambient[2]};
            for (usize light = 0; light < 3; light++)
            {
                const float(&on)[3] = transform.LightOnNormal[light];
                const float cosine = side * (on[0] * nx + on[1] * ny + on[2] * nz);
                if (cosine <= 0.0f) continue;

                lit[0] += cosine * header.LightColour[light][0];
                lit[1] += cosine * header.LightColour[light][1];
                lit[2] += cosine * header.LightColour[light][2];
            }

            const Storage::IcnColour& colour = icon.Colours[v];
            const Storage::IcnUv& uv = icon.Uvs[v];

            out.Position = {RoundToInt(scratch.X[v]), RoundToInt(scratch.Y[v])};
            out.U = ToFineTexel(uv.U);
            out.V = ToFineTexel(uv.V);
            out.Tint = {ToChannel(static_cast<float>(colour.R) * lit[0]), ToChannel(static_cast<float>(colour.G) * lit[1]),
                        ToChannel(static_cast<float>(colour.B) * lit[2]), alpha};
        }

        void EmitTriangles(const Storage::IconView& icon, const Transform& transform, const IconPlacement& placement,
                           const IconScratch& scratch, const usize selected, usize (&next)[DEPTH_BINS],
                           IconMesh& mesh)
        {
            const float opacity = std::clamp(placement.Opacity, 0.0f, 1.0f);
            const u8 alpha = static_cast<u8>(opacity * ALPHA_OPAQUE + 0.5f);

            for (usize i = 0; i < selected; i++)
            {
                const u32 triangle = scratch.Selected[i];
                const usize place = next[scratch.Bin[i]]++;

                mesh.Source[place] = static_cast<u16>(triangle);
                for (u32 k = 0; k < 3; k++) LightVertex(icon, transform, scratch, triangle * 3 + k, alpha, mesh.Vertices[place * 3 + k]);
            }

            mesh.TriangleCount = selected;
        }
    }

    ShapeWeights WeightsAt(const Storage::IconView& icon, const float frames)
    {
        const Storage::IconAssetHeader& header = *icon.Header;

        if (header.ShapeCount == 1)
        {
            ShapeWeights single;
            single.Count = 1;
            single.Weight[0] = 1.0f;
            return single;
        }

        float sums[Storage::ICN_MAX_SHAPES] = {};
        const float time = ClockTime(header, frames);

        for (u32 t = 0; t < header.TrackCount; t++)
        {
            sums[icon.Tracks[t].Shape] += KeyedWeight(icon, icon.Tracks[t], time);
        }

        ShapeWeights weights;
        for (u32 s = 0; s < header.ShapeCount; s++)
        {
            if (std::fabs(sums[s]) < MIN_WEIGHT) continue;

            weights.Shape[weights.Count] = static_cast<u8>(s);
            weights.Weight[weights.Count] = sums[s];
            weights.Count++;
        }

        if (weights.Count == 0)
        {
            weights.Shape[0] = 0;
            weights.Weight[0] = 1.0f;
            weights.Count = 1;
        }

        return weights;
    }

    bool IconMesh::Reserve(const usize triangles)
    {
        if (triangles <= Capacity) return true;

        std::unique_ptr<Gs::MeshVertex[]> vertices(new (std::nothrow) Gs::MeshVertex[triangles * 3]);
        std::unique_ptr<u16[]> source(new (std::nothrow) u16[triangles]);
        if (!vertices || !source) return false;

        Vertices = std::move(vertices);
        Source = std::move(source);
        Capacity = triangles;
        return true;
    }

    bool IconScratch::Reserve(const usize vertices)
    {
        if (vertices <= Capacity) return true;

        const usize triangles = vertices / 3;
        std::unique_ptr<float[]> x(new (std::nothrow) float[vertices]);
        std::unique_ptr<float[]> y(new (std::nothrow) float[vertices]);
        std::unique_ptr<float[]> z(new (std::nothrow) float[vertices]);
        std::unique_ptr<u16[]> selected(new (std::nothrow) u16[triangles]);
        std::unique_ptr<u8[]> bin(new (std::nothrow) u8[triangles]);
        if (!x || !y || !z || !selected || !bin) return false;

        X = std::move(x);
        Y = std::move(y);
        Z = std::move(z);
        Selected = std::move(selected);
        Bin = std::move(bin);
        Capacity = vertices;
        return true;
    }

    bool BuildIconMesh(const Storage::IconView& icon, const IconPlacement& placement, IconScratch& scratch, IconMesh& mesh)
    {
        mesh.TriangleCount = 0;

        const u32 vertices = icon.Header->VertexCount;
        if (!scratch.Reserve(vertices) || !mesh.Reserve(vertices / 3)) return false;

        const Transform transform = MakeTransform(*icon.Header, placement);
        const ShapeWeights weights = WeightsAt(icon, placement.Frames);

        if (!ProjectVertices(icon, transform, weights, scratch)) return false;

        const float radius = placement.Shape.HalfEdge * ICON_RADIUS_PER_HALF_EDGE;
        const usize selected = SelectTriangles(icon, transform, radius, scratch);

        usize next[DEPTH_BINS];
        BinStarts(scratch, selected, next);

        EmitTriangles(icon, transform, placement, scratch, selected, next, mesh);
        return true;
    }
}
