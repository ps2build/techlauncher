#include "Platform/InputScript.h"
#include "Platform/PadMapping.h"

#include <cstdio>
#include <string>

namespace
{
    int failures = 0;

    void Check(const bool condition, const char* const what, const int line)
    {
        if (condition) return;

        std::printf("FAIL line %d: %s\n", line, what);
        failures++;
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    using Platform::Button;
    using Platform::ScriptKind;

    constexpr u16 Bit(const Button button)
    {
        return static_cast<u16>(button);
    }

    Platform::Script Parse(const std::string& text)
    {
        Platform::Script script;
        Platform::ParseScript(text, script);
        return script;
    }

    void CommandTests()
    {
        const Platform::Script script = Parse("# comment\n"
                                              "\n"
                                              "wait 30\n"
                                              "press cross\n"
                                              "press cross+start 5\n"
                                              "hold l1 12   # trailing\n"
                                              "stick left 100 -50 8\n"
                                              "stick right -100 100 1\n"
                                              "mark Home screen\n"
                                              "end\n");

        CHECK(script.ErrorCount == 0);
        CHECK(script.Count == 8);
        CHECK(script.Commands[0].Kind == ScriptKind::WAIT && script.Commands[0].Frames == 30);
        CHECK(script.Commands[1].Kind == ScriptKind::PRESS && script.Commands[1].Frames == 2);
        CHECK(script.Commands[1].Buttons == Bit(Button::CROSS));
        CHECK(script.Commands[2].Buttons == (Bit(Button::CROSS) | Bit(Button::START)));
        CHECK(script.Commands[2].Frames == 5);
        CHECK(script.Commands[3].Kind == ScriptKind::HOLD && script.Commands[3].Frames == 12);
        CHECK(script.Commands[3].Buttons == Bit(Button::L1));
        CHECK(!script.Commands[4].IsRightStick && script.Commands[4].X == 100 && script.Commands[4].Y == -50);
        CHECK(script.Commands[5].IsRightStick && script.Commands[5].X == -100 && script.Commands[5].Y == 100);
        CHECK(script.Commands[6].Kind == ScriptKind::MARK && script.Commands[6].Text.View() == "Home screen");
        CHECK(script.Commands[7].Kind == ScriptKind::END);
    }

    void AllButtonTests()
    {
        const Platform::Script script = Parse("hold up+down+left+right 1\n"
                                              "hold cross+circle+square+triangle 1\n"
                                              "hold l1+r1+l2+r2+l3+r3+start+select 1\n");

        CHECK(script.ErrorCount == 0);
        CHECK(script.Count == 3);
        CHECK(script.Commands[0].Buttons == 0x00F0);
        CHECK(script.Commands[1].Buttons == 0xF000);
        CHECK(script.Commands[2].Buttons == 0x0F0F);
    }

    void MalformedTests()
    {
        const Platform::Script script = Parse("wait\n"               // 1
                                              "wait 0\n"             // 2
                                              "wait 36001\n"         // 3
                                              "wait 5 6\n"           // 4
                                              "press\n"              // 5
                                              "press jump\n"         // 6
                                              "press cross+\n"       // 7
                                              "press cross 0\n"      // 8
                                              "hold cross\n"         // 9
                                              "stick middle 0 0 5\n" // 10
                                              "stick left 101 0 5\n" // 11
                                              "stick left 0 0\n"     // 12
                                              "stick left a 0 5\n"   // 13
                                              "mark\n"               // 14
                                              "dance\n"              // 15
                                              "end now\n"            // 16
                                              "wait 7\r\n"           // 17 valid, CRLF
                                              "press -\n");          // 18

        CHECK(script.Count == 1);
        CHECK(script.Commands[0].Frames == 7);
        CHECK(script.ErrorCount == 17);
        CHECK(script.ErrorLines[0] == 1);
        CHECK(script.ErrorLines[15] == 16);
        CHECK(Platform::MAX_SCRIPT_ERRORS == 16);
    }

    void LimitTests()
    {
        std::string text;
        for (usize i = 0; i < Platform::MAX_SCRIPT_COMMANDS + 3; i++)
            text += "wait 1\n";

        const Platform::Script script = Parse(text);
        CHECK(script.Count == Platform::MAX_SCRIPT_COMMANDS);
        CHECK(script.ErrorCount == 3);
        CHECK(script.ErrorLines[0] == Platform::MAX_SCRIPT_COMMANDS + 1);

        const std::string longMark = "mark " + std::string(100, 'x') + "\n";
        const Platform::Script marked = Parse(longMark);
        CHECK(marked.Count == 1 && marked.Commands[0].Text.IsCut());

        const std::string big(Platform::MAX_SCRIPT_BYTES + 100, '\n');
        CHECK(Parse(big).Count == 0);

        CHECK(Parse("").Count == 0);
        CHECK(Parse("wait 3").Count == 1);
    }

    void AxesTests()
    {
        CHECK(Platform::AxesOf(0, 0).Horizontal == 128 && Platform::AxesOf(0, 0).Vertical == 128);
        CHECK(Platform::AxesOf(100, 0).Horizontal == 255);
        CHECK(Platform::AxesOf(-100, 0).Horizontal == 1);
        CHECK(Platform::AxesOf(0, 100).Vertical == 1);
        CHECK(Platform::AxesOf(0, -100).Vertical == 255);
    }
} // namespace

int main()
{
    CommandTests();
    AllButtonTests();
    MalformedTests();
    LimitTests();
    AxesTests();

    if (failures != 0)
    {
        std::printf("%d checks failed\n", failures);
        return 1;
    }

    std::printf("All input script checks passed\n");
    return 0;
}
