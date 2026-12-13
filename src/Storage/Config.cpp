#include "Storage/Config.h"

#include "Core/Log.h"
#include "Platform/Lock.h"
#include "Storage/ConfigText.h"
#include "Storage/FileName.h"
#include "Storage/FileSize.h"
#include "Storage/Monitor.h"
#include "Storage/Pins.h"
#include "Storage/Retry.h"
#include "Storage/Settings.h"
#include "Storage/SettingsText.h"
#include "Storage/TextFile.h"

namespace Storage
{
    namespace
    {
        constexpr std::string_view FILE_NAME = CONFIG_FILE_NAME;

        // A file on a device that the monitor does not know gets this many read tries. A worker tick is 20 ms.
        constexpr u32 DIRECT_READ_TRIES = 3;
        constexpr u32 DIRECT_RETRY_TICKS = 25;

        // Set by `StartConfig` before the worker runs. `isFileDeviceKnown` is true if `fileDevice` is the device of
        // the file.
        Path file;
        DeviceId fileDevice = DeviceId::MEMORY_CARD_1;
        bool isFileDeviceKnown = false;
        bool hasFile = false;

        // The lock guards the values that the two threads share: `requested` and `requestedVersion` go to the worker,
        // `loaded`, `loadedCount` and `loadedVersion` come from it.
        Platform::Lock lock;
        PinFiles requested;
        volatile u32 requestedVersion = 0;
        Pin loaded[MAX_PINS];
        usize loadedCount = 0;
        volatile u32 loadedVersion = 0;

        // Only the worker uses these values.
        ConfigText document;
        char readBuffer[MAX_CONFIG_BYTES + 1];
        PinFiles workerPins;
        Pin workerLoaded[MAX_PINS];
        ConfigText pinText;
        ConfigText workerText;
        Settings workerSettings;

        // True when the file was read, or when the device said that it does not exist. The worker writes only then.
        bool isRead = false;
        bool isWritable = true;
        bool isReadFailureLogged = false;
        bool isWriteFailureLogged = false;
        u32 writtenVersion = 0;
        Retry readRetry;
        Retry writeRetry;
        u32 directReadTries = 0;
        u32 directWaitTicks = 0;

        // Only the frame thread uses these values.
        bool isMerged = false;
        bool isSaveNeeded = false;
        bool isUnreadSaveLogged = false;
        u32 savedPinVersion = 0;
        Pin combined[MAX_PINS * 2];

        bool IsFileDeviceReady()
        {
            return IsReadable(StateOf(fileDevice));
        }

        Pin ResolvePin(const Path& path)
        {
            Pin pin;
            pin.File = path;
            pin.Name.Assign(WithoutProgramEnding(NameOf(path.View())));
            pin.HasDevice = FindDevice(path.View(), pin.Device);

            if (!pin.HasDevice || IsReadable(StateOf(pin.Device))) pin.Size = SizeOfFile(path.CStr());

            return pin;
        }

        void LogReadFailure(const i32 error)
        {
            if (isReadFailureLogged) return;

            isReadFailureLogged = true;
            Core::Log("Config: Failed to read %s (errno %d), pins stay in memory and the file is not written",
                      file.CStr(), static_cast<int>(error));
        }

        ReadResult ReadDocument()
        {
            usize size = 0;
            i32 error = 0;
            const ReadResult result = ReadTextFile(file.CStr(), readBuffer, MAX_CONFIG_BYTES, size, error);

            if (IsNoDeviceError(file.View(), error)) NoteHostUnavailable();

            if (result == ReadResult::FAILED)
            {
                LogReadFailure(error);
                return result;
            }

            isReadFailureLogged = false;
            document.Clear();
            workerPins.Count = 0;
            workerSettings = Settings();

            if (result == ReadResult::MISSING)
            {
                Core::Log("Config: %s does not exist yet", file.CStr());
                return result;
            }

            if (result == ReadResult::TOO_LARGE)
            {
                Core::Log("Config: %s is larger than %u bytes and is not used", file.CStr(),
                          static_cast<unsigned>(MAX_CONFIG_BYTES));
                isWritable = false;
                return result;
            }

            document.Assign({readBuffer, size});
            ParseConfigPins(document.View(), workerPins);
            workerSettings = ParseConfigSettings(document.View());
            Core::Log("Config: Read %u pins from %s", static_cast<unsigned>(workerPins.Count), file.CStr());
            return result;
        }

        void PublishLoaded()
        {
            for (usize i = 0; i < workerPins.Count; i++)
            {
                workerLoaded[i] = ResolvePin(workerPins.Files[i]);
            }

            PublishLoadedSettings(workerSettings);

            const Platform::ScopedLock scope(lock);

            for (usize i = 0; i < workerPins.Count; i++)
            {
                loaded[i] = workerLoaded[i];
            }

            loadedCount = workerPins.Count;
            loadedVersion = loadedVersion + 1;
        }

        // A known device is read when it is ready. Another device is read at once, with a pause between the tries.
        bool IsReadDue()
        {
            if (!readRetry.IsDue(isFileDeviceKnown, IsFileDeviceReady())) return false;

            if (isFileDeviceKnown) return IsFileDeviceReady();

            if (directWaitTicks == 0) return true;

            directWaitTicks--;
            return false;
        }

