#include "Core/Log.h"
#include "Launch/LaunchArgs.h"
#include "Storage/Path.h"
#include "Storage/TextFile.h"

#include <cstring>

namespace Launch
{
    namespace
    {
        constexpr std::string_view SIDECAR_ENDING = ".arg";

        char fileBuffer[MAX_LAUNCH_ARGS_FILE_SIZE + 1];
    }

    void ReadLaunchArgs(const char* const path, LaunchArgs& args)
    {
        ClearLaunchArgs(args);

        Storage::Path sidecar(path);
        sidecar.Append(SIDECAR_ENDING);
        if (sidecar.IsCut()) return;

        usize size = 0;
        i32 error = 0;
        const Storage::ReadResult read =
            Storage::ReadTextFile(sidecar.CStr(), fileBuffer, MAX_LAUNCH_ARGS_FILE_SIZE, size, error);

        if (read == Storage::ReadResult::MISSING) return;
        if (read != Storage::ReadResult::OK)
        {
            Core::Log("Launch: Cannot read %s (%d)", sidecar.CStr(), static_cast<int>(error));
            return;
        }

        LaunchArgsResult result = ParseLaunchArgs(std::string_view(fileBuffer, size), args);
        if (result == LaunchArgsResult::OK) result = CheckLoaderPayload(std::strlen(path), args);
        if (result == LaunchArgsResult::OK) return;

        ClearLaunchArgs(args);
        Core::Log("Launch: Skipped %s: %s", sidecar.CStr(), DescribeLaunchArgsResult(result));
    }
}
