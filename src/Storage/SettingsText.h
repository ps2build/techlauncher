#pragma once

#include "Storage/ConfigText.h"
#include "Storage/Settings.h"

#include <string_view>

// The setting lines of the config file: `colours=steel|ice|gunmetal|cobalt`, `motion=full|reduced` and
// `confirm=region|swapped` and `video=720p|1080i|480p|480i|576i` and `sort=name|changed|size|title`. The first
// line of a key is the one that counts. Other lines are kept as they are.
namespace Storage
{
    // A key that is missing, or a value that is not known, gives the default value.
    [[nodiscard]] Settings ParseConfigSettings(std::string_view text);

    // Builds the text for `settings` from the `original` text. The first line of a key shows the value in its place.
    // The other lines of the key are removed. A key that has no line is added at the end if its value is not the
    // default. Returns false if the text does not fit in `text`.
    [[nodiscard]] bool BuildSettingsText(std::string_view original, const Settings& settings, ConfigText& text);
}
