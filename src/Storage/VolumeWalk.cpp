#include "Storage/VolumeWalk.h"

#include "Core/Log.h"
#include "Storage/FileName.h"
#include "Storage/IconSys.h"
#include "Storage/TextFile.h"
#include "Storage/WalkRules.h"

#include <iterator>
#include <span>

#include <dirent.h>
#include <sys/stat.h>

namespace Storage
{
    namespace
    {
        // An icon.sys of a normal size has 964 bytes.
        constexpr usize ICON_SYS_CAPACITY = 1024;
        constexpr std::string_view ICON_SYS_NAMES[] = {"icon.sys", "ICON.SYS"};

        constexpr usize PRIORITY_COUNT = std::size(PRIORITY_FOLDERS);
        static_assert(PRIORITY_COUNT == 2);

        bool IsNavigationEntry(const std::string_view name)
        {
            return name == "." || name == "..";
        }

        bool IsMemoryCard(const DeviceId device)
        {
            return device == DeviceId::MEMORY_CARD_1 || device == DeviceId::MEMORY_CARD_2;
        }

        bool IsFolderOnDevice(const Path& path)
        {
            struct stat details = {};
            return stat(path.CStr(), &details) == 0 && S_ISDIR(details.st_mode);
        }

        // Returns the index in `PRIORITY_FOLDERS`, or `PRIORITY_COUNT`. A memory card has case-sensitive names. A FAT
        // device has not.
        usize PriorityIndexOf(const DeviceId device, const std::string_view name)
        {
            for (usize i = 0; i < PRIORITY_COUNT; i++)
            {
                if (IsMemoryCard(device) ? name == PRIORITY_FOLDERS[i] : IsSameName(name, PRIORITY_FOLDERS[i])) return i;
            }

            return PRIORITY_COUNT;
        }

        struct FileDetails
        {
            u32 Size = 0;
            u32 Modified = 0;
        };

        FileDetails DetailsOf(const Path& path)
        {
            struct stat details = {};
            if (stat(path.CStr(), &details) != 0) return {};

            FileDetails result;
            result.Size = static_cast<u32>(details.st_size);
            result.Modified = details.st_mtime > 0 ? static_cast<u32>(details.st_mtime) : 0;
            return result;
        }
    }

    void VolumeWalk::Start(const DeviceId device)
    {
        _stack.Clear();
        _device = device;
        _folders = 0;
        _added = 0;
        _isPartial = false;

        if (!_stack.Push(Describe(device).Root, 0)) Core::Log("Storage: Failed to start the walk of %s", Describe(device).Label);
    }

    WalkStatus VolumeWalk::Step(AppList& found)
    {
        Path folder;
        u8 depth = 0;
        if (!_stack.Pop(folder, depth)) return WalkStatus::DONE;

        ReadFolder(folder, depth, found);

        if (_added >= MAX_APPS_PER_VOLUME)
        {
            _isPartial = true;
            _stack.Clear();
        }

        return _stack.IsEmpty() ? WalkStatus::DONE : WalkStatus::RUNNING;
    }

    void VolumeWalk::ReadFolder(const Path& folder, const u8 depth, AppList& found)
    {
        DIR* const directory = opendir(folder.CStr());
        if (directory == nullptr)
        {
            Core::Log("Storage: Failed to open %s", folder.CStr());
            return;
        }

        _folders++;
        for (Path& slot : _priority) slot.Clear();

        const usize firstApp = found.Count();
        usize added = 0;

        while (const dirent* const item = readdir(directory))
        {
            if (IsNavigationEntry(item->d_name)) continue;
            if (_added + added >= MAX_APPS_PER_VOLUME) break;

            const usize before = found.Count();
            ReadEntry(folder, depth, item->d_name, item->d_type, found);
            added += found.Count() - before;
        }

        closedir(directory);
        _added += added;

        for (usize i = PRIORITY_COUNT; i > 0; i--)
        {
            if (!_priority[i - 1].IsEmpty()) _stack.Push(_priority[i - 1].View(), static_cast<u8>(depth + 1));
        }

        if (added == 1) ApplyFolderTitle(folder, firstApp, found);
    }

    void VolumeWalk::ReadEntry(const Path& folder, const u8 depth, const char* const name, const u8 type,
                               AppList& found)
    {
        const Path path = JoinPath(folder.View(), name);

        if (type != DT_DIR && IsProgram(name))
        {
            AddProgram(path, name, found);
            return;
        }

        if (IsSkippedFolder(name, depth)) return;
        if (type != DT_DIR && (type != DT_UNKNOWN || !IsFolderOnDevice(path))) return;

        if (depth >= MAX_WALK_DEPTH)
        {
            _isPartial = true;
            return;
        }

        const usize priority = depth == 0 ? PriorityIndexOf(_device, name) : PRIORITY_COUNT;
        if (priority < PRIORITY_COUNT)
        {
            _priority[priority] = path;
            return;
        }

        if (!_stack.Push(path.View(), static_cast<u8>(depth + 1))) _isPartial = true;
    }

    void VolumeWalk::AddProgram(const Path& path, const std::string_view fileName, AppList& found)
    {
        const std::string_view name = WithoutProgramEnding(fileName);
        if (path.IsCut() || name.size() > MAX_APP_NAME)
        {
            Core::Log("Storage: Skipped %s, the name is too long", path.CStr());
            return;
        }

        const FileDetails details = DetailsOf(path);

        AppEntry entry;
        entry.Path = path.View();
        entry.Name = name;
        entry.Size = details.Size;
        entry.Modified = details.Modified;
        entry.Device = _device;

        if (!found.Add(entry)) Core::Log("Storage: Failed to add %s", path.CStr());
    }

    bool VolumeWalk::ReadIconSysFile(const Path& folder, IconSys& icon)
    {
        for (const std::string_view name : ICON_SYS_NAMES)
        {
            const Path path = JoinPath(folder.View(), name);
            usize size = 0;
            i32 error = 0;
            const ReadResult result =
                ReadTextFile(path.CStr(), reinterpret_cast<char*>(_iconSys), ICON_SYS_CAPACITY, size, error);

            if (result == ReadResult::MISSING) continue;
            if (result != ReadResult::OK) return false;

            return ParseIconSys(std::span<const u8>(_iconSys, size), icon) == IconSysResult::OK;
        }

        return false;
    }

    // The title of icon.sys names the program of the folder only if the folder has exactly one program.
    void VolumeWalk::ApplyFolderTitle(const Path& folder, const usize firstApp, AppList& found)
    {
        IconSys icon;
        if (!ReadIconSysFile(folder, icon)) return;

        const Core::FixedString<MAX_APP_NAME + 1> title(TitleAsAscii(icon).View());
        if (title.IsEmpty() || title.IsCut()) return;

        AppEntry entry = found.At(firstApp);
        entry.Name = title.View();
        found.Replace(firstApp, entry);
    }
}
