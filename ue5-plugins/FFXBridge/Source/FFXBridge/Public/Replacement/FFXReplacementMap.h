#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/SoftObjectPath.h"
#include "FFXReplacementMap.generated.h"

// Bot: One named replacement within one room: the FFX shapes that stop being captured, and the
// placed UE5 actors that stand in for them. Empty ReplacedBy means the FFX asset is simply deleted.
USTRUCT()
struct FFFXReplacement
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Name;

    // Bot: The scene key the whole system shares: FFX's own level name, e.g. "map/bsil/bsil05".
    // The room's cluster paths embed it whatever address scheme the game loads them under.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString LevelName;

    // Bot: Shape names as authored in the asset file - never runtime ids.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FString> ShapeNames;

    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FSoftObjectPath> ReplacedBy;
};

// Bot: The ReplacementMap: which FFX identities are superseded by UE5. Every shape of every
// replacement joins the suppression set the mod receives; what stands in the asset's place is
// entirely UE5's business.
UCLASS()
class FFXBRIDGE_API UFFXReplacementMap : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FFFXReplacement> Replacements;
};
