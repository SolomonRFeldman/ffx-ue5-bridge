#pragma once

#include "CoreMinimal.h"

struct FFFXClothData;

namespace FFXFxsk
{
    struct FReader;

    // Bot: The cloth section closing an 'FXSK' payload, as the mod's CharacterSkeletonWriter.WriteCloth lays it out.
    // False when the reader runs out.
    bool ReadCloth(FReader& Reader, FFFXClothData& Out);
}
