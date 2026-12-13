#include "Platform/Clock.h"

#include "Core/Log.h"
#include "Platform/Lock.h"

#include <kernel.h>
#include <libcdvd.h>
#include <osd_config.h>

namespace Platform
{
    namespace
    {
        constexpr u32 HOURS_PER_DAY = 24;
        constexpr u32 MINUTES_PER_HOUR = 60;

        // The clock chip reports a stopped clock or a failed command in these bits of the status. A weak battery
        // (`CdlRTCStatClockBatteryMonitoringVoltageProblem`) does not stop the time, thus it is not here.
        constexpr u8 UNTRUSTED_STATUS = CdlRTCStatClockStopDetected | CdlRTCStatCTLRegProblem | CdlRTCStatCommandError;

        bool isStarted = false;

        // The lock guards `published` and `publishedVersion`. The frame thread owns `current`.
        Lock lock;
        TimeOfDay published;
        volatile u32 publishedVersion = 0;

        TimeOfDay current;
        u32 currentVersion = 0;

        u32 FromBcd(const u8 value)
        {
            return (value >> 4) * 10u + (value & 0x0Fu);
        }

        bool Equals(const TimeOfDay& left, const TimeOfDay& right)
        {
            return left.IsValid == right.IsValid && left.Hour == right.Hour && left.Minute == right.Minute;
        }

        // A console that did not fill in its configuration has the version 0. The SDK then reports the Japan time zone
        // and no daylight saving. A very early Japanese console has the version 0 too. It shows no clock.
        bool IsConfigTrusted()
        {
            ConfigParam config = {};
            GetOsdConfigParam(&config);

            return IsEarlyJap(config) == 0;
        }

        // The clock of the console runs in Japan time and in BCD.
        TimeOfDay ReadLocalTime()
        {
            if (!IsConfigTrusted()) return {};

            sceCdCLOCK clock = {};
            if (!sceCdReadClock(&clock) || (clock.stat & UNTRUSTED_STATUS) != 0) return {};

            configConvertToLocalTime(&clock);

            const u32 hour = FromBcd(clock.hour);
            const u32 minute = FromBcd(clock.minute);
            if (hour >= HOURS_PER_DAY || minute >= MINUTES_PER_HOUR) return {};

            return {true, static_cast<u8>(hour), static_cast<u8>(minute)};
        }

        void Publish(const TimeOfDay& time)
        {
            const ScopedLock scope(lock);

            if (Equals(published, time)) return;

            published = time;
            publishedVersion = publishedVersion + 1;
        }
    }

    void StartClock()
    {
        if (isStarted) return;

        if (!sceCdInit(CDVD_INIT_NOCHECK))
        {
            Core::Log("Clock: Failed to start the CD/DVD library");
            return;
        }

        isStarted = true;
    }

    void ReadClock()
    {
        if (!isStarted) return;

        Publish(ReadLocalTime());
    }

    i32 LocalUtcOffsetMinutes()
    {
        const i32 daylightMinutes = configIsDaylightSavingEnabled() != 0 ? 60 : 0;

        return configGetTimezone() + daylightMinutes;
    }

    TimeOfDay CurrentTime()
    {
        if (currentVersion == publishedVersion) return current;

        const ScopedLock scope(lock);

        current = published;
        currentVersion = publishedVersion;
        return current;
    }
}
