#include "Storage/Settings.h"

#include "Platform/Lock.h"
#include "Storage/SettingsMerge.h"

namespace Storage
{
    namespace
    {
        // Only the frame thread uses these values.
        Settings current;
        u32 changedFields = 0;
        u32 seenLoadedVersion = 0;

        // The lock guards the values that the two threads share: `requested` and `requestedVersion` go to the worker,
        // `loaded` and `loadedVersion` come from it.
        Platform::Lock lock;
        Settings requested;
        volatile u32 requestedVersion = 0;
        Settings loaded;
        volatile u32 loadedVersion = 0;

        // Only the worker uses this value.
        u32 writtenVersion = 0;
    }

    const Settings& CurrentSettings()
    {
        return current;
    }

    void ChangeSettings(const Settings& settings)
    {
        changedFields |= ChangedFields(current, settings);
        current = settings;

        const Platform::ScopedLock scope(lock);

        requested = settings;
        requestedVersion = requestedVersion + 1;
    }

    void UpdateSettings()
    {
        if (loadedVersion == seenLoadedVersion) return;

        const Platform::ScopedLock scope(lock);

        seenLoadedVersion = loadedVersion;
        if (changedFields == 0)
        {
            current = loaded;
            return;
        }

        // The worker has the settings that the user changed, with the defaults in the other fields. It must write the
        // merged settings.
        current = MergeLoadedSettings(current, loaded, changedFields);
        requested = current;
        requestedVersion = requestedVersion + 1;
    }

    bool AreSettingsLoaded()
    {
        return seenLoadedVersion != 0;
    }

    void PublishLoadedSettings(const Settings& settings)
    {
        const Platform::ScopedLock scope(lock);

        loaded = settings;
        loadedVersion = loadedVersion + 1;
    }

    bool TakeRequestedSettings(Settings& settings, u32& version)
    {
        const Platform::ScopedLock scope(lock);

        if (requestedVersion == 0) return false;

        settings = requested;
        version = requestedVersion;
        return true;
    }

    bool AreSettingsPending()
    {
        return requestedVersion != writtenVersion;
    }

    void MarkSettingsWritten(const u32 version)
    {
        writtenVersion = version;
    }
}
