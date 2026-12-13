#pragma once

#include "Core/Types.h"
#include "Platform/IopFile.h"
#include "Storage/EntryKind.h"
#include "Storage/Path.h"

namespace Storage
{
    // The worker thread calls all functions here.

    // Reads the kind, the size and the date of a path with one call to the IOP. Returns false if the device gave no
    // status. A memory card gives a status for a name that does not exist.
    [[nodiscard]] bool ReadEntryInfo(const Path& path, EntryInfo& info);

    enum class FolderRead : u8
    {
        ENTRY,
        END,
        FAILED,
    };

    // Reads the entries of one folder in the order of the device. The function gives the real name and kind of each
    // entry on every device. The names "." and ".." are in the list of some devices.
    class FolderReader
    {
    public:
        FolderReader() = default;
        ~FolderReader() { Close(); }
        FolderReader(const FolderReader&) = delete;
        FolderReader& operator=(const FolderReader&) = delete;

        // Returns false if the folder does not open.
        [[nodiscard]] bool Open(const Path& path);

        // The entry stays valid until the next call of `Next` or `Close`.
        [[nodiscard]] FolderRead Next();

        void Close();

        [[nodiscard]] bool IsOpen() const { return _folder.Handle >= 0; }
        [[nodiscard]] const char* Name() const { return _entry.Name; }
        [[nodiscard]] EntryKind Kind() const { return KindOfMode(_style, _entry.Stat.Mode); }

    private:
        Platform::IopFolder _folder;
        DriverStyle _style = DriverStyle::BASIC;
        Platform::IopEntry _entry;
    };

    // The style of the driver for the device of the path. A path of an unknown device has the basic style.
    [[nodiscard]] DriverStyle StyleOfPath(const Path& path);
}
