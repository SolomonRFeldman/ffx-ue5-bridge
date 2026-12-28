#pragma once

#include "CoreMinimal.h"

struct FFFXLevelGround;
struct FFFXGroundPoint;

namespace FFXGroundSearch
{
    // Bot: The ground straight below Location, or a step above it. False when there is none.
    bool TryFindBelow(const FFFXLevelGround& Ground, const FVector& Location, FFFXGroundPoint& Out);
}
