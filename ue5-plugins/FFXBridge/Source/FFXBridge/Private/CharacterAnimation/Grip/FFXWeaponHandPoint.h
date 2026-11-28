#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

// Bot: Gives a game-world mesh on Epic's standard bones the FFX_WeaponHand point its actor lacks: a component on hand_r
// where the standard grip (FFXGripStandard) lies in that mesh's own palm, sized to the hand. Logs once per mesh asset
// when the mesh has no palm to put it on.
namespace FFXWeaponHandPoint
{
    void Offer(USkeletalMeshComponent& Mesh);
}
