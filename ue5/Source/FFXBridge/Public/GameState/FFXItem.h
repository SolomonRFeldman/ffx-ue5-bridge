#pragma once

#include "CoreMinimal.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXItem.generated.h"

class UFFXActionEffect;
struct FFFXItemRecord;

// An item the party can carry. There is one for each of FFX's, carried or not.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Item", DontUseGenericSpawnObject = "true"))
class UFFXItem final : public UObject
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

    // How many the party carries now, 0 for none.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API int32 GetCount() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API bool IsUsableInBattle() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API bool IsUsableOutsideBattle() const;

    // What using it does.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API UFFXActionEffect* GetEffect() const;

    // Bot: The bridge's.
    static UFFXItem* Make(UObject& Keeper, const FFFXItemRecord& Row);

private:
    TPimplPtr<FFFXItemRecord> Row;

    UPROPERTY()
    TObjectPtr<UFFXActionEffect> Effect;
};
