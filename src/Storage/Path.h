#pragma once

#include "Core/FixedString.h"
#include "Storage/Device.h"

#include <string_view>

namespace Storage
{
    // A path is the device root and the folder names: "mc0:/APPS/OPL". A device root ends with '/'.
    using Path = Core::FixedString<256>;

    [[nodiscard]] Path JoinPath(std::string_view folder, std::string_view name);

    // Returns the empty string for a device root.
    [[nodiscard]] Path ParentOf(std::string_view path);

    [[nodiscard]] bool IsDeviceRoot(std::string_view path);

    // Returns false if no device has this path.
    [[nodiscard]] bool FindDevice(std::string_view path, DeviceId& id);

    // True if the path is on a memory card. The memory card driver has 3 file handles for both slots.
    [[nodiscard]] bool IsMemoryCardPath(std::string_view path);

    // False if `path` is on a device that cannot be written, for example a disc. A path on no known device is writable.
    [[nodiscard]] bool IsWritablePath(std::string_view path);

    // True if the path starts with a device name and a ':', like "mc0:" or "host:". The name has no '/' or '\'. The
    // device can be any device, also a device that `FindDevice` does not know.
    [[nodiscard]] bool HasDevicePrefix(std::string_view path);

    // True if `program` is a path on the device "host:".
    [[nodiscard]] bool IsHostProgram(std::string_view program);

    // The path of the file `name` in the folder of `program`. The path keeps the separators of `program`, which can be
    // '/' or '\'. The folder of "dev:file.elf" is "dev:". Returns the empty path if `program` has no device prefix.
    [[nodiscard]] Path SiblingPath(std::string_view program, std::string_view name);

    // The part of the path after the device root, or after the ':' of the device if the path has no root.
    [[nodiscard]] std::string_view FoldersOf(std::string_view path);

    // The part of the path after the last '/', '\' or ':'.
    [[nodiscard]] std::string_view NameOf(std::string_view path);
}
