#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "Input/FFXInputForwarder.h"
#include "PostProcess/FFXScreenFilterStateChannel.h"
#include "SceneCapture/FFXCameraLatchChannel.h"
#include "SceneCapture/FFXMirrorFence.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "FFXBridgeComponent.generated.h"

struct FFXCameraPose;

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

    bool HasLatchCamera() const { return SelectedLatchFrameId != 0; }
    const FFXStreamCamera& GetLatchCamera() const { return SelectedLatchCamera; }
    uint32 GetLatchFrameId() const { return SelectedLatchFrameId; }

private:
    FFXInputForwarder InputForwarder;

    FFXScreenFilterStateChannel FilterState;
    uint32 LastFilterFrameId = 0;
    float SecondsSinceFrame = 0.0f;

    UPROPERTY()
    TObjectPtr<UCameraComponent> TargetCamera;

    bool bWarnedProjectionOffsetUnsupported = false;

    void DriveFrameAccurateFilters(float DeltaTime);

    APlayerController* GetPlayerController() const;

    void EnsureCamera();
    void ActivateCamera();

    void DriveCamera();

    void ApplyCameraSample(const FFXCameraPose& Sample);
    void SpawnHUD();

    FFXCameraLatchChannel CameraLatch;
    FFXMirrorFence MirrorFence;

    struct FLatchSample
    {
        uint32 FrameId = 0;
        FFXStreamCamera Camera;
    };
    TArray<FLatchSample> LatchHistory;

    FFXStreamCamera SelectedLatchCamera;
    uint32 SelectedLatchFrameId = 0;
};
