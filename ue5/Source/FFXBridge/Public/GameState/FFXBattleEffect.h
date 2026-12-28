#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectRole.h"
#include "GameState/FFXBattleTypes.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXBattleEffect.generated.h"

class AActor;
struct FFFXBattleEffectRecord;

// An effect FFX plays in battle, on one character: a strike's flash, a weapon's trail, a status's glow. Once it is over it says what it
// last was. C++ keeps one in a UPROPERTY.
UCLASS(MinimalAPI, BlueprintType)
class UFFXBattleEffect : public UObject
{
    GENERATED_BODY()

public:
    // FFX is still playing it.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool IsPresent() const;

    // Its number for as long as it plays.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetInstance() const;

    // The model whose effect it is, e.g. "chr/mon/m009", or "battle common".
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API FString GetSource() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API EFFXBattleEffectRole GetRole() const;

    // Its number among its source's.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetEffNo() const;

    // Who it plays on.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API UFFXCombatant* GetDrawnOn() const;

    // FFX can play one effect on several characters, such as a copy on each target: which of them this is, from 0.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetCopy() const;

    // How many copies there are so far.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetCopyCount() const;

    // Whose action it is part of, or nobody.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API UFFXCombatant* GetAttacker() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<UFFXCombatant*> GetTargets() const;

    // Every hit it has made so far, oldest first.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<FFFXHit>& GetHits() const;

    // The ends of the newest part of a weapon trail's ribbon, on FFX's own weapon; false until FFX has stretched one. A channel of its
    // colour can go over 1.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool GetTrail(FVector& Start, FVector& End, FLinearColor& Colour) const;

    // The actors replacing it, or with Added those playing beside it.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<AActor*> GetStandIns(bool bAdded = false) const;

    // Bot: For the bridge: what FFX last said of it.
    const FFFXBattleEffectRecord& GetRecord() const;

private:
    friend class UFFXBattleObjects;

    TPimplPtr<FFFXBattleEffectRecord> Record;
    UPROPERTY(Transient)
    TObjectPtr<UFFXCombatant> DrawnOn;
    UPROPERTY(Transient)
    TObjectPtr<UFFXCombatant> Attacker;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXCombatant>> Targets;
    UPROPERTY(Transient)
    TArray<FFFXHit> Hits;
    bool bPresent = false;
};
