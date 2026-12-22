#pragma once

#include "CoreMinimal.h"
#include "FFXClothSettings.generated.h"

// How a realized model's cloth, such as a weapon's tassels, moves, in Chaos Cloth's units: stock Chaos drag, with the lift
// that makes both pieces of the Brotherhood's ribbon lean in the intro's wind as far as FFX's do.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXClothSettings
{
    GENERATED_BODY()

    // How hard the cloth is pulled down: 1 as hard as FFX pulls it, 0 not at all.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth")
    float GravityScale = 1.0f;

    // How hard the cloth trails behind as the body moves: 1 as far as FFX's does, 0 not at all.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", UIMax = "2"))
    float BodyMotion = 1.0f;

    // The cloth's weight in kg/m²: silk 0.1, cotton 0.2, light leather 0.3, denim 0.4.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0.001", UIMax = "1"))
    float Density = 0.2f;

    // Aerodynamic drag coefficient: how hard air pushes on the cloth's faces.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "10"))
    float Drag = 0.035f;

    // Aerodynamic lift coefficient: how hard air pushes across its own direction, which makes the cloth flutter.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "10"))
    float Lift = 0.015f;
};
