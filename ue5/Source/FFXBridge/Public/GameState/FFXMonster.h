#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXMonster.generated.h"

class UFFXStats;
class UFFXStatusEffect;
struct FFFXMonsterRecord;

// A kind of monster, as it is at the start of any battle.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Monster", DontUseGenericSpawnObject = "true"))
class UFFXMonster final : public UObject
{
    GENERATED_BODY()

public:
    // FFX's own number for it.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetId() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API FString GetName() const;

    // What a weapon with Sensor shows of it.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API FString GetSensorText() const;

    // What Scan shows of it.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API FString GetScanText() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (DisplayName = "Get HP"))
    FFXBRIDGE_API int32 GetHp() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (DisplayName = "Get MP"))
    FFXBRIDGE_API int32 GetMp() const;

    // A last hit that does at least this much is an overkill.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetOverkillThreshold() const;

    // Its strength, defense and so on.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API UFFXStats* GetStats() const;

    // Damage of these heals it.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetAbsorbedElements() const;

    // Damage of these does nothing to it.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetNullifiedElements() const;

    // Damage of these is halved.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetResistedElements() const;

    // Damage of these is greater.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetWeakToElements() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<UFFXStatusEffect*> GetResistedStatuses() const;

    // It always has these.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXStatus> GetAutoStatuses() const;

    // Bot: The bridge's.
    static UFFXMonster* Make(UObject& Keeper, const FFFXMonsterRecord& Row);

private:
    TPimplPtr<FFFXMonsterRecord> Row;

    UPROPERTY()
    TArray<TObjectPtr<UFFXStatusEffect>> ResistedStatuses;

    UPROPERTY()
    TObjectPtr<UFFXStats> Stats;
};
