#pragma once

#include "Storage/AppList.h"
#include "Storage/EntryKind.h"
#include "Storage/FolderStack.h"

namespace Storage
{
    struct IconSys;

    // The deepest folder that a walk reads. The device root is depth 0.
    inline constexpr u8 MAX_WALK_DEPTH = 8;

    enum class WalkStatus : u8
    {
        RUNNING,
        DONE,
    };

    // A walk of one device. The worker thread calls all functions. A walk reads one folder in each step and keeps the
    // folders that are left, thus the caller can stop between two steps and go on later.
    class VolumeWalk
    {
    public:
        // Starts a new walk. The folders that the walk had left are dropped.
        void Start(DeviceId device);

        // Reads one folder and adds its programs to `found`. Folders in the device root named in `PRIORITY_FOLDERS` come
        // first.
        WalkStatus Step(AppList& found);

        [[nodiscard]] DeviceId Device() const { return _device; }

        // The number of folders that the walk opened.
        [[nodiscard]] u32 Folders() const { return _folders; }

        // True if the walk stopped at the depth limit or at the limit of programs.
        [[nodiscard]] bool IsPartial() const { return _isPartial; }

    private:
        void ReadFolder(const Path& folder, u8 depth, AppList& found);
        void ReadEntry(const Path& folder, u8 depth, const char* name, EntryKind kind, AppList& found);
        void AddProgram(const Path& path, std::string_view fileName, AppList& found);
        void ApplyFolderTitle(const Path& folder, usize firstApp, AppList& found);
        bool ReadIconSysFile(const Path& folder, IconSys& icon);

        FolderStack _stack;
        DeviceId _device = DeviceId::MEMORY_CARD_1;
        u32 _folders = 0;
        usize _added = 0;
        bool _isPartial = false;

        // The priority folders of the root that the current read found. The slot is empty if the folder was not found.
        Path _priority[2];

        u8 _iconSys[1025];
    };
}
