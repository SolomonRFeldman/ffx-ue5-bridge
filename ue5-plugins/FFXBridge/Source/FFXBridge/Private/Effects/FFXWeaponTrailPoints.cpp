#include "Effects/FFXWeaponTrailPoints.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXPointSockets.h"

bool FFXWeaponTrailPoints::Find(const UFFXActorHub& Actors, int32 HolderSlot, FVector& OutStart, FVector& OutEnd)
{
    const FFFXActorHandle Holder = Actors.GetActorInSlot(HolderSlot);
    if (!Holder.IsSet()) return false;

    for (const FFFXActorHandle& Attached : Actors.GetAttachedActors(Holder))
    {
        FFFXActorPlacementState Placement;
        if (!Actors.TryGetPlacement(Attached, Placement) || Placement.AttachedToPoint != EFFXModelPoint::WeaponHand) continue;

        const TArray<AActor*> Weapon = Actors.GetReplacingActors(Attached);
        FFFXPointSocket Start, End;
        if (!FFXPointSockets::FindPoint(Weapon, FFXPointSockets::TrailStart, Start) || !FFXPointSockets::FindPoint(Weapon, FFXPointSockets::TrailEnd, End)) return false;

        OutStart = Start.GetWorldTransform().GetLocation();
        OutEnd   = End.GetWorldTransform().GetLocation();
        return true;
    }
    return false;
}
