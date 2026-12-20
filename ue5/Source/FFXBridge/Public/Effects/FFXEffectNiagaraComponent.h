#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Replacement/FFXStandInRetirement.h"
#include "FFXEffectNiagaraComponent.generated.h"

class UNiagaraComponent;
struct FFFXEffectState;

// Bot: Plays this actor's Niagara components as the FFX effect it stands in for. Auto Activate ones start StartDelay
// seconds after the actor is on the effect (after its Effect Placement), not at the world origin it spawns at, so a
// game-agnostic system can be timed to FFX's effect. Every one gets the effect
// as user parameters each tick: FFXAttackerPosition, FFXTargetPosition (the first target's) and FFXTargetCentre (the
// distinct targets') (Position, each a character's Battle Effect Centre; the drawn-on character's when there is none,
// or the system's own location without one), FFXHasAttacker (Bool), FFXTargetCount (distinct targets) and FFXHitCount
// (Int); for the drawn-on character FFXSizeScale (Float), FFXFlying (Bool) and FFXGround (Int); for battle effects
// FFXWeaponElements (the attacker's weapon's EFFXElement bits), FFXCopy and FFXCopyCount (Int), FFXTrailStart,
// FFXTrailEnd and FFXTrailCentre (Position;
// the system's location until FFX stretches a ribbon), FFXTrailSide (Vector, Start to End, normalized), FFXTrailWidth
// (Float), FFXTrailColour (Linear Color), and after a hit FFXLastHitPosition (Position, the target's Battle Effect
// Centre) and FFXLastHitDamage (Int, HP); for spells FFXSpellPhase (Int, EFFXSpellPhase). A system uses the ones it
// exposes. When FFX's effect ends they stop emitting, and the actor goes once their live particles have.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXEffectNiagaraComponent : public UActorComponent, public IFFXRetiringComponent
{
    GENERATED_BODY()

public:
    UFFXEffectNiagaraComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    virtual void BeginRetiring() override;
    virtual bool HasRetired() const override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FFX", meta = (ClampMin = "0", Units = "s"))
    float StartDelay = 0.0f;

private:
    UFUNCTION()
    void OnSystemFinished(UNiagaraComponent* Finished);

    TArray<TWeakObjectPtr<UNiagaraComponent>> Systems;
    TArray<TWeakObjectPtr<UNiagaraComponent>> AwaitingStart;
    TArray<TWeakObjectPtr<UNiagaraComponent>> Finishing;
    float SecondsOnEffect = 0.0f;
    int32 HitsShown = 0;
    bool bRetiring = false;
};
