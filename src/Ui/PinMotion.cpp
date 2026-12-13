#include "Ui/PinMotion.h"

namespace Ui
{
    void StampIdentities(const std::span<PinMotion> motions, const std::span<const u32> identities)
    {
        for (usize i = 0; i < motions.size() && i < identities.size(); i++)
        {
            motions[i].Identity = identities[i];
        }
    }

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
