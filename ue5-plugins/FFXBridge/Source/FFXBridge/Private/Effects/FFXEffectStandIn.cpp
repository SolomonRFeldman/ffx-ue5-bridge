#include "Effects/FFXEffectStandIn.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

FFXEffectStandIn FFXEffectStandIn::Spawn(UWorld& World, const FFFXEffectStandInSource& Source, const FTransform& Transform)
{
    FFXEffectStandIn StandIn(Source);
    if (!Source.Niagara.IsNull()) StandIn.SpawnNiagara(World, Transform);
    else                          StandIn.SpawnActor(World, Transform);
    return StandIn;
}

void FFXEffectStandIn::SpawnNiagara(UWorld& World, const FTransform& Transform)
{
    UNiagaraSystem* System = Source.Niagara.LoadSynchronous();
    if (!System)
    {
        UE_LOG(LogTemp, Error, TEXT("[effects] '%s''s Niagara %s doesn't load; nothing spawned."), *Source.Name, *Source.Niagara.ToString());
        return;
    }

    constexpr bool bAutoDestroy  = false;
    constexpr bool bAutoActivate = true;
    constexpr bool bPreCullCheck = false;
    Niagara = UNiagaraFunctionLibrary::SpawnSystemAtLocation(&World, System, Transform.GetLocation(), Transform.Rotator(), Transform.GetScale3D(),
                                                             bAutoDestroy, bAutoActivate, ENCPoolMethod::None, bPreCullCheck);
    if (!Niagara.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[effects] '%s''s Niagara %s didn't spawn."), *Source.Name, *Source.Niagara.ToString());
    }
}

void FFXEffectStandIn::SpawnActor(UWorld& World, const FTransform& Transform)
{
    UClass* ActorClass = Source.ReplacedBy.LoadSynchronous();
    if (!ActorClass)
    {
        UE_LOG(LogTemp, Error, TEXT("[effects] '%s''s Replaced By %s doesn't load; nothing spawned."), *Source.Name, *Source.ReplacedBy.ToString());
        return;
    }

    FActorSpawnParameters Parameters;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Actor = World.SpawnActor<AActor>(ActorClass, Transform, Parameters);
    if (!Actor.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[effects] '%s''s Replaced By %s didn't spawn."), *Source.Name, *Source.ReplacedBy.ToString());
    }
}

void FFXEffectStandIn::Place(const FTransform& Transform) const
{
    if (UNiagaraComponent* Component = Niagara.Get()) Component->SetWorldTransform(Transform);
    if (AActor* Spawned = Actor.Get())                Spawned->SetActorTransform(Transform);
}

void FFXEffectStandIn::Retire() const
{
    if (UNiagaraComponent* Component = Niagara.Get())
    {
        // Bot: A system that already completed never completes again, so auto-destroy would never fire.
        if (Component->IsActive())
        {
            Component->SetAutoDestroy(true);
            Component->Deactivate();
        }
        else
        {
            Component->DestroyComponent();
        }
    }
    if (AActor* Spawned = Actor.Get()) Spawned->Destroy();
}

void FFXEffectStandIn::DestroyNow() const
{
    if (UNiagaraComponent* Component = Niagara.Get()) Component->DestroyComponent();
    if (AActor* Spawned = Actor.Get())                Spawned->Destroy();
}
