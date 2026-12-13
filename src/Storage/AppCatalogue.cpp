#include "Storage/AppCatalogue.h"

#include "Platform/Lock.h"

namespace Storage
{
    namespace
    {
        // The lock guards `published` and `publishedVersion`. The frame thread owns `current`.
        Platform::Lock lock;
        std::shared_ptr<const AppCatalogue> published;
        volatile u32 publishedVersion = 0;

        std::shared_ptr<const AppCatalogue> current;
        u32 currentVersion = 0;

        const AppCatalogue& Empty()
        {
            static const AppCatalogue empty;
            return empty;
        }
    }

    void PublishApps(std::shared_ptr<const AppCatalogue> apps)
    {
        const Platform::ScopedLock scope(lock);

        published = std::move(apps);
        publishedVersion = publishedVersion + 1;
    }

    u32 TakePublishedApps(std::shared_ptr<const AppCatalogue>& apps)
    {
        const Platform::ScopedLock scope(lock);

        apps = published;
        return publishedVersion;
    }

    u32 PublishedAppsVersion()
    {
        return publishedVersion;
    }

    bool UpdateAppCatalogue()
    {
        if (currentVersion == publishedVersion) return false;

        const Platform::ScopedLock scope(lock);

        current = published;
        currentVersion = publishedVersion;
        return true;
    }

    const AppCatalogue& CurrentApps()
    {
        return current ? *current : Empty();
    }

    u32 CurrentAppsVersion()
    {
        return currentVersion;
    }
}
