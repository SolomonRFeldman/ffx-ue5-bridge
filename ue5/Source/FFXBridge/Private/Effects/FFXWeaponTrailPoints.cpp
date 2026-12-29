#include "Effects/FFXWeaponTrailPoints.h"

#include "ActorReplacement/FFXPointSockets.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

bool FFXWeaponTrailPoints::Find(const UFFXActorSubsystem& Actors, int32 HolderSlot, FVector& OutStart, FVector& OutEnd)
{
    const UFFXActor* Holder = Actors.GetActorInSlot(HolderSlot);
    if (!Holder) return false;

    for (const UFFXActor* Held : Holder->GetHeldActors())
    {
        if (!Held->IsHeldAt(EFFXModelPoint::WeaponHand)) continue;

        const TArray<AActor*> Weapon = Held->GetModReplacements();
        FFFXPointSocket Start, End;
        if (!FFXPointSockets::FindPoint(Weapon, FFXPointSockets::TrailStart, Start) || !FFXPointSockets::FindPoint(Weapon, FFXPointSockets::TrailEnd, End)) return false;

        OutStart = Start.GetWorldTransform().GetLocation();
        OutEnd   = End.GetWorldTransform().GetLocation();
        return true;
    }
    return false;
}