        // A file on another device that is missing is read again until the tries are used.
        bool IsReadFinal(const ReadResult result)
        {
            if (isFileDeviceKnown || result != ReadResult::MISSING) return true;

            directReadTries++;
            directWaitTicks = DIRECT_RETRY_TICKS;
            return directReadTries == DIRECT_READ_TRIES;
        }

        void ServiceRead()
        {
            if (isRead || !IsReadDue()) return;

            const ReadResult result = ReadDocument();
            if (result == ReadResult::FAILED)
            {
                readRetry.Fail();
                return;
            }

            readRetry.Clear();
            if (!IsReadFinal(result)) return;

            PublishLoaded();
            isRead = true;
        }

        void LogWriteFailure()
        {
            if (isWriteFailureLogged) return;

            isWriteFailureLogged = true;
            Core::Log("Config: Failed to write %s, pins stay in memory", file.CStr());
        }

        // Returns true if the version counts as written: the file has the text, or the text cannot be built.
        bool WritePins()
        {
            if (!BuildConfigText(document.View(), workerPins, pinText) ||
                !BuildSettingsText(pinText.View(), workerSettings, workerText))
            {
                Core::Log("Config: The pins and settings do not fit in %u bytes, %s is not written",
                          static_cast<unsigned>(MAX_CONFIG_BYTES), file.CStr());
                return true;
            }

            if (workerText.View() == document.View()) return true;

            if (!WriteTextFile(file.CStr(), workerText.View()))
            {
                LogWriteFailure();
                return false;
            }

            document = workerText;
            Core::Log("Config: Wrote %u pins to %s", static_cast<unsigned>(workerPins.Count), file.CStr());
            return true;
        }

        // `isForced` skips the wait after a failure.
        void ServiceWrite(const bool isForced)
        {
            if (!isWritable || requestedVersion == 0) return;
            if (requestedVersion == writtenVersion && !AreSettingsPending()) return;
            if (isFileDeviceKnown && !IsFileDeviceReady()) return;
            if (!isForced && !writeRetry.IsDue(isFileDeviceKnown, IsFileDeviceReady())) return;

            u32 version = 0;
            u32 settingsVersion = 0;
            {
                const Platform::ScopedLock scope(lock);

                workerPins = requested;
                version = requestedVersion;
            }

            const bool hasSettings = TakeRequestedSettings(workerSettings, settingsVersion);

            if (!WritePins())
            {
                writeRetry.Fail();
                return;
            }

            writeRetry.Clear();
            isWriteFailureLogged = false;
            writtenVersion = version;
            if (hasSettings) MarkSettingsWritten(settingsVersion);
        }

        // Puts the pins of the file before the pins that the user added while the file was not read.
        void MergeLoadedPins()
        {
            if (isMerged || loadedVersion == 0) return;

            usize count = 0;
            {
                const Platform::ScopedLock scope(lock);

                for (usize i = 0; i < loadedCount; i++)
                {
                    combined[count++] = loaded[i];
                }
            }

            for (usize i = 0; i < PinCount(); i++)
            {
                combined[count++] = PinAt(i);
            }

            ReplacePins({combined, count});
            isMerged = true;
            isSaveNeeded = true;
        }

        // The pins changed, but the file was not read, thus the worker cannot save them.
        void LogUnreadSave()
        {
            if (isUnreadSaveLogged || PinVersion() == savedPinVersion) return;

            isUnreadSaveLogged = true;
            Core::Log("Config: A save was requested, but %s was not read. The pins stay in memory.", file.CStr());
        }

        void RequestSave()
        {
            if (!hasFile) return;

            if (!isMerged)
            {
                LogUnreadSave();
                return;
            }
            if (!isSaveNeeded && PinVersion() == savedPinVersion) return;

            {
                const Platform::ScopedLock scope(lock);

                requested.Count = PinCount();
                for (usize i = 0; i < PinCount(); i++)
                {
                    requested.Files[i] = PinAt(i).File;
                }

                requestedVersion = requestedVersion + 1;
            }

            savedPinVersion = PinVersion();
            isSaveNeeded = false;
        }
    }

    void StartConfig(const char* const program)
    {
        NoteBootProgram(program);
        file = SiblingPath(program == nullptr ? "" : program, FILE_NAME);

        if (file.IsEmpty())
        {
            Core::Log("Config: The program path %s has no device, pins stay in memory",
                      program == nullptr ? "(none)" : program);
            isMerged = true;
            return;
        }

        if (file.IsCut())
        {
            Core::Log("Config: The path of %s is too long, pins stay in memory", FILE_NAME.data());
            isMerged = true;
            return;
        }

        isFileDeviceKnown = FindDevice(file.View(), fileDevice);
        hasFile = true;
    }

    void ServiceConfig()
    {
        if (!hasFile) return;

        ServiceRead();
        if (isRead) ServiceWrite(false);
    }

    void FlushConfig()
    {
        if (hasFile && isRead) ServiceWrite(true);
    }

    void UpdateConfig()
    {
        MergeLoadedPins();
        UpdateSettings();
        RequestSave();
    }

    bool IsConfigLoaded()
    {
        return isMerged;
    }
}
