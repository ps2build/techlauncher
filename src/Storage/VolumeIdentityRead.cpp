#include "Storage/VolumeIdentityRead.h"

#include "Core/Log.h"
#include "Storage/Path.h"

#include <dirent.h>
#include <sys/stat.h>

namespace Storage
{
    namespace
    {
        // A root with more entries gives the fingerprint of the first entries.
        constexpr u32 MAX_FINGERPRINT_ENTRIES = 1024;

        bool IsNavigationEntry(const std::string_view name)
        {
            return name == "." || name == "..";
        }

        void AddEntry(RootFingerprint& fingerprint, const Path& root, const char* const name)
        {
            const Path path = JoinPath(root.View(), name);

            struct stat details = {};
            const bool isRead = stat(path.CStr(), &details) == 0;

            const u32 size = isRead ? static_cast<u32>(details.st_size) : 0;
            const u32 modified = isRead && details.st_mtime > 0 ? static_cast<u32>(details.st_mtime) : 0;
            fingerprint.Add(name, size, modified);
        }
    }

    bool ReadVolumeIdentity(const DeviceId device, VolumeIdentity& identity)
    {
        const DeviceInfo& info = Describe(device);
        const Path root(info.Root);

        DIR* const directory = opendir(root.CStr());
        if (directory == nullptr)
        {
            Core::Log("Storage: Failed to read the identity of %s", info.Label);
            return false;
        }

        RootFingerprint fingerprint;
        u32 count = 0;
        while (const dirent* const item = readdir(directory))
        {
            if (IsNavigationEntry(item->d_name)) continue;
            if (count++ == MAX_FINGERPRINT_ENTRIES) break;

            AddEntry(fingerprint, root, item->d_name);
        }

        closedir(directory);

        identity = VolumeIdentity();
        identity.Kind = info.CardPort >= 0 ? VolumeKind::MEMORY_CARD : VolumeKind::FAT;
        identity.Port = info.CardPort >= 0 ? static_cast<u8>(info.CardPort) : 0;
        identity.Fingerprint = fingerprint.Value();
        return true;
    }
}
