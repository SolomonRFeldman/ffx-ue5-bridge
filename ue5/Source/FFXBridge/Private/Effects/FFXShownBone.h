#pragma once

#include "CoreMinimal.h"

class UFFXActor;

// Bot: Where a bone of an FFX actor is on what replaces that actor in UE5, whose pose moves every UE5 frame.
namespace FFXShownBone
{
    // Bot: The world move from FfxBone, where FFX has the bone, to there, without a turn: onto the body's bone of FFX's name, as FFX's
    // own models lit by UE5 have; else by as much as the body's origin is from the actor's.
    // False where nothing replaces the actor.
    bool TryGetShift(const UFFXActor& Actor, int32 Bone, const FTransform& FfxBone, FTransform& Shift);
}
