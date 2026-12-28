#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXActorListener.h"
#include "GameState/FFXBattleSubsystem.h"
#include "FFXBattleListeners.generated.h"

UCLASS(MinimalAPI)
class UFFXHitListener : public UFFXActorListener
{
    GENERATED_BODY()

public:
    // Runs On Hit for every hit on the character this Blueprint stands in for, misses included. A weapon's hears its wielder's.
    UFUNCTION(BlueprintCallable, Category = "FFX|Battle", meta = (BlueprintInternalUseOnly = "true", DefaultToSelf = "StandIn"))
    static UFFXHitListener* ListenForHits(AActor* StandIn);

    UPROPERTY(BlueprintAssignable)
    FFFXHitEvent OnHit;

protected:
    virtual void Listen(UWorld& World, AActor& Heard) override;

private:
    void Tell(const FFFXHit& Hit);
};

UCLASS(MinimalAPI)
class UFFXTurnListener : public UFFXActorListener
{
    GENERATED_BODY()

public:
    // Runs On Turn Started each time the character this Blueprint stands in for gets a turn. A weapon's hears its wielder's.
    UFUNCTION(BlueprintCallable, Category = "FFX|Battle", meta = (BlueprintInternalUseOnly = "true", DefaultToSelf = "StandIn"))
    static UFFXTurnListener* ListenForTurns(AActor* StandIn);

    UPROPERTY(BlueprintAssignable)
    FFFXCombatantEvent OnTurnStarted;

protected:
    virtual void Listen(UWorld& World, AActor& Heard) override;

private:
    void Tell(const FFFXCombatant& Combatant);
};

UCLASS(MinimalAPI)
class UFFXHpListener : public UFFXActorListener
{
    GENERATED_BODY()

public:
    // Runs On HP Changed each time the character this Blueprint stands in for has other HP. A weapon's hears its wielder's.
    UFUNCTION(BlueprintCallable, Category = "FFX|Battle", meta = (BlueprintInternalUseOnly = "true", DefaultToSelf = "StandIn", DisplayName = "Listen For HP Changes"))
    static UFFXHpListener* ListenForHpChanges(AActor* StandIn);

    UPROPERTY(BlueprintAssignable)
    FFFXHpEvent OnHpChanged;

protected:
    virtual void Listen(UWorld& World, AActor& Heard) override;

private:
    void Tell(const FFFXCombatant& Combatant, int32 PreviousHp);
};

UCLASS(MinimalAPI)
class UFFXDefeatListener : public UFFXActorListener
{
    GENERATED_BODY()

public:
    // Runs On Defeated each time the character this Blueprint stands in for falls. A weapon's hears its wielder's.
    UFUNCTION(BlueprintCallable, Category = "FFX|Battle", meta = (BlueprintInternalUseOnly = "true", DefaultToSelf = "StandIn"))
    static UFFXDefeatListener* ListenForDefeat(AActor* StandIn);

    UPROPERTY(BlueprintAssignable)
    FFFXCombatantEvent OnDefeated;

protected:
    virtual void Listen(UWorld& World, AActor& Heard) override;

private:
    void Tell(const FFFXCombatant& Combatant);
};
