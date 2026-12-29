#pragma once

#include "CoreMinimal.h"
#include "StandIns/FFXStandInClaims.h"
#include "UObject/ObjectKey.h"

class AActor;
class UFFXActor;

// Bot: Which UE5 actor stands in for which of FFX's, as the spawner tells.
class FFFXActorStandIns
{
public:
    void Add(AActor& StandIn, UFFXActor& FfxActor, EFFXStandInRole Role);
    void Remove(const AActor& StandIn);

    TArray<AActor*> GetAll() const;
    // Bot: Those of Role, or all without one.
    TArray<AActor*> StandingInFor(const UFFXActor& FfxActor, TOptional<EFFXStandInRole> Role) const;
    UFFXActor* GetActorOf(const AActor* StandIn) const;

private:
    struct FLink
    {
        TWeakObjectPtr<AActor> StandIn;
        EFFXStandInRole Role = EFFXStandInRole::Replaces;
    };

    // Bot: Each actor's in the order they were spawned.
    TMap<TObjectKey<const UFFXActor>, TArray<FLink>> StandInsOf;
    TMap<TObjectKey<const AActor>, TWeakObjectPtr<UFFXActor>> ActorOf;
};
