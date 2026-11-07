#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "Input/FFXInputForwarder.h"
#include "PostProcess/FFXScreenFilterStateChannel.h"
#include "SceneCapture/FFXMirrorFence.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "Sync/FFXFrameClock.h"
#include "Sync/FFXEarlyFrameChannel.h"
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

    // Bot: The FFX frame UE5 shows this frame: its frameId keys the mirror slot and actor placements, and its camera
    // is the one the mirror's pixels were drawn with.
    bool HasFrameCamera() const { return bHasSelectedCamera; }
    const FFXStreamCamera& GetFrameCamera() const { return SelectedCamera; }
    uint32 GetFrameId() const { return SelectedFrameId; }

private:
    FFXInputForwarder InputForwarder;
    FFXFrameClock FrameClock;
    FDelegateHandle WorldTickStartHandle;

    void OnWorldTickStart(UWorld* World, ELevelTick TickType, float DeltaSeconds);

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

    // Bot: Clock mode: the released update, whose pixels the GPU waits for. Free-running: the newest update whose
    // pixels the mirror fence says are done.
    void SelectReleasedFrame(const FFFXEarlyFrame& Frame);
    void SelectCompletedFrame();

    void Remember(const FFFXEarlyFrame& Frame);
    void Select(uint32 FrameId, bool bHasCamera, const FFXStreamCamera& Camera);

    void ApplyCameraSample(const FFXCameraPose& Sample);
    void SpawnHUD();

    FFXEarlyFrameChannel EarlyFrames;
    FFXMirrorFence MirrorFence;

    struct FFrameSample
    {
        uint32 FrameId = 0;
        bool bHasCamera = false;
        FFXStreamCamera Camera;
    };
    TArray<FFrameSample> FrameHistory;

    FFXStreamCamera SelectedCamera;
    uint32 SelectedFrameId = 0;
    bool bHasSelectedCamera = false;
    bool bSelectedBeforePresent = false;

    FFXScreenFilterFrame LastFilterFrame;
    bool bHaveFilterFrame = false;
};
