#include "Ui/AppIcon.h"

#include "Motion/Activity.h"
#include "Motion/Loop.h"
#include "Ui/IconMesh.h"

#include <cmath>

namespace Ui
{
    namespace
    {
        // The vertices that the icons of one frame can have before they are turned. The limit keeps the EE work of the
        // icons inside the part of a field that is left after the rest of the screen.
        constexpr u32 FRAME_VERTEX_BUDGET = 6144;

        // The icon that has the focus can use this many more vertices than the budget. The worst frame has 7168
        // vertices.
        constexpr u32 FOCUS_VERTEX_HEADROOM = 1024;

        // An icon with more vertices than this one is drawn only if it has the focus. Other icons show a cube.
        constexpr u32 LARGE_ICON_VERTICES = 2048;

        // The icons leave this many register writes in the draw list for the rest of the screen.
        constexpr usize WRITES_FOR_SCREEN = 6000;
        constexpr usize WRITES_PER_VERTEX = 3;

        // The animation clock of the icon files runs at 60 frames in one second.
        constexpr float ICON_FRAMES_PER_SECOND = 60.0f;

        bool isAnimationOn = true;

        bool IsAnimated(const Storage::IconView& view)
        {
            return view.Header->TrackCount > 0 && view.Header->FrameLength >= 1.0f && view.Header->AnimationSpeed != 0.0f &&
                   isAnimationOn && Motion::LoopStepSeconds() > 0.0f;
        }

        IconScratch scratch;
        IconMesh mesh;
        // The clock goes around at this many frames, so the float keeps its precision.
        constexpr float CLOCK_WRAP_FRAMES = 1048576.0f;

        float clockFrames = 0.0f;
        u32 spentVertices = 0;
    }

    void UpdateAppIcons()
    {
        UpdateIconStore();

        if (isAnimationOn)
        {
            const float stepFrames = Motion::LoopStepSeconds() * ICON_FRAMES_PER_SECOND;
            clockFrames = std::fmod(clockFrames + stepFrames, CLOCK_WRAP_FRAMES);
        }

        spentVertices = 0;
    }

    void SetIconAnimation(const bool isOn)
    {
        isAnimationOn = isOn;
    }

    void WantAppIcon(const Storage::Path& program, const IconNeed need)
    {
        NeedIcon(program, need);
    }

    bool DrawAppIcon(Gs::DrawList& list, const Storage::Path& program, const CubeShape& shape, const CubePose& pose,
                     const float opacity, const bool isFocused)
    {
        NeedIcon(program, IconNeed::VISIBLE);

        ReadyIcon icon;
        if (!FindReadyIcon(program, icon)) return false;

        const u32 vertices = icon.View.Header->VertexCount;
        const u32 budget = isFocused ? FRAME_VERTEX_BUDGET + FOCUS_VERTEX_HEADROOM : FRAME_VERTEX_BUDGET;

        if (vertices > LARGE_ICON_VERTICES && !isFocused) return false;
        if (spentVertices + vertices > budget) return false;
        if (list.WritesLeft() < vertices * WRITES_PER_VERTEX + WRITES_FOR_SCREEN) return false;

        const float frame = isAnimationOn ? clockFrames : 0.0f;
        const IconPlacement placement = {shape, pose, frame, opacity};
        if (!BuildIconMesh(icon.View, placement, scratch, mesh)) return false;

        if (IsAnimated(icon.View)) Motion::NoteMoving();

        spentVertices += vertices;
        list.DrawTriangles(icon.Texture, {mesh.Vertices.get(), mesh.TriangleCount * 3});
        return true;
    }
}
