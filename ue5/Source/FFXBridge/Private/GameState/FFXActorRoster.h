#pragma once

#include "CoreMinimal.h"
#include "Channels/FFXChannelHandles.h"
#include "CharacterAnimation/Motion/FFXActorClip.h"
#include "GameState/FFXActorRecords.h"

class FReferenceCollector;
class UFFXActor;
class UFFXActorSubsystem;
class UFFXChannelSubsystem;

// Bot: The object for each actor FFX has, kept to the update being shown. A slot of FFX's actor array has another actor once its
// model changes, it goes out of use or FFX makes another array, as for a room.
class FFFXActorRoster
{
public:
    FFFXActorRoster(UFFXChannelSubsystem& Channels, UFFXActorSubsystem& InOwner);
    UE_NONCOPYABLE(FFFXActorRoster);

    TArray<UFFXActor*> GetActors() const;
    // Bot: Null for a slot out of range or not in use.
    UFFXActor* InSlot(int32 Slot) const;

    // Bot: Counts FFX's updates, 30 a second.
    uint32 GetTick() const { return Tick; }

    void AddReferencedObjects(FReferenceCollector& Collector);

private:
    void FollowPlacements();
    void FollowAnimations();
    UFFXActor* Appear(int32 Slot, uint16 ModelId) const;

    UFFXActorSubsystem& Owner;
    TFFXStateReceiver<FFFXActorPlacements> PlacementChannel;
    TFFXStateReceiver<FFFXActorAnimations> AnimationChannel;
    TArray<TObjectPtr<UFFXActor>> BySlot;
    int32 ArrayNumber = 0;
    uint32 Tick = 0;
};
