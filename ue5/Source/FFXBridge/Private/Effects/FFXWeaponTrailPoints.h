#pragma once

#include "CoreMinimal.h"

class UFFXActorSubsystem;

// Bot: Where a battle character's weapon trail runs in UE5: from FFX_TrailStart to FFX_TrailEnd on the actor showing
// the weapon FFX holds at the character's Weapon Hand (14), a stand-in weapon or the realized FFX one.
namespace FFXWeaponTrailPoints
{
    // Bot: False when the holder holds no weapon or the actor showing it lacks either point.
    bool Find(const UFFXActorSubsystem& Actors, int32 HolderSlot, FVector& OutStart, FVector& OutEnd);
}
