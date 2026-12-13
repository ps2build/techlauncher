#include "Platform/Vblank.h"

#include "Core/Log.h"
#include "Core/Types.h"

#include <kernel.h>

namespace Platform
{
    namespace
    {
        i32 vblankSema = -1;
        i32 vblankHandler = -1;
        volatile u32 elapsedFields = 0;

        s32 OnVblank(s32)
        {
            elapsedFields = elapsedFields + 1;
            iSignalSema(vblankSema);
            ExitHandler();
            return 0;
        }
    }

    void StartVblankSignal()
    {
        ee_sema_t description = {};
        description.init_count = 0;
        description.max_count = 1;
        vblankSema = CreateSema(&description);

        if (vblankSema < 0)
        {
            Core::Log("Vblank: Failed to create the semaphore");
            return;
        }

        vblankHandler = AddIntcHandler(INTC_VBLANK_S, OnVblank, 0);
        if (vblankHandler < 0)
        {
            Core::Log("Vblank: Failed to add the interrupt handler (%d)", static_cast<int>(vblankHandler));
            DeleteSema(vblankSema);
            vblankSema = -1;
            return;
        }

        EnableIntc(INTC_VBLANK_S);
    }

    void StopVblankSignal()
    {
        if (vblankHandler < 0) return;

        DisableIntc(INTC_VBLANK_S);
        RemoveIntcHandler(INTC_VBLANK_S, vblankHandler);
        DeleteSema(vblankSema);

        vblankHandler = -1;
        vblankSema = -1;
    }

    u32 TakeElapsedFields()
    {
        DIntr();
        const u32 fields = elapsedFields;
        elapsedFields = 0;
        EIntr();

        return fields;
    }

    void WaitVblank()
    {
        WaitSema(vblankSema);
    }
}
