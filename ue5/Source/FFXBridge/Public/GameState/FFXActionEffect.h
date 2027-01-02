#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXElement.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXActionEffect.generated.h"

class UFFXStatusEffect;
struct FFFXActionEffectRecord;

// What using a command or an item does.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Action Effect", DontUseGenericSpawnObject = "true"))
class UFFXActionEffect final : public UObject
{
    GENERATED_BODY()

public:
    // FFX's own number for its strength, not the damage it does.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetPower() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetHitCount() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetElements() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API bool IsPhysical() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API bool IsMagical() const;

    // Whether what it does to HP, MP or the wait for the next turn is given rather than taken, as by Cure or Haste. FFX marks some
    // that do nothing to them as heals too, such as Esuna.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API bool IsHeal() const;

    // Whether it takes its statuses away rather than giving them, good ones too, as Dispel does.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API bool IsCleanse() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<UFFXStatusEffect*> GetStatuses() const;

    // Bot: The bridge's.
    static UFFXActionEffect* Make(UObject& Keeper, const FFFXActionEffectRecord& Row);

private:
    TPimplPtr<FFFXActionEffectRecord> Row;

    UPROPERTY()
    TArray<TObjectPtr<UFFXStatusEffect>> Statuses;
};
