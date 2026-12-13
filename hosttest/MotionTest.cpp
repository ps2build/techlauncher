#include "Motion/Activity.h"
#include "Motion/Clock.h"
#include "Motion/Loop.h"
#include "Motion/Mode.h"
#include "Motion/Curve.h"
#include "Motion/Timeline.h"
#include "Motion/Tween.h"

#include <cmath>
#include <cstdio>

namespace
{
    int failures = 0;
    int checks = 0;

    void Check(const bool condition, const char* const text, const int line)
    {
        checks++;
        if (condition) return;

        failures++;
        std::printf("FAIL line %d: %s\n", line, text);
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    bool IsNear(const float a, const float b)
    {
        return std::fabs(a - b) < 0.001f;
    }

    void Step(const u32 fields)
    {
        for (u32 i = 0; i < fields; i++)
        {
            Motion::Tick(1);
        }
    }

    u32 FieldsUntilSettled(Motion::Tween<1>& tween)
    {
        u32 fields = 0;

        while (Motion::IsRunning(tween) && fields < 1000)
        {
            Step(1);
            fields++;
        }

        return fields;
    }

    void TestDurationFollowsRate()
    {
        Motion::SetMode(Motion::Mode::FULL);

        Motion::SetFieldRate(59.94f);
        Motion::Tween<1> at60;
        Motion::Start(at60, Motion::Token::ROW_MOVE, Motion::Values<1>{1.0f});
        CHECK(FieldsUntilSettled(at60) == 22);

        Motion::SetFieldRate(50.0f);
        Motion::Tween<1> at50;
        Motion::Start(at50, Motion::Token::ROW_MOVE, Motion::Values<1>{1.0f});
        CHECK(FieldsUntilSettled(at50) == 18);

        Motion::SetFieldRate(59.94f);
    }

    void TestEaseToTarget()
    {
        Motion::Tween<1> tween;
        Motion::Start(tween, Motion::Token::VEIL_REVEAL, Motion::Values<1>{1.0f});

        CHECK(IsNear(Motion::ValueOf(tween)[0], 0.0f));

        float last = 0.0f;
        bool isMonotonic = true;
        while (Motion::IsRunning(tween))
        {
            Step(1);
            const float value = Motion::ValueOf(tween)[0];

            if (value < last) isMonotonic = false;
            last = value;
        }

        CHECK(isMonotonic);
        CHECK(IsNear(Motion::ValueOf(tween)[0], 1.0f));
    }

    void TestRetargetFromCurrentValue()
    {
        Motion::Tween<1> tween;
        Motion::Start(tween, Motion::Token::ROW_FADE, Motion::Values<1>{1.0f});
        Step(10);

        const float before = Motion::ValueOf(tween)[0];
        CHECK(before > 0.05f && before < 0.95f);

        Motion::Start(tween, Motion::Token::ROW_FADE, Motion::Values<1>{0.5f});
        CHECK(IsNear(Motion::ValueOf(tween)[0], before));
        CHECK(IsNear(tween.To[0], 0.5f));

        FieldsUntilSettled(tween);
        CHECK(IsNear(Motion::ValueOf(tween)[0], 0.5f));
    }

    void TestReversalIsShorter()
    {
        Motion::Tween<1> tween;
        Motion::Start(tween, Motion::Token::ROW_FADE, Motion::Values<1>{1.0f});
        Step(6);
        Motion::Start(tween, Motion::Token::ROW_FADE, Motion::Values<1>{0.0f});

        CHECK(tween.Shortening < 1.0f);
        CHECK(FieldsUntilSettled(tween) < 22);
    }

    void TestSameTargetKeepsMotion()
    {
        Motion::Tween<1> tween;
        Motion::Start(tween, Motion::Token::ROW_FADE, Motion::Values<1>{1.0f});
        Step(5);

        const u32 start = tween.Start;
        Motion::Start(tween, Motion::Token::ROW_FADE, Motion::Values<1>{1.0f});
        CHECK(tween.Start == start);
    }

    void TestReducedMode()
    {
        Motion::SetMode(Motion::Mode::REDUCED);

        Motion::Tween<1> row;
        Motion::Start(row, Motion::Token::ROW_MOVE, Motion::Values<1>{1.0f});
        CHECK(!Motion::IsRunning(row));
        CHECK(IsNear(Motion::ValueOf(row)[0], 1.0f));

        Motion::Tween<1> caption;
        Motion::Start(caption, Motion::Token::CAPTION_FADE, Motion::Values<1>{1.0f});
        CHECK(Motion::IsRunning(caption));

        CHECK(Motion::PhaseOf(Motion::Token::SWAY) == 0.0f);
        CHECK(Motion::SwingOf(Motion::Token::PULSE) == 0.0f);
        CHECK(Motion::LoopStepSeconds() == 0.0f);

        Motion::Spin spin;
        Step(3);
        Motion::Advance(spin, Motion::Token::CUBE);
        CHECK(spin.Turns == 0.0f);

        Motion::SetMode(Motion::Mode::FULL);
    }

    void TestActivity()
    {
        static_cast<void>(Motion::TakeMoving());

        Motion::Tween<1> tween;
        Motion::Start(tween, Motion::Token::ROW_FADE, Motion::Values<1>{1.0f});
        CHECK(Motion::TakeMoving());

        CHECK(!Motion::TakeMoving());

        while (Motion::IsRunning(tween))
        {
            Step(1);
            static_cast<void>(Motion::ValueOf(tween));
        }

        static_cast<void>(Motion::TakeMoving());
        static_cast<void>(Motion::ValueOf(tween));
        CHECK(!Motion::TakeMoving());

        Motion::Timeline timeline;
        Motion::Begin(timeline, 0.1f);
        CHECK(Motion::TakeMoving());
    }

    void TestTimeline()
    {
        Motion::Timeline timeline;
        CHECK(!Motion::IsRunning(timeline));
        CHECK(!Motion::IsDone(timeline));

        Motion::Begin(timeline, 0.5f);
        CHECK(Motion::IsRunning(timeline));
        CHECK(IsNear(Motion::ProgressOf(timeline), 0.0f));

        Step(15);
        CHECK(Motion::ProgressOf(timeline) > 0.4f && Motion::ProgressOf(timeline) < 0.6f);

        Step(20);
        CHECK(!Motion::IsRunning(timeline));
        CHECK(Motion::IsDone(timeline));

        Motion::Timeline stopwatch;
        Motion::Restart(stopwatch);
        Step(4);
        Step(4);
        CHECK(IsNear(Motion::SecondsOf(stopwatch), 8.0f / 59.94f));
        CHECK(!Motion::IsDone(stopwatch));
    }

    void TestLoop()
    {
        Motion::Cycle cycle = {1.0f, false};
        const float start = Motion::PhaseOf(cycle);

        Step(30);
        CHECK(IsNear(std::fmod(Motion::PhaseOf(cycle) - start + 1.0f, 1.0f), 30.0f / 60.0f));

        Step(30);
        CHECK(Motion::PhaseOf(cycle) >= 0.0f && Motion::PhaseOf(cycle) < 1.0f);
        CHECK(IsNear(Motion::PhaseOf(cycle, 0.5f), std::fmod(Motion::PhaseOf(cycle) + 0.5f, 1.0f)));

        const Motion::Cycle swing = {Motion::Token::PULSE.Seconds, true};
        for (u32 i = 0; i < 200; i++)
        {
            const float value = Motion::SwingOf(swing);

            CHECK(value >= 0.0f && value <= 1.0f);
            Step(1);
        }
    }

    void TestSpinKeepsAngleAcrossRates()
    {
        Motion::Spin spin;

        for (u32 i = 0; i < 60; i++)
        {
            Step(1);
            Motion::Advance(spin, Motion::Token::CUBE);
        }

        const float slow = spin.Turns;
        CHECK(slow > 0.05f && slow < 0.07f);

        for (u32 i = 0; i < 60; i++)
        {
            Step(1);
            Motion::Advance(spin, Motion::Token::CUBE_FOCUSED);
        }

        CHECK(spin.Turns > slow + 0.15f);
    }

    void TestIconTurnOff()
    {
        Motion::SetMode(Motion::Mode::FULL);

        Motion::Spin spin;

        for (u32 i = 0; i < 30; i++)
        {
            Step(1);
            Motion::Advance(spin, Motion::Token::HERO_CUBE);
        }

        CHECK(spin.Turns > 0.0f);

        Motion::SetIconTurn(false);
        static_cast<void>(Motion::TakeMoving());
        Step(1);
        Motion::Advance(spin, Motion::Token::HERO_CUBE_FOCUSED);
        CHECK(spin.Turns == Motion::Token::HERO_CUBE_FOCUSED.StillPhase);
        CHECK(!Motion::TakeMoving());

        Step(1);
        Motion::Advance(spin, Motion::Token::CUBE);
        CHECK(spin.Turns == 0.0f);
        CHECK(!Motion::TakeMoving());

        CHECK(Motion::PhaseOf(Motion::Token::CUBE) == 0.0f);
        CHECK(!Motion::TakeMoving());

        const float sway = Motion::PhaseOf(Motion::Token::SWAY);
        CHECK(Motion::TakeMoving());
        CHECK(sway >= 0.0f);

        Motion::SetIconTurn(true);
        Step(1);
        Motion::Advance(spin, Motion::Token::CUBE);
        CHECK(spin.Turns > 0.0f);
        CHECK(Motion::TakeMoving());
    }

    void TestEnvelope()
    {
        Motion::SetMode(Motion::Mode::FULL);

        const Motion::Move& in = Motion::Token::NOTICE_IN;
        const Motion::Move& out = Motion::Token::NOTICE_OUT;
        Motion::Timeline shown;

        CHECK(Motion::EnvelopeOf(shown, in, 1.0f, out) == 0.0f);

        Motion::BeginEnvelope(shown, in, 1.0f, out);
        CHECK(Motion::EnvelopeOf(shown, in, 1.0f, out) < 0.01f);

        Step(static_cast<u32>(Motion::FieldsIn(in.Seconds + 0.5f)));
        CHECK(IsNear(Motion::EnvelopeOf(shown, in, 1.0f, out), 1.0f));

        Step(static_cast<u32>(Motion::FieldsIn(0.5f + out.Seconds * 0.5f)));
        const float leaving = Motion::EnvelopeOf(shown, in, 1.0f, out);
        CHECK(leaving > 0.1f && leaving < 0.9f);

        Step(static_cast<u32>(Motion::FieldsIn(out.Seconds)));
        CHECK(!Motion::IsRunning(shown));
        CHECK(Motion::EnvelopeOf(shown, in, 1.0f, out) == 0.0f);
    }

    void TestSwingTimeline()
    {
        Motion::SetMode(Motion::Mode::FULL);

        Motion::Timeline nudge;
        Motion::BeginSwing(nudge, Motion::Token::ARROW_NUDGE);
        CHECK(Motion::SwingOf(nudge, Motion::Token::ARROW_NUDGE) < 0.01f);

        Step(static_cast<u32>(Motion::FieldsIn(Motion::Token::ARROW_NUDGE.Seconds * 0.5f)));
        CHECK(Motion::SwingOf(nudge, Motion::Token::ARROW_NUDGE) > 0.9f);

        Step(static_cast<u32>(Motion::FieldsIn(Motion::Token::ARROW_NUDGE.Seconds)));
        CHECK(Motion::SwingOf(nudge, Motion::Token::ARROW_NUDGE) == 0.0f);

        Motion::SetMode(Motion::Mode::REDUCED);
        Motion::BeginSwing(nudge, Motion::Token::ARROW_NUDGE);
        CHECK(!Motion::IsRunning(nudge));
        CHECK(Motion::SwingOf(nudge, Motion::Token::ARROW_NUDGE) == 0.0f);

        Motion::SetMode(Motion::Mode::FULL);
    }

    void TestStillPhase()
    {
        Motion::SetMode(Motion::Mode::REDUCED);

        CHECK(IsNear(Motion::PhaseOf(Motion::Token::SPINNER), 0.125f));
        CHECK(Motion::PhaseOf(Motion::Token::SWEEP) == 0.0f);

        Motion::SetMode(Motion::Mode::FULL);
    }

    void TestSwingCurve()
    {
        CHECK(Motion::Swing(Motion::LINEAR, 0.0f) == 0.0f);
        CHECK(IsNear(Motion::Swing(Motion::LINEAR, 0.5f), 1.0f));
        CHECK(IsNear(Motion::Swing(Motion::LINEAR, 0.25f), 0.5f));
        CHECK(IsNear(Motion::Swing(Motion::LINEAR, 0.75f), 0.5f));
        CHECK(Motion::Swing(Motion::EASE_IN_OUT, 1.0f) == 0.0f);
    }

    void TestClockClamp()
    {
        const Motion::Field before = Motion::Now();

        Motion::Tick(40);
        CHECK(Motion::Now() - before == 4);
    }

    void TestWallStopwatchCountsStall()
    {
        Motion::Timeline wall;
        Motion::Timeline clamped;
        Motion::RestartWall(wall);
        Motion::Restart(clamped);

        Motion::Tick(40);

        CHECK(IsNear(Motion::SecondsOf(wall), 40.0f / 59.94f));
        CHECK(IsNear(Motion::SecondsOf(clamped), 4.0f / 59.94f));
    }

    void TestBeginClearsWall()
    {
        Motion::Timeline timeline;
        Motion::RestartWall(timeline);
        Motion::Begin(timeline, 1.0f);

        Motion::Tick(40);

        CHECK(!timeline.IsWall);
        CHECK(IsNear(Motion::SecondsOf(timeline), 4.0f / 59.94f));
    }

    void TestNoteEnvelopeNotes()
    {
        const Motion::Move in = {0.15f, Motion::EASE_OUT, 0.15f};
        const Motion::Move out = {0.3f, Motion::EASE_IN_OUT, 0.3f};
        Motion::Timeline envelope;

        Motion::BeginEnvelope(envelope, in, 4.0f, out);
        CHECK(Motion::TakeMoving());

        Motion::NoteEnvelope(envelope, in, 4.0f, out);
        CHECK(Motion::TakeMoving());

        Step(60);
        Motion::NoteEnvelope(envelope, in, 4.0f, out);
        CHECK(!Motion::TakeMoving());
    }

    void TestEnvelopeNotesOnlyInAndOut()
    {
        const Motion::Move in = {0.15f, Motion::EASE_OUT, 0.15f};
        const Motion::Move out = {0.3f, Motion::EASE_IN_OUT, 0.3f};
        Motion::Timeline envelope;

        Motion::BeginEnvelope(envelope, in, 4.0f, out);
        CHECK(Motion::TakeMoving());

        (void)Motion::EnvelopeOf(envelope, in, 4.0f, out);
        CHECK(Motion::TakeMoving());

        Step(60);
        CHECK(Motion::EnvelopeOf(envelope, in, 4.0f, out) == 1.0f);
        CHECK(!Motion::TakeMoving());
        CHECK(Motion::IsOpen(envelope));
        CHECK(!Motion::TakeMoving());

        Step(150);
        CHECK(Motion::EnvelopeOf(envelope, in, 4.0f, out) == 1.0f);
        CHECK(!Motion::TakeMoving());

        Step(40);
        CHECK(Motion::EnvelopeOf(envelope, in, 4.0f, out) < 1.0f);
        CHECK(Motion::TakeMoving());

        Step(30);
        CHECK(Motion::EnvelopeOf(envelope, in, 4.0f, out) == 0.0f);
        CHECK(!Motion::IsOpen(envelope));
    }
}

int main()
{
    TestDurationFollowsRate();
    TestEaseToTarget();
    TestRetargetFromCurrentValue();
    TestReversalIsShorter();
    TestSameTargetKeepsMotion();
    TestReducedMode();
    TestActivity();
    TestTimeline();
    TestLoop();
    TestSpinKeepsAngleAcrossRates();
    TestIconTurnOff();
    TestEnvelope();
    TestSwingTimeline();
    TestStillPhase();
    TestSwingCurve();
    TestClockClamp();
    TestWallStopwatchCountsStall();
    TestEnvelopeNotesOnlyInAndOut();
    TestBeginClearsWall();
    TestNoteEnvelopeNotes();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
