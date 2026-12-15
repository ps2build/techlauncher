#pragma once

#include "Gs/DrawList.h"
#include "Storage/Path.h"
#include "Ui/CubeDraw.h"
#include "Ui/CubeView.h"
#include "Ui/IconStore.h"

namespace Ui
{
    // Call this function one time for each frame, before the screens draw. It moves the icon store on and the icon
    // animation clock by the last step of the motion clock. The clock stands still if the motion setting is Reduced.
    void UpdateAppIcons();

    // Sets whether the icons play their animation. The icons do not play their keyframes while it is off.
    // `Motion::SetIconTurn` stops their turn. It is on at the start.
    void SetIconAnimation(bool isOn);

    // Tells the store that the screen needs the icon of `program` in a short time.
    void WantAppIcon(const Storage::Path& program, IconNeed need);

    // Draws the lit and animated icon of the folder of `program` in place of a cube with `shape` and `pose`. Returns false
    // if the icon is not ready, is not valid, or does not fit in the budget of the frame. Then the caller draws the cube.
    // An icon with more than 2048 vertices is drawn only if `isFocused` is true. The icon that has the focus can use
    // more of the budget of the frame. The pose must not be mirrored.
    [[nodiscard]] bool DrawAppIcon(Gs::DrawList& list, const Storage::Path& program, const CubeShape& shape,
                                   const CubePose& pose, float opacity, bool isFocused);

    // The floor under an icon: the line of the floor in pixels, and the area that shows the reflection.
    struct IconFloor
    {
        float Y;
        ReflectionArea Area;
    };

    // Draws the icon as `DrawAppIcon` does, and its mirror image in `floor` if the budget of the frame has room for
    // it.
    [[nodiscard]] bool DrawAppIcon(Gs::DrawList& list, const Storage::Path& program, const CubeShape& shape,
                                   const CubePose& pose, float opacity, bool isFocused, const IconFloor& floor);
}
