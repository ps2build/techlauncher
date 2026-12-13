#include "Ui/OperationReadout.h"

#include "Gs/Font.h"
#include "Motion/Tween.h"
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

        // The text and the hints at the left end of the strip must not meet. The text has this width at most.
        constexpr i32 TEXT_MAX_WIDTH = 250;

        // The bar fill follows the percent in steps. The text comes in when an operation starts.
        Motion::Tween<1> fill;
        Motion::Tween<1> shown;
        Motion::Tween<1> resultShown;
        bool wasActive = false;

        void FollowOperation(const u8 percent)
        {
            if (!wasActive)
            {
                Motion::Settle(fill, Motion::Values<1>{0.0f});
                Motion::Settle(shown, Motion::Values<1>{0.0f});
                Motion::Start(shown, Motion::Token::NOTICE_IN, Motion::Values<1>{1.0f});
                wasActive = true;
            }

            Motion::Start(fill, Motion::Token::PROGRESS_FILL, Motion::Values<1>{static_cast<float>(percent) / 100.0f});
        }

        const char* VerbOf(const Storage::OperationKind kind)
        {
            if (kind == Storage::OperationKind::COPY) return "Copying ";
            if (kind == Storage::OperationKind::MOVE) return "Moving ";
            if (kind == Storage::OperationKind::RENAME) return "Renaming ";

            return kind == Storage::OperationKind::MAKE_FOLDER ? "Making " : "Deleting ";
        }

        // Draws "Verb NAME to DEVICE". The name gives up width first.
        void DrawLabel(Gs::DrawList& list, const Storage::OperationProgress& progress, const i32 right,
                      const Gs::Color text, const Fonts& fonts)
        {
            const Gs::Font& font = *fonts.Detail.Data;
            const bool isTransfer = progress.Kind == Storage::OperationKind::COPY || progress.Kind == Storage::OperationKind::MOVE;
            const bool hasTarget = progress.HasDevice && isTransfer;

            char suffix[48] = "";
            if (hasTarget) std::snprintf(suffix, sizeof(suffix), " to %s", Storage::Describe(progress.Device).Label);

            const std::string_view verb = VerbOf(progress.Kind);
            const i32 suffixWidth = Gs::MeasureText(font, suffix);
            const i32 nameWidth = std::min(Gs::MeasureText(font, progress.Name.View()),
                                           std::max(0, TEXT_MAX_WIDTH - Gs::MeasureText(font, verb) - suffixWidth));

            DrawTextRight(list, fonts.Detail, right, Layout::STRIP_CENTRE, suffix, text);

            const i32 nameX = right - suffixWidth - nameWidth;
            DrawTextFitted(list, fonts.Detail, nameX, Layout::STRIP_CENTRE, nameWidth, progress.Name.View(),
                           text);
            DrawTextRight(list, fonts.Detail, nameX, Layout::STRIP_CENTRE, verb, text);
        }
    }

    void DrawOperationResult(Gs::DrawList& list, const Storage::OperationResult result, const std::string_view reason,
                             const Fonts& fonts)
    {
        const bool isKept = result == Storage::OperationResult::TEMPORARY_KEPT;
        const std::string_view text = isKept ? "Temp file kept" : reason;

        if (text.empty())
        {
            Motion::Settle(resultShown, Motion::Values<1>{0.0f});
            return;
        }

        Motion::Start(resultShown, Motion::Token::NOTICE_IN, Motion::Values<1>{1.0f});
        DrawTextRight(list, fonts.Detail, Layout::SAFE_RIGHT, Layout::STRIP_CENTRE, text,
                      Faded(Palette::TEXT, Motion::ValueOf(resultShown)[0]));
    }

    void DrawOperationReadout(Gs::DrawList& list, const Storage::OperationProgress& progress, const Fonts& fonts)
    {
        if (!progress.IsActive)
        {
            wasActive = false;
            return;
        }

        const u8 percent = Storage::PercentOf(progress.BytesDone, progress.BytesTotal);
        char percentText[8];
        std::snprintf(percentText, sizeof(percentText), "%u%%", static_cast<unsigned>(percent));

        const i32 percentWidth = Gs::MeasureText(*fonts.Detail.Data, "100%");
        const Gs::Rect bar = {Layout::SAFE_RIGHT - percentWidth - GAP - BAR_WIDTH,
                              Layout::STRIP_CENTRE - BAR_HEIGHT / 2, BAR_WIDTH, BAR_HEIGHT};

        FollowOperation(percent);

        const Gs::Color text = Faded(Palette::TEXT, Motion::ValueOf(shown)[0]);

        DrawTextRight(list, fonts.Detail, Layout::SAFE_RIGHT, Layout::STRIP_CENTRE, percentText, text);
        DrawProgressBar(list, bar, Motion::ValueOf(fill)[0]);
        DrawLabel(list, progress, bar.X - GAP, text, fonts);
    }
}
