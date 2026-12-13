#include "Storage/TreeDelete.h"

#include "Core/FixedString.h"
#include "Core/Log.h"
#include "Storage/Path.h"
#include "Storage/TransferRules.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Storage
{
    namespace
    {
        constexpr usize MAX_FRAMES = MAX_TREE_DEPTH + 1;

        using EntryName = Core::FixedString<128>;

        struct Frame
        {
            Path Folder;

            // The first entry of the previous read. A removal must change the first entry.
            EntryName Previous;
        };

        // The path of one frame is 272 bytes and the name is 144 bytes, thus all frames are static.
        Frame frames[MAX_FRAMES];
        usize frameCount = 0;

        // The entry that `StepDelete` removes next.
        bool hasEntry = false;
        Path entry;

        void Reset()
        {
            frameCount = 0;
            hasEntry = false;
        }

        // Returns false if the folder cannot be read. `isFound` is false if the folder is empty.
        bool FirstEntryOf(const Path& folder, EntryName& name, bool& isFound)
        {
            DIR* const directory = opendir(folder.CStr());
            if (directory == nullptr)
            {
                Core::Log("Storage: Failed to open %s", folder.CStr());
                return false;
            }

            isFound = false;
            while (const dirent* const item = readdir(directory))
            {
                if (IsNavigationEntry(item->d_name)) continue;

                name.Assign(item->d_name);
                isFound = true;
                break;
            }

            closedir(directory);
            return !name.IsCut();
        }

        // The fileio service of the IOP falls through from remove to mkdir, thus a removed file on "host:" comes back as
        // an empty folder.
        bool RemoveStrayFolder(const Path& path)
        {
            struct stat details = {};
            if (stat(path.CStr(), &details) != 0 || !S_ISDIR(details.st_mode)) return true;

            return rmdir(path.CStr()) == 0;
        }

        TreeResult RemoveFile(const Path& path, const u64 size, Transfer& transfer)
        {
            ReportTransfer(transfer, path);

            if (unlink(path.CStr()) != 0 || (IsHostProgram(path.View()) && !RemoveStrayFolder(path)))
            {
                Core::Log("Storage: Failed to remove %s", path.CStr());
                return TreeResult::FAILED;
            }

            transfer.BytesDone += size;
            ReportTransfer(transfer, path);
            return frameCount == 0 ? TreeResult::DONE : TreeResult::PENDING;
        }

        TreeResult PushFolder(const Path& path)
        {
            if (frameCount >= MAX_FRAMES)
            {
                Core::Log("Storage: %s is deeper than %u levels and is not removed", path.CStr(),
                          static_cast<unsigned>(MAX_TREE_DEPTH));
                return TreeResult::FAILED;
            }

            frames[frameCount].Folder = path;
            frames[frameCount].Previous.Clear();
            frameCount++;
            return TreeResult::PENDING;
        }

        TreeResult RemoveEntry(Transfer& transfer)
        {
            hasEntry = false;

            if (entry.IsCut())
            {
                Core::Log("Storage: The path %s is too long and is not removed", entry.CStr());
                return TreeResult::FAILED;
            }

            struct stat details = {};
            if (!ReadDetails(entry, details)) return TreeResult::FAILED;

            if (S_ISDIR(details.st_mode)) return PushFolder(entry);

            return RemoveFile(entry, static_cast<u64>(details.st_size), transfer);
        }

        TreeResult PopFolder()
        {
            Frame& frame = frames[frameCount - 1];

            if (rmdir(frame.Folder.CStr()) != 0)
            {
                Core::Log("Storage: Failed to remove folder %s", frame.Folder.CStr());
                return TreeResult::FAILED;
            }

            frameCount--;
            return frameCount == 0 ? TreeResult::DONE : TreeResult::PENDING;
        }

        // The function reads the first entry again after each removal. A device can lose its place in a folder that
        // changes while the function reads it.
        TreeResult TakeNextEntry()
        {
            Frame& frame = frames[frameCount - 1];

            EntryName name;
            bool isFound = false;
            if (!FirstEntryOf(frame.Folder, name, isFound)) return TreeResult::FAILED;
            if (!isFound) return PopFolder();

            if (name.View() == frame.Previous.View())
            {
                Core::Log("Storage: %s is still in %s after the removal", name.CStr(), frame.Folder.CStr());
                return TreeResult::FAILED;
            }

            frame.Previous = name;
            entry = JoinPath(frame.Folder.View(), name.View());
            hasEntry = true;
            return TreeResult::PENDING;
        }
    }

    void BeginDelete(const Path& path)
    {
        Reset();
        entry = path;
        hasEntry = true;
    }

    TreeResult StepDelete(Transfer& transfer)
    {
        if (IsStopRequested(transfer))
        {
            Reset();
            return TreeResult::STOPPED;
        }

        const TreeResult result = hasEntry ? RemoveEntry(transfer) : TakeNextEntry();
        if (result != TreeResult::PENDING) Reset();

        return result;
    }

    void CancelDelete()
    {
        Reset();
    }

    TreeResult RemoveTree(const Path& path, bool (*const shouldStop)())
    {
        Transfer transfer;
        transfer.ShouldStop = shouldStop;
        BeginDelete(path);

        TreeResult result = TreeResult::PENDING;
        while (result == TreeResult::PENDING)
        {
            result = StepDelete(transfer);
        }

        return result;
    }
}
