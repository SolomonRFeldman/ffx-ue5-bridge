#pragma once

#include "CoreMinimal.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXKeyItem.generated.h"

struct FFFXKeyItemRecord;

// A thing the party has or hasn't, such as an Al Bhed primer. There is one for each of FFX's, theirs or not.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Key Item", DontUseGenericSpawnObject = "true"))
class UFFXKeyItem final : public UObject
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

    // Whether the party has it now.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables")
    FFXBRIDGE_API bool IsOwned() const;

    // Bot: The bridge's.
    static UFFXKeyItem* Make(UObject& Keeper, const FFFXKeyItemRecord& Row);

private:
    TPimplPtr<FFFXKeyItemRecord> Row;
};
