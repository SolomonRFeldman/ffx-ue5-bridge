#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "Compositor/FFXFrameLayerSource.h"
#include "Compositor/FFXFrameWait.h"
#include "Display/FFXWindowSizeFollower.h"
#include "Input/FFXInputForwarder.h"
#include "Pause/FFXPauseKey.h"
#include "SceneCapture/FFXMirrorFence.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "Sync/FFXFrameClock.h"
#include "Sync/FFXEarlyFrameChannel.h"
#include "Sync/FFXMirrorReadTracker.h"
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

    // Bot: The FFX frame UE5 shows this frame: its frameId keys actor placements, and its camera is the one the
    // mirror's pixels were drawn with.
    bool HasFrameCamera() const { return bHasSelectedCamera; }
    const FFXStreamCamera& GetFrameCamera() const { return SelectedCamera; }
    uint32 GetFrameId() const { return SelectedFrameId; }

    // Bot: The mirrored scene of the FFX frame whose layers UE5 shows, for components ticking after this one.
    FFXShownScene GetShownScene() { return LayerSource.GetShownScene(); }

    // Bot: True on the UE5 frame that selected a new FFX update: FFX waits at the gate for the rest of it, so its
    // channels hold that update and are read in place. Readers keep what they read on every other frame.
    bool IsFrameFresh() const { return FreshOnFrame == GFrameCounter; }

private:
    FFXInputForwarder InputForwarder;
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

    void ComposeFrameLayers(float DeltaTime);
    void FollowViewportSize();
    FFXFrameLayerSource LayerSource;
    FFXFrameWait FrameWait;
    FFXMirrorReadTracker MirrorReads;

    FFXEarlyFrameChannel EarlyFrames;
    FFXMirrorFence MirrorFence;

    FFXStreamCamera SelectedCamera;
    uint32 SelectedFrameId = 0;
    uint64 FreshOnFrame = 0;
    bool bHasSelectedCamera = false;
};
