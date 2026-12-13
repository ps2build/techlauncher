#include "Storage/ReplaceFlow.h"

#include <cstdio>

namespace Storage
{
    namespace
    {
        void End(ReplaceFlow& flow, const ReplaceOutcome outcome)
        {
            flow.Stage = ReplaceStage::ENDED;
            flow.Outcome = outcome;
        }

        void Discard(ReplaceFlow& flow)
        {
            flow.Stage = ReplaceStage::DISCARD_TEMP;
            flow.Outcome = ReplaceOutcome::OLD_KEPT;
        }

        void ContinueOrEnd(ReplaceFlow& flow, const bool succeeded, const ReplaceStage next,
                           const ReplaceOutcome failure)
        {
            if (succeeded)
            {
                flow.Stage = next;
                return;
            }

            End(flow, failure);
        }

        void ContinueOrDiscard(ReplaceFlow& flow, const bool succeeded, const ReplaceStage next)
        {
            if (succeeded)
            {
                flow.Stage = next;
                return;
            }

            Discard(flow);
        }
    }

    void FinishStage(ReplaceFlow& flow, const bool succeeded)
    {
        switch (flow.Stage)
        {
            case ReplaceStage::COPY_TEMP:
                ContinueOrEnd(flow, succeeded, ReplaceStage::VERIFY, ReplaceOutcome::OLD_KEPT);
                break;

            case ReplaceStage::VERIFY: ContinueOrDiscard(flow, succeeded, ReplaceStage::REMOVE_OLD); break;

            case ReplaceStage::REMOVE_OLD:
                flow.IsOldRemoved = succeeded;
                ContinueOrDiscard(flow, succeeded, ReplaceStage::COPY_FINAL);
                break;

            case ReplaceStage::COPY_FINAL:
                ContinueOrEnd(flow, succeeded, ReplaceStage::VERIFY_FINAL, ReplaceOutcome::TEMP_KEPT);
                break;

            case ReplaceStage::VERIFY_FINAL:
                flow.Stage = succeeded ? ReplaceStage::REMOVE_TEMP : ReplaceStage::REMOVE_FINAL;
                break;

            case ReplaceStage::REMOVE_FINAL: End(flow, ReplaceOutcome::TEMP_KEPT); break;
            case ReplaceStage::REMOVE_TEMP: End(flow, ReplaceOutcome::REPLACED); break;
            case ReplaceStage::DISCARD_TEMP: flow.Stage = ReplaceStage::ENDED; break;
            case ReplaceStage::ENDED: break;
        }
    }

    void AbortReplace(ReplaceFlow& flow)
    {
        if (flow.Stage == ReplaceStage::ENDED || flow.Stage == ReplaceStage::DISCARD_TEMP) return;

        if (flow.Stage == ReplaceStage::REMOVE_TEMP)
        {
            flow.Stage = ReplaceStage::DISCARD_TEMP;
            flow.Outcome = ReplaceOutcome::REPLACED;
            return;
        }

        if (flow.IsOldRemoved)
        {
            End(flow, ReplaceOutcome::TEMP_KEPT);
            return;
        }

        if (flow.Stage == ReplaceStage::COPY_TEMP)
        {
            End(flow, ReplaceOutcome::OLD_KEPT);
            return;
        }

        Discard(flow);
    }

    bool IsReplaceEnded(const ReplaceFlow& flow)
    {
        return flow.Stage == ReplaceStage::ENDED;
    }

    bool IsReplaceCritical(const ReplaceFlow& flow)
    {
        switch (flow.Stage)
        {
            case ReplaceStage::REMOVE_OLD:
            case ReplaceStage::COPY_FINAL:
            case ReplaceStage::VERIFY_FINAL:
            case ReplaceStage::REMOVE_FINAL: return true;
            default: return false;
        }
    }

    Core::FixedString<16> TemporaryName(const u32 attempt)
    {
        char text[16];

        std::snprintf(text, sizeof(text), "~TMP%04u", static_cast<unsigned>(attempt % 10000));
        return Core::FixedString<16>(text);
    }
}
