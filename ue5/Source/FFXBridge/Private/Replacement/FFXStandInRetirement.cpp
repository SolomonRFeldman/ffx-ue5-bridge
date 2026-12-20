#include "Replacement/FFXStandInRetirement.h"

#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXStandInRetirement)

namespace
{
    TArray<IFFXRetiringComponent*> RetiringComponents(const AActor& Actor)
    {
        TArray<IFFXRetiringComponent*> Retiring;
        for (UActorComponent* Component : Actor.GetComponents())
        {
            if (IFFXRetiringComponent* Found = Cast<IFFXRetiringComponent>(Component)) Retiring.Add(Found);
        }
        return Retiring;
    }
}

void FFXStandInRetirement::Retire(AActor& Actor)
{
    for (IFFXRetiringComponent* Component : RetiringComponents(Actor)) Component->BeginRetiring();
    DestroyOnceRetired(Actor);
}

void FFXStandInRetirement::DestroyOnceRetired(AActor& Actor)
{
    if (Actor.IsActorBeingDestroyed()) return;
    for (const IFFXRetiringComponent* Component : RetiringComponents(Actor))
    {
        if (!Component->HasRetired()) return;
    }
    Actor.Destroy();
}
