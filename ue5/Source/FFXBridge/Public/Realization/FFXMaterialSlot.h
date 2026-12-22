#pragma once

#include "CoreMinimal.h"
#include "FFXMaterialSlot.generated.h"

class UMaterialInterface;

// One part of an FFX model, as FFX draws it, and the material it wears.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXMaterialSlot
{
    GENERATED_BODY()

    // The FFX model, e.g. chr/sum/s004.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Model;

    // Which of the model's meshes. Most models have one, 0.
    UPROPERTY(EditAnywhere, Category = "FFX")
    int32 Mesh = 0;

    // Which part of that mesh.
    UPROPERTY(EditAnywhere, Category = "FFX")
    int32 Part = 0;

    // Empty wears the component's Material.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TObjectPtr<UMaterialInterface> Material;
};
