#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "UObject/Object.h"
#include "FFXStatusEffect.generated.h"

struct FFFXStatusEffectRecord;

// A status given, taken away or resisted.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Status Effect", DontUseGenericSpawnObject = "true"))
class UFFXStatusEffect final : public UObject
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API EFFXStatus GetStatus() const;

    // FFX's percentage; over 100 gets past resistance, or as resistance, holds against anything less.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetChance() const;

    // How many turns it stays; 0 when that has no count.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetTurns() const;

    // Bot: The bridge's: one for each row, in their order.
    static TArray<TObjectPtr<UFFXStatusEffect>> MakeEach(UObject& Whose, const TArray<FFFXStatusEffectRecord>& Rows);

private:
    EFFXStatus Status = EFFXStatus::Death;
    int32 Chance = 0;
    int32 Turns = 0;
};
