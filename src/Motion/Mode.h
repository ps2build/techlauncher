#pragma once

namespace Motion
{
    enum class Mode : unsigned char
    {
        FULL,
        REDUCED,
    };

    // The only place that holds the setting. The motions read it through the other functions of this package.
    void SetMode(Mode mode);

    [[nodiscard]] bool IsReduced();

    // Sets whether the cycles that turn an icon run. They rest in one pose while it is off. It is on at the start.
    void SetIconTurn(bool isOn);

    [[nodiscard]] bool IsIconTurnOn();
}
