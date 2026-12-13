#pragma once

#include "Core/Types.h"
#include "Storage/Device.h"

#include <memory>
#include <string_view>

namespace Storage
{
    // The most programs that the walk keeps for one volume.
    inline constexpr usize MAX_APPS_PER_VOLUME = 4096;

    // The most programs of all devices together.
    inline constexpr usize MAX_APPS = MAX_APPS_PER_VOLUME * DEVICE_COUNT;

    // The longest path and the longest name that a list takes, without the end character.
    inline constexpr usize MAX_APP_PATH = 255;
    inline constexpr usize MAX_APP_NAME = 63;

    // The flags of a program. The cache file keeps the flags in `APP_PERSISTENT_FLAGS`. The other flags are only for
    // this session.
    inline constexpr u16 APP_HEADER_CHECKED = 1;
    inline constexpr u16 APP_HAS_ICON = 2;
    inline constexpr u16 APP_PERSISTENT_FLAGS = APP_HEADER_CHECKED | APP_HAS_ICON;

    // A launch found that the file does not open.
    inline constexpr u16 APP_MISSING = 0x8000;

    // The views point into the list. A change of the list makes them not valid.
    struct AppEntry
    {
        // The full path with the device root.
        std::string_view Path;

        // The title in the icon.sys of the folder, or the file name without the ".elf" ending.
        std::string_view Name;
        u32 Size = 0;

        // The date of the last change, in seconds. The value 0 shows that the device gave no date.
        u32 Modified = 0;
        u16 Flags = 0;
        DeviceId Device = DeviceId::MEMORY_CARD_1;
    };

    // A list of programs. The paths and names are in one block of text, thus a list of 4,096 programs needs about 300
    // KB. A list has no storage until the first program is added.
    class AppList
    {
    public:
        AppList() = default;
        AppList(const AppList& other);
        AppList& operator=(const AppList& other);
        AppList(AppList&& other) noexcept = default;
        AppList& operator=(AppList&& other) noexcept = default;

        [[nodiscard]] usize Count() const { return _count; }
        [[nodiscard]] bool IsEmpty() const { return _count == 0; }

        // `index` must be less than `Count`.
        [[nodiscard]] AppEntry At(usize index) const;

        // Returns false if the list has `MAX_APPS` programs, or if the path or the name is too long or empty.
        bool Add(const AppEntry& entry);

        // Gives the program at `index` the values of `entry`.
        void Replace(usize index, const AppEntry& entry);

        void SetFlags(usize index, u16 flags);
        void SetDevice(DeviceId device);

        // Returns `Count` if no program has this path.
        [[nodiscard]] usize Find(std::string_view path) const;

        // Returns `Count` unless exactly one program is directly in the folder `folder`. The path of the folder has no
        // end slash.
        [[nodiscard]] usize FindInFolder(std::string_view folder) const;

        [[nodiscard]] usize CountOf(DeviceId device) const;

        // Alphabetical order by name, then by path. The case of a letter makes no difference.
        void SortByName();

        void Clear();

    private:
        struct Slot
        {
            u32 PathOffset = 0;
            u32 NameOffset = 0;
            u32 Size = 0;
            u32 Modified = 0;
            u16 PathLength = 0;
            u16 NameLength = 0;
            u16 Flags = 0;
            DeviceId Device = DeviceId::MEMORY_CARD_1;
        };

        [[nodiscard]] std::string_view TextOf(u32 offset, u16 length) const;
        bool AppendText(std::string_view text, u32& offset);
        bool MakeSlot(const AppEntry& entry, Slot& slot);
        void GrowSlots();

        std::unique_ptr<Slot[]> _slots;
        usize _count = 0;
        usize _slotCapacity = 0;

        std::unique_ptr<char[]> _text;
        usize _textSize = 0;
        usize _textCapacity = 0;
    };
}
