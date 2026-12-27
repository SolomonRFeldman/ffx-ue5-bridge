#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "Display/FFXWindowSizeFollower.h"
#include "Input/FFXInputForwarder.h"
#include "Input/FFXRumble.h"
#include "Pause/FFXPauseKey.h"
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

    // Bot: Connects to FFX here, as nothing begins play until FFX is in a room (AFFXBridgeGameMode).
    virtual void InitializeComponent() override;
    virtual void UninitializeComponent() override;
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge")
    bool bDriveCamera = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge")
    bool bAutoCreateCamera = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Input")
    bool bForwardInput = true;

    UFUNCTION(BlueprintPure, Category = "FFX Bridge|Input")
    bool IsInputConnected() const { return InputForwarder.IsConnected(); }

    // Bot: The FFX frame UE5 shows this frame: its frameId keys actor placements, and its camera is the one the
    // mirror's pixels were drawn with.
    bool HasFrameCamera() const { return bHasSelectedCamera; }
    const FFXStreamCamera& GetFrameCamera() const { return SelectedCamera; }
    uint32 GetFrameId() const { return SelectedFrameId; }

    // Bot: True on the UE5 frame that selected a new FFX update: FFX waits at the gate for the rest of it, so its
    // channels hold that update and are read in place. Readers keep what they read on every other frame.
    bool IsFrameFresh() const { return FreshOnFrame == GFrameCounter; }

private:
    FFXInputForwarder InputForwarder;
    FFXRumble Rumble;
    FFXPauseKey PauseKey;
    FFXWindowSizeFollower WindowSizeFollower;
    FFXFrameClock FrameClock;
    FDelegateHandle WorldTickStartHandle;

    void OnWorldTickStart(UWorld* World, ELevelTick TickType, float DeltaSeconds);

    UPROPERTY()
    TObjectPtr<UCameraComponent> TargetCamera;

    bool bWarnedProjectionOffsetUnsupported = false;

    APlayerController* GetPlayerController() const;

    void EnsureCamera();
    void ActivateCamera();

    // Bot: The released update, whose pixels the GPU waits for.
    void SelectReleasedFrame(const FFFXEarlyFrame& Frame);
    void Select(uint32 FrameId, bool bHasCamera, const FFXStreamCamera& Camera);

    void ApplyCameraSample(const FFXCameraPose& Sample);

    void ShowFrame(float DeltaSeconds);
    void FitFfxScreenToViewport();

    FFXEarlyFrameChannel EarlyFrames;
    FFXMirrorFence MirrorFence;

    FFXStreamCamera SelectedCamera;
    uint32 SelectedFrameId = 0;
    // Bot: No frame yet: a packaged game's first frame is number 0.
    uint64 FreshOnFrame = MAX_uint64;
    bool bHasSelectedCamera = false;
};
