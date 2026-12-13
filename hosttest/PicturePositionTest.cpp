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

    void StepTests()
    {
        Check(Storage::SteppedPosition({0, 0}, PositionAxis::X, 1) == PicturePosition({1, 0}), "x steps up");
        Check(Storage::SteppedPosition({0, 0}, PositionAxis::Y, -1) == PicturePosition({0, -1}), "y steps down");
        Check(Storage::SteppedPosition({3, 4}, PositionAxis::X, 1).Y == 4, "x step keeps y");
        Check(Storage::SteppedPosition({3, 4}, PositionAxis::Y, 1).X == 3, "y step keeps x");
        Check(Storage::SteppedPosition({32, 5}, PositionAxis::X, 1) == PicturePosition({32, 5}), "x upper limit");
        Check(Storage::SteppedPosition({-32, 5}, PositionAxis::X, -1) == PicturePosition({-32, 5}), "x lower limit");
        Check(Storage::SteppedPosition({5, 32}, PositionAxis::Y, 1) == PicturePosition({5, 32}), "y upper limit");
        Check(Storage::SteppedPosition({5, -32}, PositionAxis::Y, -1) == PicturePosition({5, -32}), "y lower limit");
        Check(Storage::SteppedPosition({31, 0}, PositionAxis::X, 1) == PicturePosition({32, 0}), "step to the limit");
    }

    void TextTests()
    {
        Check(Storage::PositionText({0, 0}).View() == "0, 0", "default text");
        Check(Storage::PositionText({-32, 12}).View() == "-32, 12", "text of the position");
        Check(Storage::AxisText({-32, 12}, PositionAxis::X).View() == "-32", "x text");
        Check(Storage::AxisText({-32, 12}, PositionAxis::Y).View() == "12", "y text");
    }
}

int main()
{
    StepTests();
    TextTests();

    std::printf(failures == 0 ? "All tests passed\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
