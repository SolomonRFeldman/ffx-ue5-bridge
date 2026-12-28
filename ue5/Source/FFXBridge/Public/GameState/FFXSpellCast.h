#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectContext.h"
#include "GameState/FFXBattleTypes.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXSpellCast.generated.h"

class AActor;
struct FFFXSpellCastRecord;

// A spell someone casts, for as long as FFX plays it. Once it is over it says what it last was. C++ keeps one in a UPROPERTY.
UCLASS(MinimalAPI, BlueprintType)
class UFFXSpellCast : public UObject
{
    GENERATED_BODY()

public:
    // FFX is still playing it.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool IsPresent() const;

    // FFX's number for the spell's visuals, by which a stand-in replaces it.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetMagicId() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API EFFXSpellPhase GetPhase() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API UFFXCombatant* GetCaster() const;

    // Which of its caster's casts this is.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetCastNumber() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<UFFXCombatant*> GetTargets() const;

    // Every hit it has made so far, oldest first.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<FFFXHit>& GetHits() const;

    // The actors replacing it, or with Added those playing beside it; one for each target.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<AActor*> GetStandIns(bool bAdded = false) const;

    // Bot: For the bridge: what FFX last said of it.
    const FFFXSpellCastRecord& GetRecord() const;

private:
    friend class UFFXBattleObjects;

    TPimplPtr<FFFXSpellCastRecord> Record;
    UPROPERTY(Transient)
    TObjectPtr<UFFXCombatant> Caster;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXCombatant>> Targets;
    UPROPERTY(Transient)
    TArray<FFFXHit> Hits;
    bool bPresent = false;
};
