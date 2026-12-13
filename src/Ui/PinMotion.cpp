#include "Ui/PinMotion.h"

namespace Ui
{
    void CarryTurns(const std::span<PinMotion> next, const std::span<const PinMotion> previous)
    {
        for (PinMotion& motion : next)
        {
            for (const PinMotion& old : previous)
            {
                if (old.Identity != motion.Identity) continue;

                motion.Turn = old.Turn;
                break;
            }
        }
    }
}
