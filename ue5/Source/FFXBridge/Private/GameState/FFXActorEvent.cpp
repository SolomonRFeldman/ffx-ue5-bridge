#include "GameState/FFXActorEvent.h"

#include "ActorReplacement/FFXModelPath.h"
#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

int32 FFXActorEvents::SlotHeardBy(const UFFXActorSubsystem& Actors, const AActor& StandIn)
{
    const UFFXActor* Heard = Actors.GetActorOf(&StandIn);
    if (Heard && FFXModelPath::KindOf(Heard->GetModelId()) == FFXModelPath::WeaponKind) Heard = Heard->FindHolder();
    return Heard && Heard->IsPresent() ? Heard->GetSlot() : INDEX_NONE;
}

void FFXActorEvents::CheckStandsIn(const AActor& StandIn)
{
    const UFFXActorSubsystem* Actors = StandIn.GetWorld()->GetSubsystem<UFFXActorSubsystem>();
    if (Actors && Actors->GetActorOf(&StandIn)) return;

    UE_LOG(LogTemp, Error, TEXT("[game-state] %s listens for what happens to its FFX actor, but stands in for none, so it hears nothing. Only the actor a Stand-In "
                                "component spawned can, from BeginPlay on. To hear everyone's, use the event named Any."), *StandIn.GetName());
}
