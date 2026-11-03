#include "Effects/FFXEffectStandIn.h"

#include "Effects/FFXEffectContext.h"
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

void FFXEffectStandIn::SetTrail(const FFFXEffectTrail& Trail) const
{
    UNiagaraComponent* Component = Niagara.Get();
    if (!Component) return;

    const FVector Span = Trail.End - Trail.Start;
    Component->SetVariablePosition(TEXT("FFXTrailStart"), Trail.Start);
    Component->SetVariablePosition(TEXT("FFXTrailEnd"), Trail.End);
    Component->SetVariablePosition(TEXT("FFXTrailCentre"), (Trail.Start + Trail.End) * 0.5);
    Component->SetVariableVec3(TEXT("FFXTrailSide"), Span.GetSafeNormal());
    Component->SetVariableFloat(TEXT("FFXTrailWidth"), static_cast<float>(Span.Size()));
    Component->SetVariableLinearColor(TEXT("FFXTrailColour"), Trail.Colour);
}

void FFXEffectStandIn::SetContext(const FFFXEffectContext& Context, bool bStarted) const
{
    if (UNiagaraComponent* Component = Niagara.Get())
    {
        const FVector Fallback = Context.bHasDrawnOn ? Context.DrawnOn.Centre : Component->GetComponentLocation();
        FVector TargetCentre = FVector::ZeroVector;
        for (const FFFXEffectCharacter& Target : Context.Targets) TargetCentre += Target.Centre;

        Component->SetVariableBool(TEXT("FFXHasAttacker"), Context.bHasAttacker);
        Component->SetVariablePosition(TEXT("FFXAttackerPosition"), Context.bHasAttacker ? Context.Attacker.Centre : Fallback);
        Component->SetVariablePosition(TEXT("FFXTargetPosition"), Context.Targets.IsEmpty() ? Fallback : Context.Targets[0].Centre);
        Component->SetVariablePosition(TEXT("FFXTargetCentre"), Context.Targets.IsEmpty() ? Fallback : TargetCentre / Context.Targets.Num());
        Component->SetVariableInt(TEXT("FFXTargetCount"), Context.Targets.Num());
        Component->SetVariableInt(TEXT("FFXHitCount"), Context.HitCount);
        Component->SetVariableInt(TEXT("FFXWeaponElements"), Context.bHasAttacker ? Context.Attacker.WeaponElements : 0);
        if (Context.bHasDrawnOn)
        {
            Component->SetVariableFloat(TEXT("FFXSizeScale"), Context.DrawnOn.SizeScale);
            Component->SetVariableBool(TEXT("FFXFlying"), Context.DrawnOn.bFlying);
            Component->SetVariableInt(TEXT("FFXGround"), Context.DrawnOn.Ground);
        }
        if (Context.Family == EFFXEffectFamily::BattleEffect)
        {
            Component->SetVariableInt(TEXT("FFXCopy"), Context.BattleEffect.Copy);
            Component->SetVariableInt(TEXT("FFXCopyCount"), Context.BattleEffect.CopyCount);
        }
        if (Context.Family == EFFXEffectFamily::Spell)
        {
            Component->SetVariableInt(TEXT("FFXSpellPhase"), static_cast<int32>(Context.Spell.Phase));
        }
    }

    AActor* Spawned = Actor.Get();
    if (!Spawned || !Spawned->Implements<UFFXEffectStandIn>()) return;
    if (bStarted) IFFXEffectStandIn::Execute_OnFFXEffectStarted(Spawned, Context);
    else          IFFXEffectStandIn::Execute_OnFFXEffectUpdated(Spawned, Context);
}

void FFXEffectStandIn::NotifyHit(const FFFXEffectContext& Context, const FFFXEffectHit& Hit) const
{
    if (UNiagaraComponent* Component = Niagara.Get())
    {
        Component->SetVariablePosition(TEXT("FFXLastHitPosition"), Hit.Target.Centre);
        Component->SetVariableInt(TEXT("FFXLastHitDamage"), Hit.HpDamage);
    }

    AActor* Spawned = Actor.Get();
    if (Spawned && Spawned->Implements<UFFXEffectStandIn>()) IFFXEffectStandIn::Execute_OnFFXEffectHit(Spawned, Context, Hit);
}

void FFXEffectStandIn::NotifyEnded(const FFFXEffectContext& Context) const
{
    AActor* Spawned = Actor.Get();
    if (Spawned && Spawned->Implements<UFFXEffectStandIn>()) IFFXEffectStandIn::Execute_OnFFXEffectEnded(Spawned, Context);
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
