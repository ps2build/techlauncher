#include "Ui/AppColour.h"

#include "Core/Hash.h"
#include "Ui/Palette.h"

#include <iterator>

namespace Ui
{
    Gs::Color AppColourOf(const Storage::Path& file)
    {
        const u32 index = Core::HashFnv1aLowerCase(Storage::FoldersOf(file.View())) %
                          static_cast<u32>(std::size(Palette::APP_COLOURS));

        return Palette::APP_COLOURS[index];
    }
}
