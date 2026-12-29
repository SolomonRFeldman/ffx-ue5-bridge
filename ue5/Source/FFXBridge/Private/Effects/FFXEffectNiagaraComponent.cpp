#include "Effects/FFXEffectNiagaraComponent.h"

#include "Effects/FFXEffectPlacementComponent.h"
#include "Effects/FFXEffectRegistry.h"
#include "Effects/FFXWeaponTrailPoints.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXLevelEffect.h"
#include "NiagaraComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXEffectNiagaraComponent)

namespace
{
    void SetParameters(UNiagaraComponent& Niagara, const FFFXEffectState& State, const UFFXActorSubsystem& Actors, bool bNewHit)
    {
        const FFFXEffectContext& Context = State.Context;
        const FVector Own = Niagara.GetComponentLocation();
        const UFFXActor* BoundTo = Context.LevelEffect ? Context.LevelEffect->GetBoundActor() : nullptr;
        const FVector Fallback = BoundTo ? BoundTo->GetModelPoint(EFFXModelPoint::BattleEffect) : Context.bHasDrawnOn ? Context.DrawnOn.Centre : Own;
        // Bot: Some battle effects list a target once per hit; centre and count go by distinct characters.
        TArray<int32, TInlineAllocator<8>> Distinct;
        FVector TargetCentre = FVector::ZeroVector;
        for (const FFFXEffectCharacter& Target : Context.Targets)
        {
            if (Distinct.Contains(Target.Chr)) continue;
            Distinct.Add(Target.Chr);
            TargetCentre += Target.Centre;
        }

        Niagara.SetVariableBool(TEXT("FFXHasAttacker"), Context.bHasAttacker);
        Niagara.SetVariablePosition(TEXT("FFXAttackerPosition"), Context.bHasAttacker ? Context.Attacker.Centre : Fallback);
        Niagara.SetVariablePosition(TEXT("FFXTargetPosition"), Context.Targets.IsEmpty() ? Fallback : Context.Targets[0].Centre);
        Niagara.SetVariablePosition(TEXT("FFXTargetCentre"), Distinct.IsEmpty() ? Fallback : TargetCentre / Distinct.Num());
        Niagara.SetVariableInt(TEXT("FFXTargetCount"), Distinct.Num());
        Niagara.SetVariableInt(TEXT("FFXHitCount"), Context.HitCount);
        if (Context.bHasDrawnOn && Context.DrawnOn.bHasBody)
        {
            Niagara.SetVariableFloat(TEXT("FFXSizeScale"), Context.DrawnOn.SizeScale);
            Niagara.SetVariableBool(TEXT("FFXFlying"), Context.DrawnOn.bFlying);
            Niagara.SetVariableInt(TEXT("FFXGround"), Context.DrawnOn.Ground);
        }
        if (Context.Family == EFFXEffectFamily::BattleEffect)
        {
            const FFFXBattleEffectDetails& Battle = Context.BattleEffect;
            Niagara.SetVariableInt(TEXT("FFXWeaponElements"), Context.bHasAttacker ? Context.Attacker.WeaponElements : 0);
            Niagara.SetVariableInt(TEXT("FFXCopy"), Battle.Copy);
            Niagara.SetVariableInt(TEXT("FFXCopyCount"), Battle.CopyCount);

            // Bot: Until FFX has stretched a ribbon, a zero-width one at the system rather than a default of the world origin.
            // Once it has, the weapon's own points as UE5 shows them this frame, else FFX's from its last update.
            FVector Start = Battle.bHasTrail ? Battle.TrailStart : Own;
            FVector End   = Battle.bHasTrail ? Battle.TrailEnd : Own;
            if (Battle.bHasTrail && Context.DrawnOn.bHasModel) FFXWeaponTrailPoints::Find(Actors, Context.DrawnOn.ActorSlot, Start, End);
            const FVector Span  = End - Start;
            Niagara.SetVariablePosition(TEXT("FFXTrailStart"), Start);
            Niagara.SetVariablePosition(TEXT("FFXTrailEnd"), End);
            Niagara.SetVariablePosition(TEXT("FFXTrailCentre"), (Start + End) * 0.5);
            Niagara.SetVariableVec3(TEXT("FFXTrailSide"), Span.GetSafeNormal());
            Niagara.SetVariableFloat(TEXT("FFXTrailWidth"), static_cast<float>(Span.Size()));
            Niagara.SetVariableLinearColor(TEXT("FFXTrailColour"), Battle.TrailColour);
        }
        if (Context.Family == EFFXEffectFamily::Spell)
        {
            Niagara.SetVariableInt(TEXT("FFXSpellPhase"), static_cast<int32>(Context.Spell.Phase));
        }
        if (bNewHit)
        {
            const FFFXEffectHit& Last = State.Hits.Last();
            Niagara.SetVariablePosition(TEXT("FFXLastHitPosition"), Last.Target.Centre);
            Niagara.SetVariableInt(TEXT("FFXLastHitDamage"), Last.HpDamage);
        }
    }
}

