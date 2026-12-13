#include "Storage/FolderAccess.h"

namespace Storage
{
    DriverStyle StyleOfPath(const Path& path)
    {
        DeviceId device = DeviceId::MEMORY_CARD_1;
        if (!FindDevice(path.View(), device)) return DriverStyle::BASIC;

        return StyleOf(device);
    }

    bool ReadEntryInfo(const Path& path, EntryInfo& info)
    {
        Platform::IopStat stat;
        if (!Platform::ReadIopStat(path.CStr(), stat)) return false;

        info = InfoOf(StyleOfPath(path), stat);
        return true;
    }

    bool FolderReader::Open(const Path& path)
    {
        Close();

        _style = StyleOfPath(path);
        return Platform::OpenIopFolder(path.CStr(), FolderLayoutOf(_style), _folder);
    }

    FolderRead FolderReader::Next()
    {
        switch (Platform::ReadIopFolder(_folder, _entry))
        {
        case Platform::IopReadResult::ENTRY: return FolderRead::ENTRY;
        case Platform::IopReadResult::END: return FolderRead::END;
        case Platform::IopReadResult::FAILED: break;
        }

        return FolderRead::FAILED;
    }

    void FolderReader::Close()
    {
        Platform::CloseIopFolder(_folder);
    }
}
