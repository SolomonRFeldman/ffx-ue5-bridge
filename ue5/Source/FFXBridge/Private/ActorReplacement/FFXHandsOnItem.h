#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/HandsOn/FFXItemTargets.h"

class USkeletalMeshComponent;

// Bot: Finds, each frame on the game thread, where FFX's point 5 (Right Hand) is on a stand-in's character while an item
// FFX draws itself hangs there: one attached at the point that no stand-in replaces. Party weapons hang on point 14 and
// are always shown in UE5 with their owner, so they are FFX Weapon Grip's.
class FFFXHandsOnItem
{
public:
    const FFFXItemTargets& Update(const USkeletalMeshComponent& Mesh, float DeltaSeconds);

private:
    // Bot: FFX's point 5 in the world, as of FFX's last tick; unset while nothing FFX draws hangs there. Read off the item
    // hanging there, whose origin FFX puts on the point each tick: the mod sends no body's joints, only each actor's place.
    static TOptional<FVector> FindFfxRightHand(const USkeletalMeshComponent& Mesh);

    FFFXItemTargets Targets;
};
