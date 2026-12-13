#include "Storage/InputScriptLoad.h"

#include "Core/Log.h"
#include "Platform/InputScriptPlayer.h"
#include "Storage/Path.h"
#include "Storage/TextFile.h"

namespace Storage
{
    namespace
    {
        constexpr std::string_view FILE_NAME = "input.script";

        Path file;
        bool isWanted = false;
        char readBuffer[Platform::MAX_SCRIPT_BYTES + 1];
        Platform::Script script;

        void LogErrors()
        {
            const usize listed =
                script.ErrorCount < Platform::MAX_SCRIPT_ERRORS ? script.ErrorCount : Platform::MAX_SCRIPT_ERRORS;

            for (usize i = 0; i < listed; i++)
            {
                Core::Log("Script: Line %u is not valid and is skipped", static_cast<unsigned>(script.ErrorLines[i]));
            }

            if (script.ErrorCount > listed)
            {
                Core::Log("Script: %u more lines are not valid", static_cast<unsigned>(script.ErrorCount - listed));
            }
        }

        bool ReadScriptFile(usize& size)
        {
            i32 error = 0;
            const ReadResult result = ReadTextFile(file.CStr(), readBuffer, Platform::MAX_SCRIPT_BYTES, size, error);

            if (result == ReadResult::OK) return true;

            if (result == ReadResult::MISSING)
                Core::Log("Script: %s does not exist", file.CStr());
            else if (result == ReadResult::TOO_LARGE)
                Core::Log("Script: %s is larger than %u bytes and is not used", file.CStr(),
                          static_cast<unsigned>(Platform::MAX_SCRIPT_BYTES));
            else
                Core::Log("Script: Failed to read %s (errno %d)", file.CStr(), static_cast<int>(error));

            return false;
        }
    } // namespace

    void StartInputScript(const char* const program)
    {
        isWanted = Platform::INPUT_SCRIPT_ENABLED && program != nullptr && IsHostProgram(program);
        if (isWanted) file = SiblingPath(program, FILE_NAME);
    }

    void ServiceInputScript()
    {
        if (!isWanted) return;

        isWanted = false;

        usize size = 0;
        if (!ReadScriptFile(size)) return;

        Platform::ParseScript({readBuffer, size}, script);
        LogErrors();
        Platform::StartScript(script);
    }
} // namespace Storage
