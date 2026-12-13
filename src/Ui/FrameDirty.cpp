#include "Ui/FrameDirty.h"

#include "Core/Hash.h"
#include "Platform/Clock.h"
#include "Storage/AppCatalogue.h"
#include "Storage/AppDiscovery.h"
#include "Storage/Config.h"
#include "Storage/Directory.h"
#include "Storage/ConsoleInfo.h"
#include "Storage/FileOps.h"
#include "Storage/HexRead.h"
#include "Storage/Monitor.h"
#include "Storage/Pins.h"
#include "Storage/RomRegion.h"
#include "Ui/AnimationNote.h"
#include "Ui/LaunchNotice.h"

namespace Ui
{
    namespace
    {
        bool IsAlwaysDrawn(const Section section)
        {
            return section == Section::HOME || section == Section::APPS;
        }

        bool IsVeilMoving(const Veil& veil)
        {
            return IsRunning(veil.Opacity) || veil.HoldFrames > 0 || veil.LaunchFrames >= 0;
        }

        bool IsDeviceBusy()
        {
            for (usize i = 0; i < Storage::DEVICE_COUNT; i++)
            {
                if (Storage::IsStartingUp(Storage::StateOf(static_cast<Storage::DeviceId>(i)))) return true;
            }

            return false;
        }

        bool IsMotionRunning(const ShellState& shell)
        {
            const bool isNoted = TakeAnimationNote();

            return isNoted || IsLaunchNoticeShown(shell.Notice) || shell.IsStarting || shell.Entry.IsOpen || IsVeilMoving(shell.Fade) || !shell.Pending.IsEmpty() ||
                   Storage::ProgressOfOperation().IsActive || Storage::ProgressOfAppScan().IsScanning ||
                   IsDeviceBusy();
        }

        void Add(u64& signature, const u64 value)
        {
            signature = (signature ^ value) * 0x100000001B3ull;
        }

        void AddDevices(u64& signature)
        {
            for (usize i = 0; i < Storage::DEVICE_COUNT; i++)
            {
                const Storage::DeviceId device = static_cast<Storage::DeviceId>(i);

                Add(signature, static_cast<u64>(Storage::StateOf(device)));

                u32 freeBytes = 0;
                Add(signature, Storage::FreeBytesOf(device, freeBytes) ? 1ull + freeBytes : 0ull);
            }
        }

        void AddStorage(u64& signature, const ShellState& shell)
        {
            const Platform::TimeOfDay time = Platform::CurrentTime();
            const Storage::Listing& listing = Storage::CurrentListing();

            Add(signature, time.IsValid ? 1u + time.Hour * 60u + time.Minute : 0u);
            Add(signature, static_cast<u64>(Storage::PublishedRomRegion()));
            Add(signature, static_cast<u64>(Storage::ResultOfLastOperation()));
            Add(signature, Core::HashFnv1aLowerCase(Storage::ReasonOfLastOperation().View()));
            Add(signature, Storage::PinVersion());
            Add(signature, Storage::IsConfigLoaded());
            Add(signature, Storage::CurrentApps().Count());
            Add(signature, shell.HasNewData);
            Add(signature, static_cast<u64>(Storage::StateOfListing()));
            Add(signature, Storage::ListingHasEntries() ? listing.Count : 0);
            Add(signature, static_cast<u64>(Storage::CurrentConsoleInfo().State));
            Add(signature, static_cast<u64>(Storage::StateOfHexRead()));
            Add(signature, Storage::CurrentHexData().IsRead ? 1ull + Storage::CurrentHexData().Offset : 0ull);
        }

        void AddShell(u64& signature, const ShellState& shell)
        {
            Add(signature, static_cast<u64>(shell.Current));
            Add(signature, static_cast<u64>(shell.Focus));
            Add(signature, static_cast<u64>(shell.RailFocus));
            Add(signature, shell.Menu.IsOpen);
            Add(signature, shell.Help.IsOpen);
            Add(signature, shell.Confirm.IsOpen);
            Add(signature, shell.Entry.IsOpen);
        }

        u64 SignatureOf(const ShellState& shell)
        {
            u64 signature = 0xCBF29CE484222325ull;

            AddDevices(signature);
            AddStorage(signature, shell);
            AddShell(signature, shell);
            return signature;
        }
    }

    bool FrameDirty::NeedsDraw(const ShellState& shell, const Platform::PadState pad)
    {
        const bool hasInput = pad.Held != 0 || pad.Held != _lastHeld || pad.Repeated != 0;
        const u64 signature = SignatureOf(shell);

        const bool isDirty = IsAlwaysDrawn(shell.Current) || hasInput || IsMotionRunning(shell) || !_hasSignature ||
                             signature != _lastSignature;

        _lastHeld = pad.Held;
        _lastSignature = signature;
        _hasSignature = true;
        return _gate.ShouldDraw(isDirty);
    }

    void FrameDirty::Invalidate()
    {
        _gate.Invalidate();
    }
}
