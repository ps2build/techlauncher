#pragma once

#include "Core/Types.h"
#include "Gs/Texture.h"
#include "Storage/IconAsset.h"
#include "Storage/Path.h"

namespace Ui
{
    // How soon the screen needs the icon of a program.
    enum class IconNeed : u8
    {
        NONE,

        // The icon is about to come into view. The store reads it, but does not put its texture in the VRAM.
        SOON,

        // The icon is in view. The store reads it and puts its texture in the VRAM.
        VISIBLE,
    };

    struct ReadyIcon
    {
        Storage::IconView View;

        // The texture in the VRAM. Not valid if the icon has no texture.
        Gs::Image Texture;
    };

    // The frame thread calls these functions. The store keeps the decoded icons of the last programs that screens asked
    // for, and the textures of the icons that are in view.

    // Tells the store that the screen of this frame needs the list icon of the folder of `program`. The needs last for the
    // next `UpdateIconStore`.
    void NeedIcon(const Storage::Path& program, IconNeed need);

    // Returns true and fills `icon` if the icon of `program` is read and its texture is in the VRAM. Marks the icon as
    // used. The values stay valid until the next `UpdateIconStore`.
    [[nodiscard]] bool FindReadyIcon(const Storage::Path& program, ReadyIcon& icon);

    // Call this function one time for each frame, when no frame is in the GS. It takes the icons that the worker read,
    // starts the reads that the screens asked for, and copies textures to the VRAM. Then it forgets all needs.
    void UpdateIconStore();

    // Marks all icon textures as not in the VRAM, so that `UpdateIconStore` copies them again. Call it after the VRAM
    // was cleared.
    void ForgetIconTextures();
}
