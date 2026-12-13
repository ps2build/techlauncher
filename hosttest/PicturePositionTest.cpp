#include "Storage/PicturePosition.h"

#include <cstdio>

namespace
{
    int failures = 0;

    void Check(const bool condition, const char* const what)
    {
        if (condition) return;

        std::printf("FAIL: %s\n", what);
        failures++;
    }

    using Storage::PicturePosition;
    using Storage::PositionAxis;

    const Gs::PictureLimits WIDE = Gs::PictureLimitsOf(Gs::ModeOf(Gs::VideoModeId::HD_720P));
    const Gs::PictureLimits NARROW = {{-3, -2}, {4, 5}};

    PicturePosition Step(const PicturePosition& position, const PositionAxis axis, const i32 direction,
                         const Gs::PictureLimits& limits = WIDE)
    {
        return Storage::SteppedPosition(position, axis, direction, limits);
    }

    void StepTests()
    {
        Check(Step({0, 0}, PositionAxis::X, 1) == PicturePosition({1, 0}), "x steps up");
        Check(Step({0, 0}, PositionAxis::Y, -1) == PicturePosition({0, -1}), "y steps down");
        Check(Step({3, 4}, PositionAxis::X, 1).Y == 4, "x step keeps y");
        Check(Step({3, 4}, PositionAxis::Y, 1).X == 3, "y step keeps x");
        Check(Step({32, 5}, PositionAxis::X, 1) == PicturePosition({32, 5}), "x upper limit");
        Check(Step({-32, 5}, PositionAxis::X, -1) == PicturePosition({-32, 5}), "x lower limit");
        Check(Step({5, 32}, PositionAxis::Y, 1) == PicturePosition({5, 32}), "y upper limit");
        Check(Step({5, -24}, PositionAxis::Y, -1) == PicturePosition({5, -24}), "y lower limit of 720p");
        Check(Step({31, 0}, PositionAxis::X, 1) == PicturePosition({32, 0}), "step to the limit");
    }

    void LimitTests()
    {
        Check(Step({4, 0}, PositionAxis::X, 1, NARROW) == PicturePosition({4, 0}), "narrow x upper");
        Check(Step({-3, 0}, PositionAxis::X, -1, NARROW) == PicturePosition({-3, 0}), "narrow x lower");
        Check(Step({0, 5}, PositionAxis::Y, 1, NARROW) == PicturePosition({0, 5}), "narrow y upper");
        Check(Step({0, -2}, PositionAxis::Y, -1, NARROW) == PicturePosition({0, -2}), "narrow y lower");
        Check(Step({0, -1}, PositionAxis::Y, -1, NARROW) == PicturePosition({0, -2}), "narrow y to the limit");
        Check(Step({20, 0}, PositionAxis::X, 1, NARROW) == PicturePosition({4, 0}), "outside value goes to the limit");
        Check(Step({20, 0}, PositionAxis::X, -1, NARROW) == PicturePosition({3, 0}), "outside value clamps then steps");
        Check(Step({-20, 0}, PositionAxis::X, 1, NARROW) == PicturePosition({-2, 0}), "low outside value steps");
        Check(Step({0, 30}, PositionAxis::Y, -1, NARROW) == PicturePosition({0, 4}), "y outside value steps");
        Check(Step({20, 9}, PositionAxis::X, 1, NARROW).Y == 9, "other axis keeps its outside value");

        for (const Gs::VideoMode& mode : Gs::VIDEO_MODES)
        {
            const Gs::PictureLimits limits = Gs::PictureLimitsOf(mode);
            const PicturePosition lowest = {limits.Min.X, limits.Min.Y};
            const PicturePosition highest = {limits.Max.X, limits.Max.Y};

            Check(Step(lowest, PositionAxis::X, -1, limits) == lowest, "mode x lower");
            Check(Step(lowest, PositionAxis::Y, -1, limits) == lowest, "mode y lower");
            Check(Step(highest, PositionAxis::X, 1, limits) == highest, "mode x upper");
            Check(Step(highest, PositionAxis::Y, 1, limits) == highest, "mode y upper");
            Check(Step(lowest, PositionAxis::X, 1, limits).X == limits.Min.X + 1, "mode x moves off the lower limit");
            Check(Step(highest, PositionAxis::Y, -1, limits).Y == limits.Max.Y - 1, "mode y moves off the upper limit");
        }
    }

    void TextTests()
    {
        Check(Storage::AxisText({0, 0}, PositionAxis::X).View() == "0", "default text");
        Check(Storage::AxisText({-32, 12}, PositionAxis::X).View() == "-32", "x text");
        Check(Storage::AxisText({-32, 12}, PositionAxis::Y).View() == "12", "y text");
    }
}

int main()
{
    StepTests();
    LimitTests();
    TextTests();

    std::printf(failures == 0 ? "All tests passed\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
