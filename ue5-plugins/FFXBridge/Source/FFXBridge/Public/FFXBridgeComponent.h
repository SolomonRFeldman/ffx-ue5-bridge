#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "Input/FFXInputForwarder.h"
#include "PostProcess/FFXScreenFilterChannel.h"
#include "PostProcess/FFXScreenFade.h"
#include "FFXBridgeComponent.generated.h"

UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXBridgeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXBridgeComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge")
    bool bDriveCamera = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge")
    bool bAutoCreateCamera = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Input")
    bool bForwardInput = true;

    UFUNCTION(BlueprintPure, Category = "FFX Bridge|Input")
    bool IsInputConnected() const { return InputForwarder.IsConnected(); }

private:
    FFXInputForwarder InputForwarder;

    FFXScreenFilterChannel ScreenFilters;
    TArray<FFXScreenFilter> PolledFilters;

    FFXScreenFade ScreenFade;

    UPROPERTY()
    TObjectPtr<UCameraComponent> TargetCamera;

    bool bWarnedProjectionOffsetUnsupported = false;

    struct FCameraSample
    {
        FVector Position = FVector::ZeroVector;
        FQuat Rotation = FQuat::Identity;
        float FieldOfView = 0.0f;
        FVector2D ProjectionOffset = FVector2D::ZeroVector;
    };

    APlayerController* GetPlayerController() const;

    void EnsureCamera();
    void ActivateCamera();

    FCameraSample ConvertCameraSample(const FVector& ViewForward, const FVector& ViewUp,
                                      const FVector& EyePosition, double ProjectionM00,
                                      const FVector2D& ProjectionOffset) const;

    void DriveCamera();

    void ApplyCameraSample(const FCameraSample& Sample);
    void SpawnHUD();
    TWeakObjectPtr<class UFFXSceneGeometryComponent> StreamCameraSource;
    int64 StreamCameraRevision = 0;
    bool bSearchedForStreamSource = false;
};
