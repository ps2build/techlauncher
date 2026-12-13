#pragma once

#include "Gs/DrawList.h"
#include "Ui/Fonts.h"

#include <string_view>

namespace Ui
{
    // A dashed box and a line of text, centred in the content area.
    void DrawEmptyState(Gs::DrawList& list, std::string_view text, const Fonts& fonts);
}
