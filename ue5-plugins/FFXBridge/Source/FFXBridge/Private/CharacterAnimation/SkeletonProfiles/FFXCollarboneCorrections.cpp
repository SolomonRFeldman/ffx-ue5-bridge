#include "CharacterAnimation/SkeletonProfiles/FFXCollarboneCorrections.h"

double FFXCollarboneCorrections::Find(uint16 ModelId)
{
    // Bot: Measured on a MetaHuman of the character's proportions in FFX's rest, hips lined up: what puts its shoulder joints
    // level with FFX's, front to back.
    static const TMap<uint16, double> Corrections =
    {
        { 0x0005, -8.0 }, // Bot: Wakka
        { 0x0069, -8.0 }, // Bot: Wakka's close-up model, c105
        { 0x0389, -8.0 }, // Bot: Its copy, c905
    };
    return Corrections.FindRef(ModelId);
}
