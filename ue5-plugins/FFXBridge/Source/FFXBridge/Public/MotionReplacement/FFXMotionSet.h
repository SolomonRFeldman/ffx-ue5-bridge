#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FFXMotionSet.generated.h"

class UAnimSequence;

// One FFX motion and the animation that plays in its place.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXMotionSetRow
{
    GENERATED_BODY()

    // The FFX motion, such as c001_1093 (Tidus running in the field). During play, ffx.ShowMotions 1 shows the motion each FFX actor plays.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    FString Motion;

    // The FFX room whose scenes to replace it in, such as 240, for a motion ffx.ShowMotions shows with a room. Two rooms can use one
    // motion key for different acting. Leave 0 for every room; a row for the room wins over one for every room.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX", meta = (ClampMin = "0"))
    int32 Room = 0;

    // Plays in its place on every body that follows FFX Pose, at FFX's speed: the whole performance, with the weapon (weapon_r), both
    // hands and any face curves as animated. FFX's expressions fill in the face curves it lacks. It can be on any skeleton whose bones are named like the
    // body's. Make it in place. Where FFX loops a motion endlessly, such as a run or a stand, it loops at its own length. Any other
    // follows FFX's frames, at 30 a second, so make it as long as FFX's clip.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    TSoftObjectPtr<UAnimSequence> Animation;

    // Bot: The motion as people name it, with its room when it has one.
    FString Describe() const { return Room ? FString::Printf(TEXT("%s in room %d"), *Motion, Room) : Motion; }
};

// The FFX motions a mod replaces with its own animations. It applies wherever it sits in the mod's content; where two mods replace
// the same motion, the one later in Mods/loadorder wins.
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
