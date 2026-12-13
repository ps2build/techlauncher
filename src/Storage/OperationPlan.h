#pragma once

#include "Core/Types.h"
#include "Storage/ItemList.h"
#include "Storage/TransferRules.h"

namespace Storage
{
    // What the worker decided for each item before it did any work.
    struct OperationPlan
    {
        Verdict Verdicts[MAX_ITEMS] = {};
        bool Replaces[MAX_ITEMS] = {};
        TreeStats Stats[MAX_ITEMS];
        u64 TotalBytes = 0;

        // The free bytes that the items need. A replace needs more than its size.
        u64 RoomBytes = 0;
        u32 Skipped = 0;
    };

    // Sets each field to its default value. It makes no second `OperationPlan`, because one is about 70 KB.
    void ResetPlan(OperationPlan& plan);
}
