#pragma once

#include "Gs/DrawList.h"
#include "Ui/CubeView.h"

#include <span>

namespace Ui
{
    // A glass cube with 34 pixel edges and its centre at (`centreX`, `centreY`). `color` is the colour of the glass.
    // `turns` is the part of a full turn about the vertical axis, from 0 up to but not including 1.
    void DrawCube(Gs::DrawList& list, i32 centreX, i32 centreY, Gs::Color color, float turns);

    // A glass cube of any shape. `opacity` multiplies the alpha value of every panel, from 0 to 1.
    void DrawGlassCube(Gs::DrawList& list, const CubeShape& shape, const CubePose& pose, Gs::Color color,
                       float opacity);

    // The area that shows a reflection, in pixels. The reflection is full at `Top` and fades out down to `Bottom`.
    // Nothing shows outside the area.
    using ReflectionArea = Gs::ClipBox;

    // The mirror image of a glass cube. Use a pose that is mirrored. The weight of the image is the reflectance of
    // the floor at the viewing angle times the fade from the top to the bottom of `area`.
    void DrawCubeReflection(Gs::DrawList& list, const CubeShape& shape, const CubePose& pose, Gs::Color color,
                            float opacity, const ReflectionArea& area);

    // The mirror image of opaque textured triangles about the line `floorY`, in pixels, as strong as the reflection
    // of a glass face of a cube that has `shape` and `pose`. Use a pose that is not mirrored. Changes the positions and the alpha
    // values of `vertices`.
    void DrawTexturedReflection(Gs::DrawList& list, const Gs::Image& texture, std::span<Gs::MeshVertex> vertices,
                                const CubeShape& shape, const CubePose& pose, float floorY, const ReflectionArea& area);
}