UFFXEffectNiagaraComponent::UFFXEffectNiagaraComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UFFXEffectNiagaraComponent::BeginPlay()
{
    Super::BeginPlay();

    TArray<UNiagaraComponent*> Found;
    GetOwner()->GetComponents(Found);
    Systems.Append(Found);

    const UFFXEffectRegistry* Registry = GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    if (!Registry || !Registry->GetBoundEffect(GetOwner()).IsSet())
    {
        SetComponentTickEnabled(false);
        return;
    }
    if (Found.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("[effects] %s's Effect Niagara has no Niagara component to play."), *GetNameSafe(GetOwner()));
        SetComponentTickEnabled(false);
        return;
    }

    TArray<UFFXEffectPlacementComponent*> Placements;
    GetOwner()->GetComponents(Placements);
    for (UFFXEffectPlacementComponent* Placement : Placements) AddTickPrerequisiteComponent(Placement);

    // Bot: Auto Activate starts a system as the actor spawns, at the world origin; it starts again on the effect.
    for (UNiagaraComponent* Niagara : Found)
    {
        if (!Niagara->bAutoActivate) continue;
        Niagara->DeactivateImmediate();
        AwaitingStart.Add(Niagara);
    }
}

void UFFXEffectNiagaraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    const FFFXEffectState* State = GetWorld()->GetSubsystem<UFFXEffectRegistry>()->GetBoundState(GetOwner());
    if (!State) return;

    const UFFXActorSubsystem& Actors = *GetWorld()->GetSubsystem<UFFXActorSubsystem>();
    const bool bNewHit = State->Hits.Num() > HitsShown;
    HitsShown = State->Hits.Num();
    for (const TWeakObjectPtr<UNiagaraComponent>& Niagara : Systems)
    {
        if (Niagara.IsValid()) SetParameters(*Niagara, *State, Actors, bNewHit);
    }
    if (AwaitingStart.IsEmpty()) return;
    SecondsOnEffect += DeltaTime;
    if (SecondsOnEffect < StartDelay) return;
    for (const TWeakObjectPtr<UNiagaraComponent>& Niagara : AwaitingStart)
    {
        if (Niagara.IsValid()) Niagara->Activate(true);
    }
    AwaitingStart.Reset();
}

void UFFXEffectNiagaraComponent::BeginRetiring()
{
    if (bRetiring) return;
    bRetiring = true;
    SetComponentTickEnabled(false);
    AwaitingStart.Reset();

    // Bot: Listed before any deactivates, as one with no live particles finishes inside Deactivate.
    for (const TWeakObjectPtr<UNiagaraComponent>& Niagara : Systems)
    {
        if (Niagara.IsValid() && Niagara->IsActive()) Finishing.Add(Niagara);
    }
    for (const TWeakObjectPtr<UNiagaraComponent>& Niagara : TArray<TWeakObjectPtr<UNiagaraComponent>>(Finishing))
    {
        if (!Niagara.IsValid()) continue;
        Niagara->OnSystemFinished.AddUniqueDynamic(this, &UFFXEffectNiagaraComponent::OnSystemFinished);
        Niagara->Deactivate();
    }
}

bool UFFXEffectNiagaraComponent::HasRetired() const
{
    return bRetiring && !Finishing.ContainsByPredicate([](const TWeakObjectPtr<UNiagaraComponent>& Niagara) { return Niagara.IsValid(); });
}

void UFFXEffectNiagaraComponent::OnSystemFinished(UNiagaraComponent* Finished)
{
    Finishing.Remove(Finished);
    if (HasRetired()) FFXStandInRetirement::DestroyOnceRetired(*GetOwner());
}
