#include "Ui/OperationReadout.h"

#include "Gs/Font.h"
#include "Storage/TransferRules.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/ProgressBar.h"
#include "Ui/Widgets.h"

#include <algorithm>
#include <cstdio>

namespace Ui
{
    namespace
    {
        constexpr i32 BAR_WIDTH = 120;
        constexpr i32 BAR_HEIGHT = 6;
        constexpr i32 GAP = 10;

        // The text has this width at most. The name gives up width first.
        constexpr i32 TEXT_MAX_WIDTH = 330;

        struct Label
        {
            std::string_view Verb;
            char Suffix[48] = "";
            i32 VerbWidth = 0;
            i32 SuffixWidth = 0;
            i32 NameWidth = 0;
        };

        const char* VerbOf(const Storage::OperationKind kind)
        {
            if (kind == Storage::OperationKind::COPY) return "Copying ";
            if (kind == Storage::OperationKind::MOVE) return "Moving ";
            if (kind == Storage::OperationKind::RENAME) return "Renaming ";

            return kind == Storage::OperationKind::MAKE_FOLDER ? "Making " : "Deleting ";
        }

        // The label is "Verb NAME to DEVICE".
        Label MeasureLabel(const Storage::OperationProgress& progress, const Fonts& fonts)
        {
            const Gs::Font& font = *fonts.Detail.Data;
            const bool isTransfer = progress.Kind == Storage::OperationKind::COPY || progress.Kind == Storage::OperationKind::MOVE;

            Label label;
            label.Verb = VerbOf(progress.Kind);
            if (progress.HasDevice && isTransfer)
            {
                std::snprintf(label.Suffix, sizeof(label.Suffix), " to %s", Storage::Describe(progress.Device).Label);
            }

            label.VerbWidth = Gs::MeasureText(font, label.Verb);
            label.SuffixWidth = Gs::MeasureText(font, label.Suffix);
            label.NameWidth = std::min(Gs::MeasureText(font, progress.Name.View()),
                                       std::max(0, TEXT_MAX_WIDTH - label.VerbWidth - label.SuffixWidth));
            return label;
        }

        i32 PercentWidth(const Fonts& fonts)
        {
            return Gs::MeasureText(*fonts.Detail.Data, "100%");
        }

        void DrawLabel(Gs::DrawList& list, const Storage::OperationProgress& progress, const Label& label,
                       const i32 right, const Fonts& fonts)
        {
            DrawTextRight(list, fonts.Detail, right, Layout::STRIP_CENTRE, label.Suffix, Palette::TEXT);

            const i32 nameX = right - label.SuffixWidth - label.NameWidth;
            DrawTextFitted(list, fonts.Detail, nameX, Layout::STRIP_CENTRE, label.NameWidth, progress.Name.View(),
                           Palette::TEXT);
            DrawTextRight(list, fonts.Detail, nameX, Layout::STRIP_CENTRE, label.Verb, Palette::TEXT);
        }
    }

    void DrawOperationResult(Gs::DrawList& list, const Storage::OperationResult result, const std::string_view reason,
                             const Fonts& fonts)
    {
        const bool isKept = result == Storage::OperationResult::TEMPORARY_KEPT;
        const std::string_view text = isKept ? "Temp file kept" : reason;

        if (text.empty()) return;

        DrawTextRight(list, fonts.Detail, Layout::SAFE_RIGHT, Layout::STRIP_CENTRE, text, Palette::TEXT);
    }

    i32 MeasureOperationReadout(const Storage::OperationProgress& progress, const Fonts& fonts)
    {
        if (!progress.IsActive) return 0;

        const Label label = MeasureLabel(progress, fonts);

        return label.VerbWidth + label.NameWidth + label.SuffixWidth + GAP + BAR_WIDTH + GAP + PercentWidth(fonts);
    }

    void DrawOperationReadout(Gs::DrawList& list, const Storage::OperationProgress& progress, const Fonts& fonts)
    {
        if (!progress.IsActive) return;

        const u8 percent = Storage::PercentOf(progress.BytesDone, progress.BytesTotal);
        char percentText[8];
        std::snprintf(percentText, sizeof(percentText), "%u%%", static_cast<unsigned>(percent));

        const Gs::Rect bar = {Layout::SAFE_RIGHT - PercentWidth(fonts) - GAP - BAR_WIDTH,
                              Layout::STRIP_CENTRE - BAR_HEIGHT / 2, BAR_WIDTH, BAR_HEIGHT};

        DrawTextRight(list, fonts.Detail, Layout::SAFE_RIGHT, Layout::STRIP_CENTRE, percentText, Palette::TEXT);
        DrawProgressBar(list, bar, percent);
        DrawLabel(list, progress, MeasureLabel(progress, fonts), bar.X - GAP, fonts);
    }
}
