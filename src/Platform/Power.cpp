#include "Platform/Power.h"

#include "Core/Log.h"

#include <libpwroff.h>

namespace Platform
{
    namespace
    {
        PowerButtonHandler buttonHandler = nullptr;

        void OnPowerButton(void*)
        {
            if (buttonHandler != nullptr) buttonHandler();
        }
    }

    void StartPowerService(const PowerButtonHandler onButton)
    {
        buttonHandler = onButton;

        if (poweroffInit() < 0)
        {
            Core::Log("Power: Failed to start the power service");
            return;
        }

        poweroffSetCallback(OnPowerButton, nullptr);
    }

    void PowerOffConsole()
    {
        poweroffShutdown();
    }
} // namespace Platform
