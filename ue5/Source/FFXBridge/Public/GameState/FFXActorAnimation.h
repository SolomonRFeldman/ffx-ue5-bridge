#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FFXActorAnimation.generated.h"

class UAnimSequenceBase;
class UFFXActor;

// What FFX plays on an actor now. When FFX starts another motion, this tells of that one. Once FFX takes the actor away, it keeps
// its last motion.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, Within = FFXActor, meta = (DisplayName = "FFX Actor Animation", DontUseGenericSpawnObject = "true"))
class UFFXActorAnimation final : public UObject
{
    GENERATED_BODY()

public:
    // The motion's name, as an FFX Motion Set lists it, e.g. "c001_1093".
    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Animation")
    FFXBRIDGE_API FString GetMotion() const;

    // How far into it FFX is, in frames of 30 a second.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Animation")
    FFXBRIDGE_API float GetFrame() const;

    // How many frames it has.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Animation")
    FFXBRIDGE_API int32 GetFrameCount() const;

    // The animation a stand-in for the actor plays in place of FFX's, from an FFX Motion Set. None while it plays FFX's.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Animation")
    FFXBRIDGE_API UAnimSequenceBase* GetReplacement() const;
};
