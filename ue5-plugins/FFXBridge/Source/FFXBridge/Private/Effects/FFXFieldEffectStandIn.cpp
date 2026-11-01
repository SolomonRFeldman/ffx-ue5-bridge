#include "Effects/FFXFieldEffectStandIn.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

FFXFieldEffectStandIn FFXFieldEffectStandIn::Spawn(UWorld& World, const FFFXFieldEffectReplacement& Rule, const FTransform& Transform)
{
    FFXFieldEffectStandIn StandIn(Rule);
    if (!Rule.Niagara.IsNull()) StandIn.SpawnNiagara(World, Transform);
    else                        StandIn.SpawnActor(World, Transform);
    return StandIn;
}

void FFXFieldEffectStandIn::SpawnNiagara(UWorld& World, const FTransform& Transform)
{
    UNiagaraSystem* System = Rule.Niagara.LoadSynchronous();
    if (!System)
    {
        UE_LOG(LogTemp, Error, TEXT("[field-effects] '%s''s Niagara %s doesn't load; nothing spawned."), *Rule.Name, *Rule.Niagara.ToString());
        return;
    }

    constexpr bool bAutoDestroy  = false;
    constexpr bool bAutoActivate = true;
    constexpr bool bPreCullCheck = false;
    Niagara = UNiagaraFunctionLibrary::SpawnSystemAtLocation(&World, System, Transform.GetLocation(), Transform.Rotator(), Transform.GetScale3D(),
                                                             bAutoDestroy, bAutoActivate, ENCPoolMethod::None, bPreCullCheck);
    if (!Niagara.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[field-effects] '%s''s Niagara %s didn't spawn."), *Rule.Name, *Rule.Niagara.ToString());
    }
}

void FFXFieldEffectStandIn::SpawnActor(UWorld& World, const FTransform& Transform)
{
    UClass* ActorClass = Rule.ReplacedBy.LoadSynchronous();
    if (!ActorClass)
    {
        UE_LOG(LogTemp, Error, TEXT("[field-effects] '%s''s Replaced By %s doesn't load; nothing spawned."), *Rule.Name, *Rule.ReplacedBy.ToString());
        return;
    }

    FActorSpawnParameters Parameters;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Actor = World.SpawnActor<AActor>(ActorClass, Transform, Parameters);
    if (!Actor.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[field-effects] '%s''s Replaced By %s didn't spawn."), *Rule.Name, *Rule.ReplacedBy.ToString());
    }
}

bool FFXFieldEffectStandIn::IsSpawnedFrom(const FFFXFieldEffectReplacement& Other) const
{
    return Rule.Niagara == Other.Niagara && Rule.ReplacedBy == Other.ReplacedBy;
}

void FFXFieldEffectStandIn::Place(const FTransform& Transform) const
{
    if (UNiagaraComponent* Component = Niagara.Get()) Component->SetWorldTransform(Transform);
    if (AActor* Spawned = Actor.Get())                Spawned->SetActorTransform(Transform);
}

void FFXFieldEffectStandIn::Retire() const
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

void FFXFieldEffectStandIn::DestroyNow() const
{
    if (UNiagaraComponent* Component = Niagara.Get()) Component->DestroyComponent();
    if (AActor* Spawned = Actor.Get())                Spawned->Destroy();
}
