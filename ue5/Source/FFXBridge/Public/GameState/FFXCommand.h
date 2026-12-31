#pragma once

#include "CoreMinimal.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXCommand.generated.h"

class UFFXActionEffect;
struct FFFXCommandRecord;

// Something a fighter can do in battle: the party's commands, spells and overdrives, and the monsters' own.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Command", DontUseGenericSpawnObject = "true"))
class UFFXCommand final : public UObject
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

    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (DisplayName = "Get MP Cost"))
    FFXBRIDGE_API int32 GetMpCost() const;

    // How much of the overdrive gauge it takes.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetOverdriveCost() const;

    // What using it does.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API UFFXActionEffect* GetEffect() const;

    // Bot: The bridge's.
    static UFFXCommand* Make(UObject& Keeper, const FFFXCommandRecord& Row);

private:
    TPimplPtr<FFFXCommandRecord> Row;

    UPROPERTY()
    TObjectPtr<UFFXActionEffect> Effect;
};
