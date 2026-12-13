#include "Storage/OperationPlan.h"

namespace Storage
{
    void ResetPlan(OperationPlan& plan)
    {
        for (usize i = 0; i < MAX_ITEMS; i++)
        {
            plan.Verdicts[i] = Verdict::OK;
            plan.Replaces[i] = false;
            plan.Stats[i] = TreeStats();
        }

        plan.TotalBytes = 0;
        plan.RoomBytes = 0;
        plan.Skipped = 0;
    }
}
