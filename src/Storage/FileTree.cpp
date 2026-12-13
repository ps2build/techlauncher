#include "Storage/FileTree.h"

#include "Core/FixedString.h"
#include "Core/Log.h"

#include <algorithm>
#include <cerrno>

#include <dirent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

namespace Storage
{
    namespace
    {
        using CardName = Core::FixedString<MEMORY_CARD_NAME_LIMIT + 2>;

        // The names of the sub-folders of one memory card folder. One list for each folder level.
        struct SubFolders
        {
            CardName Names[MAX_CARD_SUBFOLDERS];
            usize Count = 0;
        };

        SubFolders levels[MAX_TREE_DEPTH + 2];

        TreeResult MeasureDirectory(const Path& path, u32 depth, u32 relativeLength, TreeStats& stats,
                                    bool (*shouldStop)());

        void AddName(const std::string_view name, const u32 relativeLength, TreeStats& stats)
        {
            stats.LongestName = std::max(stats.LongestName, static_cast<u32>(name.size()));
            stats.LongestRelativePath = std::max(stats.LongestRelativePath, relativeLength);
        }

        TreeResult MeasureEntry(const Path& path, const u32 depth, const u32 relativeLength, TreeStats& stats,
                                bool (*const shouldStop)())
        {
            if (shouldStop != nullptr && shouldStop()) return TreeResult::STOPPED;

            struct stat details = {};
            if (!ReadDetails(path, details)) return TreeResult::FAILED;

            if (!S_ISDIR(details.st_mode))
            {
                stats.Files++;
                stats.Bytes += static_cast<u64>(details.st_size);
                return TreeResult::DONE;
            }

            return MeasureDirectory(path, depth, relativeLength, stats, shouldStop);
        }

        // Reads the entries of a folder. `onEntry` gets each name and returns `DONE` to continue. The folder is open
        // only while the function runs.
        template <typename OnEntry>
        TreeResult ForEachEntry(const Path& path, OnEntry onEntry)
        {
            DIR* const directory = opendir(path.CStr());
            if (directory == nullptr)
            {
                Core::Log("Storage: Failed to open %s", path.CStr());
                return TreeResult::FAILED;
            }

            TreeResult result = TreeResult::DONE;
            for (;;)
            {
                errno = 0;

                const dirent* const item = readdir(directory);
                if (item == nullptr)
                {
                    const int error = errno;
                    if (error == 0) break;

                    Core::Log("Storage: Failed to read folder %s, error %d", path.CStr(), error);
                    result = TreeResult::FAILED;
                    break;
                }

                if (IsNavigationEntry(item->d_name)) continue;

                result = onEntry(std::string_view(item->d_name));
                if (result != TreeResult::DONE) break;
            }

            closedir(directory);
            return result;
        }

        // Holds one folder handle for each level. Not for memory cards.
        TreeResult MeasureNested(const Path& path, const u32 depth, const u32 relativeLength, TreeStats& stats,
                                 bool (*const shouldStop)())
        {
            return ForEachEntry(path, [&](const std::string_view name) {
                const u32 childLength = relativeLength + 1 + static_cast<u32>(name.size());
                AddName(name, childLength, stats);

                return MeasureEntry(JoinPath(path.View(), name), depth + 1, childLength, stats, shouldStop);
            });
        }

        // A memory card reports success from `stat` for a name that does not exist, thus the listing of the parent
        // folder is the check.
        bool IsListedInParent(const Path& path)
        {
            const std::string_view name = NameOf(path.View());
            bool isFound = false;

            ForEachEntry(ParentOf(path.View()), [&](const std::string_view entry) {
                isFound = entry == name;
                return isFound ? TreeResult::STOPPED : TreeResult::DONE;
            });

            return isFound;
        }

        // Closes the folder before it goes into a sub-folder, thus a memory card needs one handle for the whole walk.
        // More than `MAX_CARD_SUBFOLDERS` sub-folders set `IsTooWide` and end the walk.
        TreeResult MeasureCardFolder(const Path& path, const u32 depth, const u32 relativeLength, TreeStats& stats,
                                     bool (*const shouldStop)())
        {
            SubFolders& folders = levels[depth];
            folders.Count = 0;

            const TreeResult listed = ForEachEntry(path, [&](const std::string_view name) {
                if (shouldStop != nullptr && shouldStop()) return TreeResult::STOPPED;

                const u32 childLength = relativeLength + 1 + static_cast<u32>(name.size());
                AddName(name, childLength, stats);

                const Path child = JoinPath(path.View(), name);
                struct stat details = {};
                if (!ReadDetails(child, details)) return TreeResult::FAILED;

                if (!S_ISDIR(details.st_mode))
                {
                    stats.Files++;
                    stats.Bytes += static_cast<u64>(details.st_size);
                    return TreeResult::DONE;
                }

                if (folders.Count >= MAX_CARD_SUBFOLDERS)
                {
                    Core::Log("Storage: %s has more than %u sub-folders, it is not processed", path.CStr(),
                              static_cast<unsigned>(MAX_CARD_SUBFOLDERS));
                    stats.IsTooWide = true;
                    return TreeResult::DONE;
                }

                folders.Names[folders.Count++].Assign(name);
                return TreeResult::DONE;
            });

            if (listed != TreeResult::DONE || stats.IsTooWide) return listed;

            for (usize i = 0; i < folders.Count; i++)
            {
                const std::string_view name = folders.Names[i].View();
                const u32 childLength = relativeLength + 1 + static_cast<u32>(name.size());

                const TreeResult result =
                    MeasureDirectory(JoinPath(path.View(), name), depth + 1, childLength, stats, shouldStop);
                if (result != TreeResult::DONE || stats.IsTooWide) return result;
            }

            return TreeResult::DONE;
        }

        TreeResult MeasureDirectory(const Path& path, const u32 depth, const u32 relativeLength, TreeStats& stats,
                                    bool (*const shouldStop)())
        {
            stats.Folders++;
            stats.Depth = std::max(stats.Depth, depth);
            if (depth > MAX_TREE_DEPTH) return TreeResult::DONE;

            if (IsMemoryCardPath(path.View())) return MeasureCardFolder(path, depth, relativeLength, stats, shouldStop);

            return MeasureNested(path, depth, relativeLength, stats, shouldStop);
        }
    }

    TreeResult MeasureTree(const Path& path, TreeStats& stats, bool (*const shouldStop)())
    {
        stats = TreeStats();
        stats.LongestName = static_cast<u32>(NameOf(path.View()).size());

        return MeasureEntry(path, 0, 0, stats, shouldStop);
    }

    bool PathExists(const Path& path)
    {
        if (IsMemoryCardPath(path.View()) && !IsDeviceRoot(path.View())) return IsListedInParent(path);

        struct stat details = {};
        return stat(path.CStr(), &details) == 0;
    }

    bool IsFile(const Path& path)
    {
        struct stat details = {};
        return stat(path.CStr(), &details) == 0 && S_ISREG(details.st_mode);
    }

    bool MakeFolder(const Path& path)
    {
        if (mkdir(path.CStr(), 0777) == 0) return true;

        Core::Log("Storage: Failed to make the folder %s", path.CStr());
        return false;
    }

    bool FreeSpaceOf(const Path& path, u64& free)
    {
        struct statvfs details = {};
        if (statvfs(path.CStr(), &details) != 0 || details.f_blocks == 0) return false;

        free = static_cast<u64>(details.f_bavail) * static_cast<u64>(details.f_frsize);
        return true;
    }
}
