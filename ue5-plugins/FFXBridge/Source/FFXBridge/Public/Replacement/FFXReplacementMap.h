#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"
#include "FFXReplacementMap.generated.h"

class AActor;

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

// An FFX model to replace.
USTRUCT()
struct FFFXActorReplacement
{
    GENERATED_BODY()

    // Every FFX actor using this model is replaced, e.g. chr/pc/c001.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Model;

    // Asset spawned in place of the FFX actor.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftClassPtr<AActor> ReplacedBy;

    // Turn off to bring FFX's model back without losing this entry.
    UPROPERTY(EditAnywhere, Category = "FFX")
    bool bEnabled = true;
};

// Bot: The ReplacementMap: which FFX identities are superseded by UE5. Every shape of every
// replacement and every actor replacement's model joins the suppression set the mod receives; what
// stands in the asset's place is entirely UE5's business.
UCLASS()
class FFXBRIDGE_API UFFXReplacementMap : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FFFXReplacement> Replacements;

    // Replaces FFX actors with UE5 ones. An FFX actor with no replacement marked simply disappears.
    UPROPERTY(EditAnywhere, Category = "FFX|Actors")
    TArray<FFFXActorReplacement> ActorReplacements;

#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
