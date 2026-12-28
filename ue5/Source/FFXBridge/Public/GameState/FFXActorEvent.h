#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

class UFFXActorSubsystem;

namespace FFXActorEvents
{
    // Bot: The slot in FFX's actor array of whoever StandIn hears events of: the FFX actor it was spawned for, or a weapon's
    // holder. INDEX_NONE when there is none.
    FFXBRIDGE_API int32 SlotHeardBy(const UFFXActorSubsystem& Actors, const AActor& StandIn);

    // Bot: Logs an error for an actor that no FFX actor was behind when it asked to hear an event.
    FFXBRIDGE_API void CheckStandsIn(const AActor& StandIn);
}

// Bot: An event about one FFX actor, which a stand-in hears for its own alone. A game state subsystem keeps one beside the event
// that tells of everyone's, and hands out For under the event's name, as in Battle->OnHit(this).AddUObject(...).
template <typename... TArgs>
class TFFXActorEvent
{
public:
    using FHeard = TMulticastDelegate<void(TArgs...)>;

    // Bot: Ask from BeginPlay on. It goes with the stand-in.
    FHeard& For(const AActor& StandIn)
    {
        for (auto It = HeardBy.CreateIterator(); It; ++It)
        {
            if (!It->Key.IsValid()) It.RemoveCurrent();
        }
        if (const TSharedRef<FHeard>* Heard = HeardBy.Find(&StandIn)) return Heard->Get();

        FFXActorEvents::CheckStandsIn(StandIn);
        return HeardBy.Add(&StandIn, MakeShared<FHeard>()).Get();
    }

    // Bot: ActorSlot is where the FFX actor it is about is in FFX's actor array.
    void Broadcast(const UFFXActorSubsystem& Actors, int32 ActorSlot, TArgs... Args) const
    {
        if (ActorSlot == INDEX_NONE) return;

        // Bot: Gathered first, as a handler may start or stop others hearing.
        TArray<TPair<TWeakObjectPtr<const AActor>, TSharedRef<FHeard>>> Hearing;
        for (const TPair<TWeakObjectPtr<const AActor>, TSharedRef<FHeard>>& Each : HeardBy)
        {
            const AActor* StandIn = Each.Key.Get();
            if (StandIn && FFXActorEvents::SlotHeardBy(Actors, *StandIn) == ActorSlot) Hearing.Add(Each);
        }
        for (const TPair<TWeakObjectPtr<const AActor>, TSharedRef<FHeard>>& Each : Hearing)
        {
            if (Each.Key.IsValid()) Each.Value->Broadcast(Args...);
        }
    }

private:
    TMap<TWeakObjectPtr<const AActor>, TSharedRef<FHeard>> HeardBy;
};
