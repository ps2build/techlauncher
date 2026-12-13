#include "Storage/TreeSupport.h"

#include "Core/Log.h"

#include <sys/stat.h>

namespace Storage
{
    bool IsNavigationEntry(const std::string_view name)
    {
        return name == "." || name == "..";
    }

    bool ReadDetails(const Path& path, struct stat& details)
    {
        if (stat(path.CStr(), &details) == 0) return true;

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
}
