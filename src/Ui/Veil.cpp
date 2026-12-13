#include "Ui/Veil.h"

#include "Gs/Display.h"
#include "Ui/Appearance.h"
#include "Ui/Palette.h"

namespace Ui
{
    namespace
    {
        constexpr float HOLD_SECONDS = 0.15f;
        constexpr float REVEAL_SECONDS = 0.4f;
        constexpr float COVER_SECONDS = 0.3f;

        constexpr Values<1> CLEAR = {0.0f};
        constexpr Values<1> OPAQUE = {1.0f};

        float OpacityOf(const Veil& veil)
        {
            return ValueOf(veil.Opacity, EASE_IN_OUT)[0];
        }

        // Reduced motion skips the fade: the veil changes in one frame.
        void MoveVeil(Veil& veil, const Values<1>& target, const float seconds)
        {
            if (IsMotionReduced())
            {
                Settle(veil.Opacity, target);
                return;
            }

            Retarget(veil.Opacity, EASE_IN_OUT, target, seconds);
        }
    }

    Veil StartVeil()
    {
        Veil veil;
        Settle(veil.Opacity, OPAQUE);
        veil.HoldFrames = FramesOf(HOLD_SECONDS);

        return veil;
    }

    void AdvanceVeil(Veil& veil)
    {
        Advance(veil.Opacity);
        if (veil.LaunchFrames >= 0) veil.LaunchFrames++;

        if (veil.HoldFrames == 0) return;

        veil.HoldFrames--;
        if (veil.HoldFrames == 0) MoveVeil(veil, CLEAR, REVEAL_SECONDS);
    }

    void HoldVeil(Veil& veil)
    {
        veil.HoldFrames = FramesOf(HOLD_SECONDS);
    }

    void CoverVeil(Veil& veil)
    {
        veil.HoldFrames = 0;
        veil.LaunchFrames = 0;
        MoveVeil(veil, OPAQUE, COVER_SECONDS);
    }

    void RevealVeil(Veil& veil)
    {
        veil.LaunchFrames = -1;
        MoveVeil(veil, CLEAR, REVEAL_SECONDS);
    }

    bool IsVeilAcceptingInput(const Veil& veil)
    {
        return veil.LaunchFrames < 0;
    }

    bool IsVeilCovered(const Veil& veil)
    {
        return veil.LaunchFrames >= 0 && !IsRunning(veil.Opacity) && OpacityOf(veil) >= 1.0f;
    }

    void DrawVeil(Gs::DrawList& list, const Veil& veil)
    {
        const u8 alpha = Alpha(OpacityOf(veil));
        if (alpha == 0) return;

        list.FillRect({0, 0, Gs::FRAME_WIDTH, Gs::FRAME_HEIGHT}, {0, 0, 0, alpha});
    }
}
