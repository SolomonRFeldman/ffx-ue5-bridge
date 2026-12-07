#pragma once

#include "CoreMinimal.h"
#include "FFXClothSettings.generated.h"

// How a realized model's cloth, such as a weapon's tassels, moves, in Chaos Cloth's units: stock Chaos drag and lift, with
// the density that makes the Brotherhood's coarse ribbon fly close to how a finely meshed copy of it does on Chaos Cloth
// with stock settings and density 0.3.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXClothSettings
{
    GENERATED_BODY()

    // Share of the world's gravity the cloth feels.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth")
    float GravityScale = 1.0f;

    // The cloth's weight in kg/m²: silk 0.1, cotton 0.2, light leather 0.3, denim 0.4.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0.001", UIMax = "1"))
    float Density = 0.2f;

    // Share of its speed the cloth loses each 60th of a second, beyond what the air takes.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "1"))
    float Damping = 0.01f;

    // Aerodynamic drag coefficient: how hard air pushes on the cloth's faces.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "10"))
    float Drag = 0.035f;

    // Aerodynamic lift coefficient: how hard air pushes across its own direction, which makes the cloth flutter.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "10"))
    float Lift = 0.035f;
};
