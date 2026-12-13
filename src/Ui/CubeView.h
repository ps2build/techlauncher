#pragma once

#include "Gs/DrawList.h"

namespace Ui
{
    struct Vec3
    {
        float X = 0.0f;
        float Y = 0.0f;
        float Z = 0.0f;
    };

    // The size of a cube and the distance of the viewer, in the pixels of the design. The view space has x to the
    // right, y down and z to the viewer.
    struct CubeShape
    {
        float HalfEdge;
        float Perspective;
    };

    // The cube of an app tile: 34 pixel edges.
    inline constexpr CubeShape TILE_CUBE = {17.0f, 260.0f};

    // The cube of a pinned app on Home: 110 pixel edges.
    inline constexpr CubeShape HERO_CUBE = {55.0f, 520.0f};

    struct CubePose
    {
        Gs::FinePoint Centre;

        // The part of a full turn about the vertical axis, from 0 up to but not including 1.
        float Turns = 0.0f;

        // Scales the picture about `Centre`.
        float Scale = 1.0f;

        // Shows the mirror image of the cube in the floor. The floor is parallel to the bottom face of the cube, so
        // the vertical edges of the mirror image continue the vertical edges of the cube.
        bool IsMirrored = false;

        // The distance of the floor below the bottom face, in the pixels of the design.
        float FloorGap = 0.0f;
    };

    // The model axes of the cube in the view space, after the turn, the tilt and the mirror. A model point (`x`, `y`, `z`)
    // in half edges is at `HalfEdge` * (`x` * AxisX + `y` * AxisY + `z` * AxisZ) + `Shift` in the view space.
    struct CubeBasis
    {
        Vec3 AxisX;
        Vec3 AxisY;
        Vec3 AxisZ;
        Vec3 Shift;
    };

    // The tilt of the cube about the horizontal axis. The values are the cosine and the sine of the angle.
    inline constexpr float TILT_COS = 0.9902681f;
    inline constexpr float TILT_SIN = -0.1391731f;

    // The cube turns by `Turns` about its vertical axis, and then tilts 8 degrees toward the viewer.
    [[nodiscard]] CubeBasis MakeBasis(const CubeShape& shape, const CubePose& pose);

    // The axes of a model that turns by `Turns` about the vertical axis of the view and has no other rotation. The
    // `Shift` is 0.
    [[nodiscard]] CubeBasis MakeTurnBasis(const CubePose& pose);

    // The cosine of the angle between the normal of the floor and the line from the viewer through the screen point
    // (`x`, `y`), in pixels. The normal of the floor is the vertical axis of the cube after the tilt.
    [[nodiscard]] float FloorIncidenceCosine(const CubeShape& shape, const CubePose& pose, float x, float y);
}
