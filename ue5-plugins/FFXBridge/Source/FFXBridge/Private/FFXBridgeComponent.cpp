#include "FFXBridgeComponent.h"

#include "FFXBridgeCameraComponent.h"
#include "UiCapture/FFXBridgeHud.h"
#include "Effects/FFXEffectStreamSubsystem.h"
#include "PostProcess/FFXCrossFade.h"
#include "PostProcess/FFXFrozenFrame.h"
#include "PostProcess/FFXScreenCover.h"
#include "PostProcess/FFXFilterCover.h"
#include "PostProcess/FFXFilterRamp.h"
#include "SceneCapture/FFXCameraPose.h"
#include "Sync/FFXSyncTrace.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

UFFXBridgeComponent::UFFXBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    // Bot: Late in the frame, after UE5's own game work, so a clock-released FFX tick runs alongside it. The player
    // camera manager reads the camera after TG_PostPhysics.
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UFFXBridgeComponent::BeginPlay()
{
    Super::BeginPlay();

    InputForwarder.Open();
    FrameClock.Open();
    WorldTickStartHandle = FWorldDelegates::OnWorldTickStart.AddUObject(this, &UFFXBridgeComponent::OnWorldTickStart);
    FilterState.Open();

    EnsureCamera();
    ActivateCamera();
    SpawnHUD();
}

void UFFXBridgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (bDriveCamera) EnsureCamera();

    FFFXEarlyFrame Frame;
    if (FrameClock.IsEnabled())
    {
        if (FrameClock.AwaitReleasedFrame(EarlyFrames, Frame)) SelectReleasedFrame(Frame);
    }
    else
    {
        if (EarlyFrames.TryRead(Frame)) Remember(Frame);
        SelectCompletedFrame();
    }

    if (bForwardInput && InputForwarder.IsConnected())
    {
        InputForwarder.Update(GetPlayerController(), FrameClock.IsEnabled());
    }

    DriveFrameAccurateFilters(DeltaTime);
}

void UFFXBridgeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    FWorldDelegates::OnWorldTickStart.Remove(WorldTickStartHandle);
    FrameClock.Close();
    InputForwarder.Close();
    FilterState.Close();
    Super::EndPlay(EndPlayReason);
}

void UFFXBridgeComponent::OnWorldTickStart(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld()) return;

    FrameClock.Heartbeat();
    if (!FrameClock.IsEnabled()) return;

    const int32 TicksDue = FrameClock.TakeTicksDue();
    if (TicksDue == 0) return;

    if (bForwardInput && InputForwarder.IsConnected())
    {
        InputForwarder.Update(GetPlayerController(), true);
    }
    FrameClock.Release(TicksDue);
}

void UFFXBridgeComponent::EnsureCamera()
{
    if (TargetCamera)
        return;

    AActor* Owner = GetOwner();
    if (!Owner)
        return;

    UCameraComponent* Existing = Owner->FindComponentByClass<UCameraComponent>();
    if (Existing)
    {
        TargetCamera = Existing;
        return;
    }

    if (bAutoCreateCamera)
    {
        TargetCamera = NewObject<UFFXBridgeCameraComponent>(Owner, TEXT("FFXBridgeCamera"));
        TargetCamera->SetupAttachment(Owner->GetRootComponent());
        TargetCamera->RegisterComponent();
        TargetCamera->SetActive(true);
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: Auto-created camera component"));
    }
}

APlayerController* UFFXBridgeComponent::GetPlayerController() const
{
    return UGameplayStatics::GetPlayerController(this, 0);
}

void UFFXBridgeComponent::ActivateCamera()
{
    if (!TargetCamera)
        return;

    AActor* Owner = GetOwner();
    if (!Owner)
        return;

    APlayerController* PC = GetPlayerController();
    if (PC)
    {
        PC->SetViewTarget(Owner);
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: Set bridge camera as view target"));
    }
}

