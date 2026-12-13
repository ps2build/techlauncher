#pragma once

#include "Core/Types.h"
#include "Gs/DrawList.h"
#include "Storage/IcnModel.h"
#include "Storage/IconAsset.h"
#include "Ui/CubeView.h"

#include <memory>

namespace Ui
{
    // The unit sphere of an icon has this many half edges of the cube that the icon replaces as its radius.
    inline constexpr float ICON_RADIUS_PER_HALF_EDGE = 1.3f;

    // The lowest point of an icon is this many half edges below the centre of the cube, near the far corner of the
    // base of the cube.
    inline constexpr float ICON_REST_PER_HALF_EDGE = 0.7f;

    // The number of animation frames in one second of the animation clock. The frame counter of the program runs at this
    // rate.
    inline constexpr float ICON_CLOCK_RATE = 60.0f;

    struct IconPlacement
    {
        // The pose of the cube that the icon replaces. The pose must not be mirrored.
        CubeShape Shape;
        CubePose Pose;

        // The time of the animation clock, in frames.
        float Frames = 0.0f;

        // Multiplies the alpha value of the icon, from 0 to 1.
        float Opacity = 1.0f;
    };

    // The weight of each shape of an icon at one time. The position of a vertex is the sum of the weights times the
    // positions of the shape.
    struct ShapeWeights
    {
        u32 Count = 0;
        u8 Shape[Storage::ICN_MAX_SHAPES] = {};
        float Weight[Storage::ICN_MAX_SHAPES] = {};
    };

    // The animation of `icon` after `frames` frames of the animation clock. The clock runs at `AnimationSpeed`, starts at
    // `PlayOffset`, and goes around after `FrameLength`. A weight between two keys is linear. A time before the first
    // key or after the last key has the weight of that key. An icon without a track shows its first shape.
    [[nodiscard]] ShapeWeights WeightsAt(const Storage::IconView& icon, float frames);

    // The triangles of an icon in the order of drawing, as `MeshVertex` triples.
    struct IconMesh
    {
        std::unique_ptr<Gs::MeshVertex[]> Vertices;

        // The index in the icon of the triangle that each vertex triple comes from.
        std::unique_ptr<u16[]> Source;
        usize TriangleCount = 0;
        usize Capacity = 0;

        // Makes room for `triangles` triangles. The memory only grows. Returns false if there is no memory.
        [[nodiscard]] bool Reserve(usize triangles);
    };

    // The working memory of `BuildIconMesh`. Keep one object and reuse it.
    struct IconScratch
    {
        std::unique_ptr<float[]> X;
        std::unique_ptr<float[]> Y;
        std::unique_ptr<float[]> Z;
        std::unique_ptr<u16[]> Selected;
        std::unique_ptr<u8[]> Bin;
        usize Capacity = 0;

        // Makes room for `vertices` vertices. The memory only grows. Returns false if there is no memory.
        [[nodiscard]] bool Reserve(usize vertices);
    };

    // Turns the icon about the vertical axis of the view, projects it in parallel, lights it, and sorts its triangles
    // from far to near. The icon has no other rotation. A closed solid keeps only the triangles that face the viewer.
    // The lights are fixed in the view and the icon turns in them. The light of a vertex is the ambient plus the sum
    // over the lights of colour times the cosine, never below 0, and at most 1 for each channel. The colour of a vertex
    // is its colour times that light. A value of 128 is full colour, as in the GS. Returns false if a vertex is outside
    // the frame: `mesh` is empty then.
    [[nodiscard]] bool BuildIconMesh(const Storage::IconView& icon, const IconPlacement& placement, IconScratch& scratch,
                                     IconMesh& mesh);
}
