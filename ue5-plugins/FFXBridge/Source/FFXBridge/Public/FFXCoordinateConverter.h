#pragma once

#include "CoreMinimal.h"
#include "FFXCoordinateConverter.generated.h"

UENUM(BlueprintType)
enum class EFFXAxis : uint8
{
    X = 0,
    Y,
    Z,
    NegX,
    NegY,
    NegZ,
};

USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFXCoordinateConverter
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter")
    float PositionScale = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter|Position Axis")
    EFFXAxis XAxisSource = EFFXAxis::Z;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter|Position Axis")
    EFFXAxis YAxisSource = EFFXAxis::X;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter|Position Axis")
    EFFXAxis ZAxisSource = EFFXAxis::NegY;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter|Direction Axis")
    EFFXAxis XDirSource = EFFXAxis::NegZ;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter|Direction Axis")
    EFFXAxis YDirSource = EFFXAxis::X;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter|Direction Axis")
    EFFXAxis ZDirSource = EFFXAxis::Y;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter")
    bool bInvertPitch = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Converter")
    bool bInvertYaw = false;

    FVector ConvertPosition(const FVector& FfxPos) const;
    FVector ConvertDirection(const FVector& FfxDir) const;
    FRotator ConvertRotation(const FMatrix& FfxViewMatrix) const;

    static float GetAxis(const FVector& V, EFFXAxis Axis);
};
