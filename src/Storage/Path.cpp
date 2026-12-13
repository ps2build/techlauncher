#include "Storage/Path.h"

namespace Storage
{
    Path JoinPath(const std::string_view folder, const std::string_view name)
    {
        Path path(folder);
        if (!folder.ends_with('/')) path.Append("/");

        path.Append(name);
        return path;
    }

    Path ParentOf(const std::string_view path)
    {
        if (IsDeviceRoot(path)) return Path();

        const usize slash = path.rfind('/');
        const std::string_view parent = path.substr(0, slash);

        // The parent of "mc0:/APPS" is the root "mc0:/", which keeps its '/'.
        if (parent.ends_with(':')) return Path(path.substr(0, slash + 1));

        return Path(parent);
    }

    bool IsDeviceRoot(const std::string_view path)
    {
        return path.ends_with(":/");
    }

    bool FindDevice(const std::string_view path, DeviceId& id)
    {
        for (usize i = 0; i < DEVICE_COUNT; i++)
        {
            const DeviceId candidate = static_cast<DeviceId>(i);
            if (!path.starts_with(Describe(candidate).Root)) continue;

            id = candidate;
            return true;
        }

        return false;
    }

    bool IsMemoryCardPath(const std::string_view path)
    {
        DeviceId id = DeviceId::USB;
        return FindDevice(path, id) && Describe(id).CardPort >= 0;
    }

    bool IsWritablePath(const std::string_view path)
    {
        DeviceId id = DeviceId::USB;
        return !FindDevice(path, id) || Describe(id).IsWritable;
    }

    bool HasDevicePrefix(const std::string_view path)
    {
        const usize colon = path.find(':');
        if (colon == std::string_view::npos || colon == 0) return false;

        return path.substr(0, colon).find_first_of("/\\") == std::string_view::npos;
    }

    bool IsHostProgram(const std::string_view program)
    {
        return program.starts_with("host:");
    }

    Path SiblingPath(const std::string_view program, const std::string_view name)
    {
        if (!HasDevicePrefix(program)) return Path();

        const usize colon = program.find(':');
        const usize separator = program.find_last_of("/\\");
        Path path;

        if (separator == std::string_view::npos)
        {
            path.Assign(program.substr(0, colon + 1));
        }
        else if (separator == colon + 1)
        {
            path.Assign(program.substr(0, separator + 1));
        }
        else
        {
            path.Assign(program.substr(0, separator));
            path.Append(program.substr(separator, 1));
        }

        path.Append(name);
        return path;
    }

    std::string_view FoldersOf(const std::string_view path)
    {
        const usize colon = path.find(':');
        if (colon == std::string_view::npos) return path;

        usize start = colon + 1;
        if (start < path.size() && (path[start] == '/' || path[start] == '\\')) start++;

        return path.substr(start);
    }

    std::string_view NameOf(const std::string_view path)
    {
        return path.substr(path.find_last_of("/\\:") + 1);
    }
}
