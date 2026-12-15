#include "Ui/CubeView.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr float FULL_TURN_RADIANS = 6.2831853f;

        // The turn about the vertical axis, then the tilt about the horizontal axis.
        Vec3 Rotated(const Vec3 point, const float turnSin, const float turnCos)
        {
            const float x = point.X * turnCos + point.Z * turnSin;
            const float z = -point.X * turnSin + point.Z * turnCos;

            return {x, point.Y * TILT_COS - z * TILT_SIN, point.Y * TILT_SIN + z * TILT_COS};
        }
    }

    CubeBasis MakeBasis(const CubeShape& shape, const CubePose& pose)
    {
        const float turnSin = std::sin(pose.Turns * FULL_TURN_RADIANS);
        const float turnCos = std::cos(pose.Turns * FULL_TURN_RADIANS);

        // The mirror image is on the other side of the floor, before the turn and the tilt.
        const float mirror = pose.IsMirrored ? -1.0f : 1.0f;
        const float floorShift = pose.IsMirrored ? 2.0f * (shape.HalfEdge + pose.FloorGap) : 0.0f;

        return {Rotated({1.0f, 0.0f, 0.0f}, turnSin, turnCos), Rotated({0.0f, mirror, 0.0f}, turnSin, turnCos),
                Rotated({0.0f, 0.0f, 1.0f}, turnSin, turnCos), Rotated({0.0f, floorShift, 0.0f}, turnSin, turnCos)};
    }

    CubeBasis MakeTurnBasis(const CubePose& pose)
    {
        const float turnSin = std::sin(pose.Turns * FULL_TURN_RADIANS);
        const float turnCos = std::cos(pose.Turns * FULL_TURN_RADIANS);

        return {{turnCos, 0.0f, -turnSin}, {0.0f, 1.0f, 0.0f}, {turnSin, 0.0f, turnCos}, {0.0f, 0.0f, 0.0f}};
    }

    float FloorIncidenceCosine(const CubeShape& shape, const CubePose& pose, const float x, const float y)
    {
        const float fine = static_cast<float>(Gs::SUBPIXELS);
        const float rayX = (x - static_cast<float>(pose.Centre.X) / fine) / pose.Scale;
        const float rayY = (y - static_cast<float>(pose.Centre.Y) / fine) / pose.Scale;
        const float rayZ = -shape.Perspective;
        const float length = std::sqrt(rayX * rayX + rayY * rayY + rayZ * rayZ);

        // The normal of the floor is (0, -TILT_COS, -TILT_SIN). The y axis goes down.
        return std::clamp((rayY * TILT_COS + rayZ * TILT_SIN) / length, 0.0f, 1.0f);
    }
}