namespace
{
    FFXStreamCamera ReadCamera(const FFFXEarlyFrame& Frame, bool& bOutHasCamera)
    {
        FFXStreamCamera Camera;
        if (Frame.bHasCamera) Camera.Read(Frame.CameraBlock);
        bOutHasCamera = Frame.bHasCamera && Camera.HasInverseViewProjection();
        return Camera;
    }
}

void UFFXBridgeComponent::SelectReleasedFrame(const FFFXEarlyFrame& Frame)
{
    bool bHasCamera = false;
    const FFXStreamCamera Camera = ReadCamera(Frame, bHasCamera);
    Remember(Frame);
    Select(Frame.FrameId, bHasCamera, Camera);
    bSelectedBeforePresent = true;

    if (!FrameClock.SkipsMirrorWait())
    {
        MirrorFence.WaitOnGpu(Frame.FrameId, FFXFrameClock::AwaitCapSeconds);
    }
    FFXSyncTrace::Mark(EFFXSyncTraceEvent::UeCameraDrive, Frame.FrameId, Frame.FrameId, static_cast<uint32>(MirrorFence.CompletedValue()));
}

void UFFXBridgeComponent::SelectCompletedFrame()
{
    bSelectedBeforePresent = false;

    const uint64 Completed = MirrorFence.CompletedValue();
    for (int32 i = FrameHistory.Num() - 1; i >= 0; --i)
    {
        const FFrameSample& Candidate = FrameHistory[i];
        if (Candidate.FrameId > Completed) continue;

        if (Candidate.FrameId != SelectedFrameId) Select(Candidate.FrameId, Candidate.bHasCamera, Candidate.Camera);
        break;
    }

    FFXSyncTrace::Mark(EFFXSyncTraceEvent::UeCameraDrive,
        FrameHistory.Num() > 0 ? FrameHistory.Last().FrameId : 0, SelectedFrameId, static_cast<uint32>(Completed));
}

void UFFXBridgeComponent::Remember(const FFFXEarlyFrame& Frame)
{
    FFrameSample Sample;
    Sample.FrameId = Frame.FrameId;
    Sample.Camera = ReadCamera(Frame, Sample.bHasCamera);

    if (FrameHistory.Num() > 0)
    {
        const uint32 Newest = FrameHistory.Last().FrameId;
        if (Frame.FrameId == Newest)
        {
            FrameHistory.Last() = Sample;
            return;
        }
        // Bot: FFX restarted its frame count.
        if (Frame.FrameId < Newest) FrameHistory.Reset();
    }

    constexpr int32 MaxHistory = 8;
    FrameHistory.Add(Sample);
    if (FrameHistory.Num() > MaxHistory)
    {
        FrameHistory.RemoveAt(0, FrameHistory.Num() - MaxHistory, EAllowShrinking::No);
    }
}

void UFFXBridgeComponent::Select(uint32 FrameId, bool bHasCamera, const FFXStreamCamera& Camera)
{
    SelectedFrameId = FrameId;
    if (!bHasCamera) return;

    SelectedCamera = Camera;
    bHasSelectedCamera = true;
    if (bDriveCamera && TargetCamera) ApplyCameraSample(FFXCameraPose::From(Camera));
}

void UFFXBridgeComponent::ApplyCameraSample(const FFXCameraPose& Sample)
{
    TargetCamera->SetWorldLocation(Sample.Position);
    TargetCamera->SetWorldRotation(Sample.Rotation);
    if (Sample.FieldOfView > 0.0f)
    {
        TargetCamera->SetFieldOfView(Sample.FieldOfView);
    }

    if (UFFXBridgeCameraComponent* Bridge = Cast<UFFXBridgeCameraComponent>(TargetCamera))
    {
        Bridge->SetProjectionOffset(Sample.ProjectionOffset);
    }
    else if (!Sample.ProjectionOffset.IsZero() && !bWarnedProjectionOffsetUnsupported)
    {
        bWarnedProjectionOffsetUnsupported = true;
        UE_LOG(LogTemp, Warning,
            TEXT("FFXBridge: the level's camera is a plain UCameraComponent, so FFX's off-centre ")
            TEXT("projection (%f, %f) cannot be applied; the scene will skew against the backdrop ")
            TEXT("as the camera pans. Use UFFXBridgeCameraComponent."),
            Sample.ProjectionOffset.X, Sample.ProjectionOffset.Y);
    }
}

