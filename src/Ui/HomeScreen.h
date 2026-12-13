#pragma once

#include "Gs/DrawList.h"
#include "Platform/Pad.h"
#include "Storage/Path.h"
#include "Ui/ButtonStrip.h"
#include "Ui/Fonts.h"
#include "Ui/PinCarousel.h"
#include "Ui/PinReorder.h"

namespace Ui
{
    struct HomeState
    {
        // The index of the focused pin.
        i32 Focus = 3;

        // The number of frames that the focused pin has been the focus. The name marquee uses it.
        i32 ActiveFrames = 0;

        PinCarousel Carousel;

        // The pin version that the carousel shows.
        u32 SeenPinVersion = 0;

        // The pin that the user holds to move it. The pin list changes when the user drops the pin.
        PinReorder Reorder;
    };

    // Starts the name marquee again. Call it if Home becomes the current screen.
    void RestartHomeMarquee(HomeState& state);

    // Moves the focus and the motion of the cubes by one frame. Square picks up the focused pin. While a pin is held,
    // Left and Right move it, Square or Cross drops it in its new place, and Circle puts it back. The new order is
    // saved with the pins. Sets `launch` to the path of the pin if the user starts
    // it. Sets `options` to the focused pin if the user asks for its options.
    void UpdateHome(HomeState& state, Platform::PadState pad, Storage::Path& launch, Storage::Pin& options);

    // `frame` is the frame counter of the program.
    void DrawHome(Gs::DrawList& list, const HomeState& state, u32 frame, const Fonts& fonts);

    // True if Home has the scene behind the metal bands. The screen with no pins has no scene.
    [[nodiscard]] bool HasHomeScene();

    [[nodiscard]] Strip HomeStrip(const HomeState& state);
}
