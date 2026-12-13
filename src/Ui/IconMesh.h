#pragma once

#include "Core/Types.h"
#include "Gs/DrawList.h"
#include "Storage/IcnModel.h"
#include "Storage/IconAsset.h"
#include "Ui/CubeView.h"

namespace Ui
{
    // The unit sphere of an icon has this many half edges of the cube that the icon replaces as its radius.
    inline constexpr float ICON_RADIUS_PER_HALF_EDGE = 1.3f;

    inline constexpr usize ICON_MAX_TRIANGLES = Storage::ICN_MAX_VERTICES / 3;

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
        Gs::MeshVertex Vertices[Storage::ICN_MAX_VERTICES];

        // The index in the icon of the triangle that each vertex triple comes from.
        u16 Source[ICON_MAX_TRIANGLES] = {};
        usize TriangleCount = 0;
    };

    // The working memory of `BuildIconMesh`. Keep one object and reuse it. It is too large for a thread stack.
    struct IconScratch
    {
        float X[Storage::ICN_MAX_VERTICES];
        float Y[Storage::ICN_MAX_VERTICES];
        float Z[Storage::ICN_MAX_VERTICES];
        u16 Selected[ICON_MAX_TRIANGLES];
        u8 Bin[ICON_MAX_TRIANGLES];
    };

    // Turns, projects and lights the icon, and sorts its triangles from far to near. A closed solid keeps only the
    // triangles that face the viewer. The lights are fixed in the view and the icon turns in them. The colour of a vertex
    // is its colour times (ambient + the sum over the lights of colour times the cosine, never below 0). A value of 128 is
    // full colour, as in the GS. Returns false if a vertex is outside the frame or behind the viewer: `mesh` is empty then.
    [[nodiscard]] bool BuildIconMesh(const Storage::IconView& icon, const IconPlacement& placement, IconScratch& scratch,
                                     IconMesh& mesh);
}
