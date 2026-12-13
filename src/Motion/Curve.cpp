#include "Motion/Curve.h"

#include <cmath>

namespace Motion
{
    namespace
    {
        constexpr int NEWTON_STEPS = 8;
        constexpr int BISECTION_STEPS = 32;
        constexpr float NEWTON_TOLERANCE = 1e-6f;
        constexpr float MIN_SLOPE = 1e-6f;

        // One axis of the bezier curve with the end points 0 and 1, and the control points `first` and `second`.
        float Axis(const float first, const float second, const float t)
        {
            const float rest = 1.0f - t;

            return 3.0f * rest * rest * t * first + 3.0f * rest * t * t * second + t * t * t;
        }

        float AxisSlope(const float first, const float second, const float t)
        {
            const float rest = 1.0f - t;

            return 3.0f * rest * rest * first + 6.0f * rest * t * (second - first) + 3.0f * t * t * (1.0f - second);
        }

        // The curve parameter at which the horizontal axis has the value `x`.
        float ParameterAt(const Curve& curve, const float x)
        {
            float t = x;

            for (int i = 0; i < NEWTON_STEPS; i++)
            {
                const float error = Axis(curve.X1, curve.X2, t) - x;
                if (std::fabs(error) < NEWTON_TOLERANCE) return t;

                const float slope = AxisSlope(curve.X1, curve.X2, t);
                if (std::fabs(slope) < MIN_SLOPE) break;

                t -= error / slope;
            }

            float low = 0.0f;
            float high = 1.0f;
            t = x;

            for (int i = 0; i < BISECTION_STEPS; i++)
            {
                const float value = Axis(curve.X1, curve.X2, t);
                if (std::fabs(value - x) < NEWTON_TOLERANCE) break;

                if (value < x)
                {
                    low = t;
                }
                else
                {
                    high = t;
                }

                t = (low + high) * 0.5f;
            }

            return t;
        }
    }

    float Ease(const Curve& curve, const float progress)
    {
        if (progress <= 0.0f) return 0.0f;
        if (progress >= 1.0f) return 1.0f;
        if (curve.X1 == curve.Y1 && curve.X2 == curve.Y2) return progress;

        return Axis(curve.Y1, curve.Y2, ParameterAt(curve, progress));
    }

    float Swing(const Curve& curve, const float progress)
    {
        if (progress < 0.5f) return Ease(curve, progress * 2.0f);

        return 1.0f - Ease(curve, progress * 2.0f - 1.0f);
    }
}
