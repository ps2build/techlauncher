#include "Ui/LaunchText.h"

#include "Storage/FileName.h"
#include "Storage/Path.h"

namespace Ui
{
    namespace
    {
        // The name of a device that the monitor does not know, from the start of the path to the ':'.
        std::string_view PrefixOf(const std::string_view path)
        {
            return path.substr(0, path.find(':'));
        }

        bool HasSuffix(const std::string_view text, const std::string_view suffix)
        {
            if (text.size() <= suffix.size()) return false;

            return Storage::CompareNames(text.substr(text.size() - suffix.size()), suffix) == 0;
        }

        // A view into `path`.
        std::string_view TitleOf(const std::string_view path)
        {
            std::string_view title = Storage::NameOf(path);

            if (HasSuffix(title, ".elf")) title.remove_suffix(4);
            if (Storage::CompareNames(title, "boot") != 0) return title;

            const usize parentSize = Storage::ParentOf(path).Size();
            return Storage::NameOf(path.substr(0, parentSize));
        }
    }

    Core::FixedString<96> MissingText(const std::string_view path)
    {
        Storage::DeviceId device = Storage::DeviceId::MEMORY_CARD_1;
        const bool isKnown = Storage::FindDevice(path, device);

        Core::FixedString<96> text(TitleOf(path));
        text.Append(" is missing from ");
        text.Append(isKnown ? std::string_view(Storage::Describe(device).Label) : PrefixOf(path));
        return text;
    }
}
