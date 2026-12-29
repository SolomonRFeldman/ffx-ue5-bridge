#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FFXActorLook.generated.h"

class UFFXActor;

// How FFX colours an actor's model now, as battles do: a death fades it to blue and out, petrify greys it, a threat sweeps a colour
// up it. A stand-in's meshes already have all of it, for their materials to read; this is for its lights, particles and Blueprints.
// Once FFX takes the actor away, it keeps its last colours.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, Within = FFXActor, meta = (DisplayName = "FFX Actor Look", DontUseGenericSpawnObject = "true"))
class UFFXActorLook final : public UObject
{
    GENERATED_BODY()

public:
    // Multiplies the model's colour, and its alpha the model's opacity.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Look")
    FFXBRIDGE_API FLinearColor GetTint() const;

    // Added to the model's hue, saturation and value, in that order. A saturation of -1 greys it fully, as petrify does. FFX sends a
    // hue, but doesn't draw it.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Look", meta = (DisplayName = "Get HSV Shift"))
    FFXBRIDGE_API FVector GetHsvShift() const;

    // The colour sweep multiplies the model by the start colour at the start height, by the end colour at the end height, and by a
    // blend of them between. Both are about white while nothing sweeps it.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Look")
    FFXBRIDGE_API FLinearColor GetSweepStartColour() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Look")
    FFXBRIDGE_API FLinearColor GetSweepEndColour() const;

    // The sweep's heights are world Z.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Look")
    FFXBRIDGE_API float GetSweepStartHeight() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Actor|Look")
    FFXBRIDGE_API float GetSweepEndHeight() const;
};
