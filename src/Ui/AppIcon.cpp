#include "Ui/AppIcon.h"

#include "Ui/Appearance.h"
#include "Ui/IconMesh.h"

namespace Ui
{
    namespace
    {
        // The vertices that the icons of one frame can have before they are turned. The limit keeps the EE work of the
        // icons inside the part of a field that is left after the rest of the screen.
        constexpr u32 FRAME_VERTEX_BUDGET = 6144;

        // The icons leave this many register writes in the draw list for the rest of the screen.
        constexpr usize WRITES_FOR_SCREEN = 6000;
        constexpr usize WRITES_PER_VERTEX = 3;

        IconScratch scratch;
        IconMesh mesh;
        u32 clockFrames = 0;
        u32 spentVertices = 0;
    }

    void UpdateAppIcons()
    {
        UpdateIconStore();

        if (!IsMotionReduced()) clockFrames++;
        spentVertices = 0;
    }

    void WantAppIcon(const Storage::Path& program, const IconNeed need)
    {
        NeedIcon(program, need);
    }

    bool DrawAppIcon(Gs::DrawList& list, const Storage::Path& program, const CubeShape& shape, const CubePose& pose,
                     const float opacity)
    {
        NeedIcon(program, IconNeed::VISIBLE);

        ReadyIcon icon;
        if (!FindReadyIcon(program, icon)) return false;

        const u32 vertices = icon.View.Header->VertexCount;
        if (spentVertices + vertices > FRAME_VERTEX_BUDGET) return false;
        if (list.WritesLeft() < vertices * WRITES_PER_VERTEX + WRITES_FOR_SCREEN) return false;

        const IconPlacement placement = {shape, pose, static_cast<float>(clockFrames), opacity};
        if (!BuildIconMesh(icon.View, placement, scratch, mesh)) return false;

        spentVertices += vertices;
        list.DrawTriangles(icon.Texture, {mesh.Vertices, mesh.TriangleCount * 3});
        return true;
    }
}
