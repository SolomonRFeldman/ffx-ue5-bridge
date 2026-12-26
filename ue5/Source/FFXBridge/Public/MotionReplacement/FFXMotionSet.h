#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FFXMotionSet.generated.h"

class UAnimSequenceBase;

// One FFX motion and the animation that plays in its place.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXMotionSetRow
{
    GENERATED_BODY()

    // The FFX motion, such as c001_1093 (Tidus running in the field). During play, ffx.ShowMotions 1 shows the motion each FFX actor plays.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    FString Motion;

    // Plays in place of the whole motion on every body that follows FFX Pose, at FFX's speed: the whole performance, with the weapon (weapon_r), both
    // hands and any face curves as animated. FFX's expressions fill in the face curves it lacks. It can be on any skeleton whose bones are named like the
    // body's. Make it in place. Where FFX loops a motion endlessly, such as a run or a stand, it loops at its own length. Any other
    // follows FFX's frames, at 30 a second, so make it as long as FFX's motion, which ffx.ShowMotions shows. An Animation Composite
    // plays several animations end to end.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX", meta = (AllowedClasses = "/Script/Engine.AnimSequence,/Script/Engine.AnimComposite"))
    TSoftObjectPtr<UAnimSequenceBase> Animation;
};

// The FFX motions a mod replaces with its own animations. It applies wherever it sits in the mod's content; where two mods replace
// the same motion, the one later in the load order wins.
UCLASS(BlueprintType)
class FFXBRIDGE_API UFFXMotionSet : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX", meta = (TitleProperty = "{Motion}: {Animation}"))
    TArray<FFFXMotionSetRow> Rows;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
