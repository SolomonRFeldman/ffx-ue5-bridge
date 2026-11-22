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
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

UFFXBridgeComponent::UFFXBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    // Bot: Late in the frame, giving the selected frame's filters, which FFX sends with its Present, the most time to arrive.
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

    if (bForwardInput && InputForwarder.IsConnected())
    {
        InputForwarder.Update(GetPlayerController());
    }

    if (FrameClock.TakeTickDue()) FrameClock.Release();

    // Bot: Waiting here, before anything ticks, means everything UE5 does this frame sees the FFX frame it shows.
    FFFXEarlyFrame Frame;
    if (FrameClock.AwaitReleasedFrame(EarlyFrames, Frame)) SelectReleasedFrame(Frame);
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
    // Bot: The selected frame is one FFX has already updated, so it's being drawn and the GPU wait ends as soon as it's
    // done; the cap only covers FFX stalling mid-frame.
    constexpr double MirrorWaitCapSeconds = 0.1;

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
    FreshOnFrame = GFrameCounter;
    bool bHasCamera = false;
    const FFXStreamCamera Camera = ReadCamera(Frame, bHasCamera);
    Select(Frame.FrameId, bHasCamera, Camera);
    MirrorFence.WaitOnGpu(Frame.FrameId, MirrorWaitCapSeconds);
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
    if (Hud) Hud->SetBridge(this);

    // Bot: A frame selected before FFX presents it gets its filters with that Present, after this tick; it shows the
    // newest ones until then, still timed from when those arrived, so a running fade doesn't step back.
    FFXScreenFilterFrame Frame;
    if (FilterState.TryGet(FrameId, Frame))
    {
        LastFilterFrame = Frame;
        bHaveFilterFrame = true;
    }
    else if (bHaveFilterFrame)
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

    SecondsSinceFrame = Frame.FrameId == LastFilterFrameId ? SecondsSinceFrame + DeltaTime : 0.0f;
    LastFilterFrameId = Frame.FrameId;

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
