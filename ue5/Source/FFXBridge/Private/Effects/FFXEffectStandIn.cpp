#include "Effects/FFXEffectStandIn.h"

#include "Effects/FFXEffectRegistry.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "GameFramework/Actor.h"
#include "Replacement/FFXStandInRetirement.h"

FFXEffectStandIn FFXEffectStandIn::Spawn(UWorld& World, const FFFXEffectStandInSource& Source, const FFFXEffectHandle& Effect, int32 PlacedOn)
{
    FFXEffectStandIn StandIn(Source);

    UClass* ActorClass = Source.ReplacedBy.LoadSynchronous();
    if (!ActorClass)
    {
        UE_LOG(LogTemp, Error, TEXT("[effects] stand-in %s doesn't load; nothing spawned."), *Source.ReplacedBy.ToString());
        return StandIn;
    }
    UFFXReplacementSubsystem::Get().CheckLoadedStandIn(*ActorClass);

    AActor* Spawned = World.SpawnActorDeferred<AActor>(ActorClass, FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Spawned)
    {
        UE_LOG(LogTemp, Error, TEXT("[effects] stand-in %s didn't spawn."), *Source.ReplacedBy.ToString());
        return StandIn;
    }

    StandIn.Actor = Spawned;
    StandIn.Registry = World.GetSubsystem<UFFXEffectRegistry>();
    StandIn.Registry->Bind(*Spawned, Effect, PlacedOn, Source.bHides);
    Spawned->FinishSpawning(FTransform::Identity);
    StandIn.Registry->OnStandInAppeared.Broadcast(*Spawned, Effect.Family);
    return StandIn;
}

void FFXEffectStandIn::Retire() const
{
    UFFXEffectRegistry* ActorRegistry = Registry.Get();
    AActor* Spawned = Actor.Get();
    if (Spawned && ActorRegistry) ActorRegistry->OnStandInLeft.Broadcast(*Spawned, ActorRegistry->GetBoundEffect(Spawned).Family);
    if (ActorRegistry) ActorRegistry->Unbind(Actor);
    if (Spawned) FFXStandInRetirement::Retire(*Spawned);
}

void FFXEffectStandIn::DestroyNow() const
{
    if (AActor* Spawned = Actor.Get()) Spawned->Destroy();
}
