#include "Ui/HomeEntries.h"

#include "Storage/DiscInfo.h"
#include "Storage/Monitor.h"

namespace Ui
{
    namespace
    {
        bool isDiscShown = false;

        Storage::Pin MakeDiscEntry()
        {
            Storage::Pin entry;
            entry.File = Storage::Path(Storage::Describe(Storage::DeviceId::DISC).Root);
            entry.Name.Assign("Disc");
            entry.Device = Storage::DeviceId::DISC;
            return entry;
        }

        Storage::Pin discEntry = MakeDiscEntry();
    }

    void SyncHomeEntries()
    {
        isDiscShown = Storage::IsReadable(Storage::StateOf(Storage::DeviceId::DISC));

        const Launch::TitleId title = Storage::PublishedDiscTitle();
        discEntry.Name.Assign(title.IsEmpty() ? "Disc" : title.View());
    }

    bool HasDiscEntry()
    {
        return isDiscShown;
    }

    usize HomeEntryCount()
    {
        return FirstPinEntry() + Storage::PinCount();
    }

    usize FirstPinEntry()
    {
        return isDiscShown ? 1 : 0;
    }

    const Storage::Pin& HomeEntryAt(const usize index)
    {
        if (isDiscShown && index == 0) return discEntry;

        return Storage::PinAt(index - FirstPinEntry());
    }

    bool IsDiscEntry(const Storage::Pin& entry)
    {
        return &entry == &discEntry;
    }
}
