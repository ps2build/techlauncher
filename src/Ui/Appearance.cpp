#include "Ui/Appearance.h"

#include "Core/Log.h"
#include "Motion/Mode.h"
#include "Storage/Settings.h"
#include "Ui/AppIcon.h"
#include "Ui/Backdrop.h"
#include "Ui/Palette.h"

namespace Ui
{
    namespace
    {
        // The state at the start: the Steel chrome that `LoadBackdrop` baked, and the full motion.
        Storage::Settings applied;

        void ApplyColours(const Storage::ColourSet colours)
        {
            SelectColourSet(colours);
            ReloadBackdrop();
            Core::Log("Appearance: Colour set %u", static_cast<unsigned>(colours));
        }
    }

    void ApplyAppearance()
    {
        const Storage::Settings& wanted = Storage::CurrentSettings();
        if (wanted == applied) return;

        if (wanted.Colours != applied.Colours) ApplyColours(wanted.Colours);

        if (wanted.Motion != applied.Motion)
        {
            Motion::SetMode(wanted.Motion == Storage::MotionMode::REDUCED ? Motion::Mode::REDUCED : Motion::Mode::FULL);
            Core::Log("Appearance: Motion %u", static_cast<unsigned>(wanted.Motion));
        }

        if (wanted.IconAnimation != applied.IconAnimation)
        {
            SetIconAnimation(wanted.IconAnimation == Storage::IconAnimationMode::ON);
            Core::Log("Appearance: Icon animation %u", static_cast<unsigned>(wanted.IconAnimation));
        }

        applied = wanted;
    }
}
