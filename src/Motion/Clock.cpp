#include "Motion/Clock.h"

namespace Motion
{
    namespace
    {
        constexpr u32 MAX_STEP = 4;

        float rate = 59.94f;
        Field now = 0;
        Field wallNow = 0;
        u32 lastStep = 0;
    }

    void SetFieldRate(const float fieldsPerSecond)
    {
        rate = fieldsPerSecond;
    }

    void Tick(const u32 elapsedFields)
    {
        lastStep = elapsedFields < MAX_STEP ? elapsedFields : MAX_STEP;
        now += lastStep;
        wallNow += elapsedFields;
    }

    Field Now()
    {
        return now;
    }

    Field WallNow()
    {
        return wallNow;
    }

    float FieldsIn(const float seconds)
    {
        return seconds * rate;
    }

    float StepSeconds()
    {
        return static_cast<float>(lastStep) / rate;
    }

    float SecondsIn(const float fields)
    {
        return fields / rate;
    }
}
