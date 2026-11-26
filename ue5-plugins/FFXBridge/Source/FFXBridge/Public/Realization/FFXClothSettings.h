#pragma once

#include "CoreMinimal.h"
#include "FFXClothSettings.generated.h"

// How a realized model's cloth, such as a weapon's tassels, moves.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXClothSettings
{
    GENERATED_BODY()

    // Share of the world's gravity the cloth feels.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth")
    float GravityScale = 1.0f;

    // Share of its speed the cloth loses each 60th of a second.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "1"))
    float Damping = 0.03f;

    // How firmly the cloth keeps its modelled shape; 0 folds freely.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "1"))
    float BendStiffness = 0.1f;

    // Air speed, in cm/s, of a wind source at speed 1.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth")
    float WindSpeed = 200.0f;

    // How hard moving air pushes along its own direction.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "10"))
    float Drag = 0.2f;

    // How hard moving air pushes across its direction, which makes the cloth flutter.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cloth", meta = (ClampMin = "0", ClampMax = "10"))
    float Lift = 0.05f;
};
