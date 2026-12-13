#include "Storage/TreeSupport.h"

#include "Core/Log.h"

#include <unistd.h>

namespace Storage
{
    bool IsNavigationEntry(const std::string_view name)
    {
        return name == "." || name == "..";
    }

    bool ReadDetails(const Path& path, EntryInfo& info)
    {
        if (ReadEntryInfo(path, info)) return true;

        Core::Log("Storage: Failed to read %s", path.CStr());
        return false;
    }

    void ReportTransfer(const Transfer& transfer, const Path& file)
    {
        if (transfer.OnProgress != nullptr) transfer.OnProgress(NameOf(file.View()), transfer.BytesDone);
    }

    bool IsStopRequested(const Transfer& transfer)
    {
        return transfer.ShouldStop != nullptr && transfer.ShouldStop();
    }

    bool RemoveFileEntry(const char* const path)
    {
        if (unlink(path) != 0) return false;

        // The status call of the memory card driver reports a folder for a path that does not exist.
        FolderReader folder;
        if (!folder.Open(Path(path))) return true;

        folder.Close();
        return rmdir(path) == 0;
    }
}
