#include "Ui/Veil.h"

#include "Gs/Display.h"
#include "Ui/Palette.h"

namespace Ui
{
    namespace
    {
        constexpr Motion::Values<1> CLEAR = {0.0f};
        constexpr Motion::Values<1> OPAQUE = {1.0f};

        float OpacityOf(const Veil& veil)
        {
            return Motion::ValueOf(veil.Opacity)[0];
        }
    }

    Veil StartVeil()
    {
        Veil veil;
        Motion::Settle(veil.Opacity, OPAQUE);
        Motion::Begin(veil.Hold, Motion::Token::VEIL_HOLD);

        return veil;
    }

    void AdvanceVeil(Veil& veil)
    {
        if (!veil.Hold.IsBegun || Motion::IsRunning(veil.Hold)) return;

        Motion::Stop(veil.Hold);
        Motion::Start(veil.Opacity, Motion::Token::VEIL_REVEAL, CLEAR);
    }

    void HoldVeil(Veil& veil)
    {
        Motion::Begin(veil.Hold, Motion::Token::VEIL_HOLD);
    }

    void CoverVeil(Veil& veil)
    {
        Motion::Stop(veil.Hold);
        veil.IsLaunching = true;
        Motion::Start(veil.Opacity, Motion::Token::VEIL_COVER, OPAQUE);
    }

    void RevealVeil(Veil& veil)
    {
        veil.IsLaunching = false;
        Motion::Start(veil.Opacity, Motion::Token::VEIL_REVEAL, CLEAR);
    }

    bool IsVeilAcceptingInput(const Veil& veil)
    {
        return !veil.IsLaunching;
    }

    bool IsVeilCovered(const Veil& veil)
    {
        return veil.IsLaunching && !Motion::IsRunning(veil.Opacity) && OpacityOf(veil) >= 1.0f;
    }

    void DrawVeil(Gs::DrawList& list, const Veil& veil)
    {
        const u8 alpha = Alpha(OpacityOf(veil));
        if (alpha == 0) return;

        list.FillRect({0, 0, Gs::FRAME_WIDTH, Gs::FRAME_HEIGHT}, {0, 0, 0, alpha});
    }
}
