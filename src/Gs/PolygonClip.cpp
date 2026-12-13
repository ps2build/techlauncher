#include "Gs/PolygonClip.h"

#include <utility>

namespace Gs
{
    namespace
    {
        constexpr usize MAX_INPUT_CORNERS = 12;

        enum class Edge : u8
        {
            LEFT,
            TOP,
            RIGHT,
            BOTTOM,
        };

        // The distance inside the edge. A value that is not negative is inside.
        float DepthInside(const AlphaVertex& corner, const Edge edge, const ClipBox& box)
        {
            switch (edge)
            {
            case Edge::LEFT:
                return corner.X - box.Left;
            case Edge::TOP:
                return corner.Y - box.Top;
            case Edge::RIGHT:
                return box.Right - corner.X;
            case Edge::BOTTOM:
                return box.Bottom - corner.Y;
            }

            return 0.0f;
        }

        AlphaVertex Between(const AlphaVertex& from, const AlphaVertex& to, const float fraction)
        {
            return {from.X + (to.X - from.X) * fraction, from.Y + (to.Y - from.Y) * fraction,
                    from.Alpha + (to.Alpha - from.Alpha) * fraction};
        }

        ClippedPolygon ClipAtEdge(const ClippedPolygon& polygon, const Edge edge, const ClipBox& box)
        {
            ClippedPolygon kept;

            for (usize i = 0; i < polygon.Count; i++)
            {
                const AlphaVertex& from = polygon.Corners[i];
                const AlphaVertex& to = polygon.Corners[(i + 1) % polygon.Count];
                const float fromDepth = DepthInside(from, edge, box);
                const float toDepth = DepthInside(to, edge, box);

                if (fromDepth >= 0.0f && kept.Count < MAX_CLIPPED_CORNERS) kept.Corners[kept.Count++] = from;

                const bool isCrossing = (fromDepth >= 0.0f) != (toDepth >= 0.0f);
                if (isCrossing && kept.Count < MAX_CLIPPED_CORNERS)
                {
                    kept.Corners[kept.Count++] = Between(from, to, fromDepth / (fromDepth - toDepth));
                }
            }

            return kept;
        }
    }

    ClippedPolygon ClipPolygon(const std::span<const AlphaVertex> corners, const ClipBox& box)
    {
        ClippedPolygon polygon;

        for (usize i = 0; i < corners.size() && i < MAX_INPUT_CORNERS; i++)
        {
            polygon.Corners[polygon.Count++] = corners[i];
        }

        for (const Edge edge : {Edge::LEFT, Edge::TOP, Edge::RIGHT, Edge::BOTTOM})
        {
            if (polygon.Count == 0) break;

            polygon = ClipAtEdge(polygon, edge, box);
        }

        return polygon;
    }
}
