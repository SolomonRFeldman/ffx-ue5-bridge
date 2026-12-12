#pragma once

#include "CoreMinimal.h"

enum class EFFXFrameTake : uint8 { Taken, Pending, Lost };

// Bot: Render thread. Waits, up to a cap, for what FFX publishes with the frame UE5 shows (its layer list and effects)
// to arrive. FFX publishes them at the Present that ends the frame UE5 picked, so the cap only covers FFX dropping it; a
// frame given up on is only checked again, never waited on twice. A frame its sources report Lost is given up on at once.
class FFXBRIDGE_API FFXFrameWait
{
public:
    bool Take(uint32 FrameId, TFunctionRef<EFFXFrameTake()> TryTake);

private:
    uint32 GaveUpOnFrameId = 0;
    int32 Missed = 0;
};
