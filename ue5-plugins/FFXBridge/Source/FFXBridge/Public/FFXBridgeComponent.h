#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "FFXSharedData.h"
#include "FFXBridgeComponent.generated.h"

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

UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXBridgeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXBridgeComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(BlueprintReadOnly, Category = "FFX Bridge")
    FFXSharedData SharedData;

    UPROPERTY(BlueprintReadOnly, Category = "FFX Bridge")
    bool bIsConnected = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge")
    bool bDriveCamera = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge")
    bool bAutoCreateCamera = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion")
    float PositionScale = 0.01f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion")
    EFFXAxis XAxisSource = EFFXAxis::NegZ;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion")
    EFFXAxis YAxisSource = EFFXAxis::X;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion")
    EFFXAxis ZAxisSource = EFFXAxis::NegY;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion|Direction")
    EFFXAxis XDirSource = EFFXAxis::NegZ;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion|Direction")
    EFFXAxis YDirSource = EFFXAxis::X;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion|Direction")
    EFFXAxis ZDirSource = EFFXAxis::Y;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion")
    bool bInvertPitch = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion")
    bool bInvertYaw = false;

    UFUNCTION(BlueprintCallable, Category = "FFX Bridge")
    bool GetLatestData(FFXSharedData& OutData);

private:
    FFXSharedMemoryReader Reader;

    UPROPERTY()
    TObjectPtr<UCameraComponent> TargetCamera;

    void EnsureCamera();
    void ActivateCamera();
    void DriveCameraFromData();

    FVector ConvertPos(const FVector& FfxPos) const;
    FVector ConvertDir(const FVector& FfxDir) const;
    static float GetAxis(const FVector& V, EFFXAxis Axis);
};
