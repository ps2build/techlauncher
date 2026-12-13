#include "Storage/StoredVideo.h"

#include "Core/Log.h"
#include "Storage/Config.h"
#include "Storage/ConfigText.h"
#include "Storage/Path.h"
#include "Storage/SettingsText.h"
#include "Storage/TextFile.h"

namespace Storage
{
    bool ReadStoredDisplay(const char* const program, Settings& settings)
    {
        if (program == nullptr || !IsHostProgram(program)) return false;

        const Path file = SiblingPath(program, CONFIG_FILE_NAME);
        if (file.IsEmpty() || file.IsCut()) return false;

        static char buffer[MAX_CONFIG_BYTES + 1];
        usize size = 0;
        i32 error = 0;

        if (ReadTextFile(file.CStr(), buffer, MAX_CONFIG_BYTES, size, error) != ReadResult::OK) return false;

        settings = ParseConfigSettings({buffer, size});
        Core::Log("Boot: Stored video mode %s, picture position %d,%d", Gs::ModeOf(settings.Video).Name.data(),
                  static_cast<int>(settings.Position.X), static_cast<int>(settings.Position.Y));
        return true;
    }
}
