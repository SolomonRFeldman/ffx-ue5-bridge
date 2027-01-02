#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXGearAbility.generated.h"

class UFFXStatusEffect;
struct FFFXGearAbilityRecord;

// An ability a weapon or a piece of armour can have.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Gear Ability", DontUseGenericSpawnObject = "true"))
class UFFXGearAbility final : public UObject
{
    GENERATED_BODY()

public:
    // FFX's own number for it.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetId() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API FString GetName() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API FString GetDescription() const;

    // Whether it works only while its wearer's HP is low.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (DisplayName = "Is SOS"))
    FFXBRIDGE_API bool IsSos() const;

    // Its wearer attacks with these.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetStrikeElements() const;

    // Damage of these heals its wearer.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetAbsorbedElements() const;

    // Damage of these does nothing to its wearer.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetNullifiedElements() const;

    // Damage of these is halved.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetResistedElements() const;

    // Damage of these is greater.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXElement> GetWeakToElements() const;

    // Its wearer's attacks can give these.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<UFFXStatusEffect*> GetInflictedStatuses() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<UFFXStatusEffect*> GetResistedStatuses() const;

    // Its wearer always has these in battle.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXStatus> GetAutoStatuses() const;

    // What each of Get Increased Stats gains, in percent.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetStatIncrease() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXStat> GetIncreasedStats() const;

    // What it does besides its elements, statuses and stats, such as Sensor.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API TArray<EFFXGearAbilityEffect> GetEffects() const;

    // Bot: The bridge's.
    static UFFXGearAbility* Make(UObject& Keeper, const FFFXGearAbilityRecord& Row);

private:
    TPimplPtr<FFFXGearAbilityRecord> Row;

    UPROPERTY()
    TArray<TObjectPtr<UFFXStatusEffect>> InflictedStatuses;

    UPROPERTY()
    TArray<TObjectPtr<UFFXStatusEffect>> ResistedStatuses;
};
