#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FFXStats.generated.h"

struct FFFXStatsRecord;

// How strong someone is: what they are capable of, not what they have left, which is their HP and MP. It stays the same object for as
// long as they do, and answers with what is true now, with what their gear adds.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DisplayName = "FFX Stats", DontUseGenericSpawnObject = "true"))
class UFFXStats final : public UObject
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "FFX|Stats")
    FFXBRIDGE_API int32 GetStrength() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Stats")
    FFXBRIDGE_API int32 GetDefense() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Stats")
    FFXBRIDGE_API int32 GetMagic() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Stats")
    FFXBRIDGE_API int32 GetMagicDefense() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Stats")
    FFXBRIDGE_API int32 GetAgility() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Stats")
    FFXBRIDGE_API int32 GetLuck() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Stats")
    FFXBRIDGE_API int32 GetEvasion() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Stats")
    FFXBRIDGE_API int32 GetAccuracy() const;

    // Bot: The bridge's: Read gives what is true now of the one it is made for.
    static UFFXStats* Make(UObject& Whose, TFunction<const FFFXStatsRecord&()> Read);

private:
    TFunction<const FFFXStatsRecord&()> Read;
};