void UFFXBridgeComponent::SpawnHUD()
{
    APlayerController* PC = GetPlayerController();
    if (PC)
    {
        AFFXBridgeHud* Hud = PC->GetHUD<AFFXBridgeHud>();
        if (!Hud)
        {
            Hud = PC->GetWorld()->SpawnActor<AFFXBridgeHud>();
            if (Hud)
            {
                PC->MyHUD = Hud;
                UE_LOG(LogTemp, Log, TEXT("FFXBridge: HUD spawned"));
            }
        }
    }
}

namespace
{
    float CrossFadeOpacity(const FFXScreenFilterSlotState& Slot, float SecondsSinceFrame)
    {
        const float Value = Slot.Duration / 128.0f;
        const float Limit = Slot.Target / 128.0f;
        const float Rate  = (Limit >= Value ? 30.0f : -30.0f) * Slot.Step / 128.0f;

        return FMath::Clamp(FFXFilterRamp{ Value, Rate, Limit }.At(SecondsSinceFrame), 0.0f, 1.0f);
    }
}

void UFFXBridgeComponent::DriveFrameAccurateFilters(float DeltaTime)
{
    UWorld* World = GetWorld();
    UFFXEffectStreamSubsystem* Effects = World ? World->GetSubsystem<UFFXEffectStreamSubsystem>() : nullptr;
    FFXCrossFade* CrossFade = Effects ? Effects->GetCrossFade() : nullptr;
    FFXFrozenFrame* FrozenFrame = Effects ? Effects->GetFrozenFrame() : nullptr;
    FFXScreenCover* ScreenCover = Effects ? Effects->GetScreenCover() : nullptr;

    APlayerController* PC = GetPlayerController();
    AFFXBridgeHud* Hud = PC ? PC->GetHUD<AFFXBridgeHud>() : nullptr;

    const uint32 FrameId = GetFrameId();

    SecondsSinceFrame = FrameId == LastFilterFrameId ? SecondsSinceFrame + DeltaTime : 0.0f;
    LastFilterFrameId = FrameId;

    // Bot: A frame selected before FFX presents it gets its filters with that Present, after this tick; it shows the
    // last ones until then.
    FFXScreenFilterFrame Frame;
    if (FilterState.TryGet(FrameId, Frame))
    {
        LastFilterFrame = Frame;
        bHaveFilterFrame = true;
    }
    else if (bSelectedBeforePresent && bHaveFilterFrame)
    {
        Frame = LastFilterFrame;
    }
    else
    {
        if (CrossFade) CrossFade->SetOpacity(0.0f);
        if (FrozenFrame) FrozenFrame->SetHeld(false);
        if (ScreenCover) ScreenCover->SetColour(FLinearColor::Transparent);
        return;
    }

    // Bot: Both of FFX's freeze-and-draw filters work off the one snapshot, so either one holds it.
    if (FrozenFrame)
    {
        FrozenFrame->SetHeld(
            Frame.Drew(EFFXFilterDraw::BlendFrame) || Frame.Drew(EFFXFilterDraw::BrokenScreen));
    }

    if (CrossFade)
    {
        const FFXScreenFilterSlotState* Slot = Frame.FindActive(EFFXScreenFilterMode::CrossFade);
        CrossFade->SetOpacity(Slot ? CrossFadeOpacity(*Slot, SecondsSinceFrame) : 0.0f);
    }

    if (ScreenCover)
    {
        ScreenCover->SetColour(
            Frame.Drew(EFFXFilterDraw::ScreenCover) ? Frame.CoverColour : FLinearColor::Transparent);
    }

    if (Hud)
    {
        for (int32 Slot = 0; Slot < FFXScreenFilterFrame::SlotCount; ++Slot)
        {
            Hud->SetCover(Slot, FFXFilterCover::Of(Frame.Slots[Slot], SecondsSinceFrame));
        }
    }
}
