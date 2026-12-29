#include "GameState/FFXActorRoster.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "UObject/GCObject.h"

// Bot: Followed as they come rather than when asked, as each actor must be told from the next in its slot. The placements open
// first, so an actor is there before its animation.
FFFXActorRoster::FFFXActorRoster(UFFXChannelSubsystem& Channels, UFFXActorSubsystem& InOwner)
    : Owner(InOwner)
    , PlacementChannel(Channels.ReceiveState<FFFXActorPlacements>(TEXT("ffx.actors")))
    , AnimationChannel(Channels.ReceiveState<FFFXActorAnimations>(TEXT("ffx.actors.animation")))
{
    PlacementChannel.Changed(&Owner, [this] { FollowPlacements(); });
    AnimationChannel.Changed(&Owner, [this] { FollowAnimations(); });
}

void FFFXActorRoster::FollowPlacements()
{
    FFFXActorPlacements Sent; // Bot: stays empty once FFX stops, so every actor is gone
    PlacementChannel.TryGet(Sent);
    FFFXActorPlacements Placements = FFXActorRecords::Check(MoveTemp(Sent));
    const bool bNewArray = Placements.ArrayNumber != ArrayNumber;
    ArrayNumber = Placements.ArrayNumber;
    if (BySlot.Num() < Placements.Actors.Num()) BySlot.SetNum(Placements.Actors.Num());

    for (int32 Slot = 0; Slot < BySlot.Num(); ++Slot)
    {
        FFFXActorPlacement* Placement = Placements.Actors.IsValidIndex(Slot) && Placements.Actors[Slot].bEnabled ? &Placements.Actors[Slot] : nullptr;
        TObjectPtr<UFFXActor>& Actor = BySlot[Slot];
        const bool bSame = !bNewArray && Actor && Placement && Actor->ModelId == Placement->ModelId;
        if (Actor && !bSame)
        {
            Actor->bPresent = false;
            Actor = nullptr;
        }
        if (!Placement) continue;

        if (!Actor) Actor = Appear(Slot, Placement->ModelId);
        *Actor->Placement = MoveTemp(*Placement);
    }
}

void FFFXActorRoster::FollowAnimations()
{
    FFFXActorAnimations Sent;
    AnimationChannel.TryGet(Sent);
    Tick = Sent.Tick;
    for (int32 Slot = 0; Slot < BySlot.Num(); ++Slot)
    {
        if (UFFXActor* Actor = BySlot[Slot]; Actor && Sent.Actors.IsValidIndex(Slot)) *Actor->Clip = MoveTemp(Sent.Actors[Slot]);
    }
}

UFFXActor* FFFXActorRoster::Appear(int32 Slot, uint16 ModelId) const
{
    UFFXActor* Actor = NewObject<UFFXActor>(&Owner);
    Actor->Slot = Slot;
    Actor->ModelId = ModelId;
    Actor->bPresent = true;
    Actor->Placement = MakePimpl<FFFXActorPlacement>();
    Actor->Clip = MakePimpl<FFFXActorClipRecord>();
    return Actor;
}

TArray<UFFXActor*> FFFXActorRoster::GetActors() const
{
    TArray<UFFXActor*> Actors;
    for (UFFXActor* Actor : BySlot)
    {
        if (Actor) Actors.Add(Actor);
    }
    return Actors;
}

UFFXActor* FFFXActorRoster::InSlot(int32 Slot) const
{
    return BySlot.IsValidIndex(Slot) ? BySlot[Slot].Get() : nullptr;
}

void FFFXActorRoster::AddReferencedObjects(FReferenceCollector& Collector)
{
    Collector.AddReferencedObjects(BySlot);
}
