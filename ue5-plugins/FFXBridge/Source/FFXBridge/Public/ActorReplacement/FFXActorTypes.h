#pragma once

#include "CoreMinimal.h"

// Bot: Names one FFX actor for as long as it holds its slot. Once FFX frees the slot or gives it to
// another model the handle stops resolving, so it never reads the new occupant.
struct FFXBRIDGE_API FFFXActorHandle
{
    int32  Slot = INDEX_NONE;
    uint32 Generation = 0;
    uint16 ModelId = 0;

    bool IsSet() const { return Slot != INDEX_NONE; }
};

// Bot: Where FFX draws an actor in the frame the bridge camera shows. Transform places a root whose
// meshes sit unrotated under it, as a MetaHuman Blueprint lays out its body.
struct FFXBRIDGE_API FFFXActorPlacementState
{
    FTransform Transform;
    bool       bDrawn = false;
    uint32     FrameId = 0;
};
