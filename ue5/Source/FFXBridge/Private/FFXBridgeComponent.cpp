#include "FFXBridgeComponent.h"

#include "FFXBridgeCameraComponent.h"
#include "Channels/FFXChannelSubsystem.h"
#include "Display/FFXScreenAspect.h"
#include "Effects/FFXEffectStreamSubsystem.h"
#include "GameState/FFXCameraSubsystem.h"
#include "GameState/FFXSessionSubsystem.h"
#include "SceneCapture/FFXCameraPose.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Kismet/GameplayStatics.h"

UFFXBridgeComponent::UFFXBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
    bWantsInitializeComponent = true;
}

void UFFXBridgeComponent::InitializeComponent()
{
    Super::InitializeComponent();

    InputForwarder.Open();
    FrameClock.Open();
    Rumble.Open(*GetWorld()->GetSubsystem<UFFXChannelSubsystem>());
    WorldTickStartHandle = FWorldDelegates::OnWorldTickStart.AddUObject(this, &UFFXBridgeComponent::OnWorldTickStart);
}

void UFFXBridgeComponent::BeginPlay()
{
    Super::BeginPlay();
    EnsureCamera();
    ActivateCamera();
}

void UFFXBridgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (bDriveCamera) EnsureCamera();
}

namespace
{
    // Bot: The viewport client lays its players out from its split-screen table before every draw, so the view goes there.
    // UE truncates the sizes times the viewport's to whole pixels; the margin keeps float error from losing one, and is
    // too small to push the view past a viewport that has just grown.
    void PlaceView(UGameViewportClient& GameViewport, const FIntRect& Screen, FIntPoint Viewport)
    {
        constexpr float Margin = 1.0f / 64.0f;
        const FVector2f ViewportSize(Viewport);
        const FVector2f Origin = (FVector2f(Screen.Min) + Margin) / ViewportSize;
        const FVector2f Size = (FVector2f(Screen.Size()) + Margin) / ViewportSize;
        GameViewport.SplitscreenInfo[ESplitScreenType::None].PlayerData[0] = FPerPlayerSplitscreenData(Size.X, Size.Y, Origin.X, Origin.Y);
    }
}

void UFFXBridgeComponent::FitFfxScreenToViewport()
{
    UGameViewportClient* GameViewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (!GameViewport || !GameViewport->Viewport) return;

    const FIntPoint Viewport = GameViewport->Viewport->GetSizeXY();
    const FIntRect Screen = FFXScreenAspect::FitInside(Viewport);
    if (Screen.IsEmpty()) return;

    PlaceView(*GameViewport, Screen, Viewport);

    if (const UFFXEffectStreamSubsystem* Effects = GetWorld()->GetSubsystem<UFFXEffectStreamSubsystem>())
        WindowSizeFollower.Follow(Effects->GetShownSession(), Screen.Size());
}

void UFFXBridgeComponent::ShowFrame(float DeltaSeconds)
{
    UFFXEffectStreamSubsystem* Effects = GetWorld()->GetSubsystem<UFFXEffectStreamSubsystem>();
    if (!Effects) return;

    Effects->ShowFrame(SelectedFrameId, GetWorld()->GetSubsystem<UFFXCameraSubsystem>()->GetFrameCamera().GetDepthMapping(), DeltaSeconds);
}

void UFFXBridgeComponent::UninitializeComponent()
{
    FWorldDelegates::OnWorldTickStart.Remove(WorldTickStartHandle);
    FrameClock.Close();
    InputForwarder.Close();
    Super::UninitializeComponent();
}

namespace
{
    void RaiseGameStateEvents(const UWorld& World)
    {
        if (!World.HasBegunPlay()) return;
        for (UFFXGameStateSubsystem* Subsystem : World.GetSubsystemArrayCopy<UFFXGameStateSubsystem>()) Subsystem->RaiseEvents();
    }
}

void UFFXBridgeComponent::OnWorldTickStart(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld()) return;

    FitFfxScreenToViewport();

    APlayerController* PlayerController = GetPlayerController();
    UFFXSessionSubsystem& Session = *World->GetSubsystem<UFFXSessionSubsystem>();
    TArray<FKey> PauseKeys;
    if (PlayerController && World->HasBegunPlay())
    {
        PauseKey.Follow(*PlayerController, Session);
        PauseKeys = FFXPauseKey::OwnedKeys(*PlayerController, Session);
    }

    if (bForwardInput && InputForwarder.IsConnected())
    {
        // Bot: While UE5 pauses, the photo mode's keys reach UE5's player too.
        const bool bFfxTakesInput = PlayerController && (!PlayerController->IsPaused() || Session.IsPausedByFfxAlone());
        InputForwarder.Update(PlayerController, PauseKeys, bFfxTakesInput);
    }
    if (PlayerController) Rumble.Play(*PlayerController);

    // Bot: Before the release, so FFX draws the released frame knowing which textures UE5 may still read: the frame
    // picked last, which the render thread may not have shown yet, and those it has.
    FFXMirrorReadTracker::FHeldFrames HeldFrames;
    HeldFrames.Add(SelectedFrameId);
    if (const UFFXEffectStreamSubsystem* Effects = World->GetSubsystem<UFFXEffectStreamSubsystem>())
    {
        Effects->AddHeldMirrorFrames(HeldFrames);
    }
    FrameClock.HoldMirrorFrames(HeldFrames);
    UFFXChannelSubsystem& Channels = *World->GetSubsystem<UFFXChannelSubsystem>();
    if (Channels.BeginFrame()) RaiseGameStateEvents(*World);
    if (FrameClock.TakeTickDue())
    {
        Channels.SendToFfx();
        FrameClock.Release();
    }

    // Bot: Waiting here, before anything ticks, means everything UE5 does this frame sees the FFX frame it shows.
    FFFXEarlyFrame Frame;
    if (FrameClock.AwaitReleasedFrame(EarlyFrames, Frame))
    {
        Channels.ReceiveFromFfx();
        if (!Frame.bSkipped) SelectReleasedFrame(Frame);
        Session.ShowUpdate(SelectedFrameId);
        RaiseGameStateEvents(*World);
    }

    ShowFrame(DeltaSeconds);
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

    bool TryReadCamera(const FFFXEarlyFrame& Frame, FFXStreamCamera& Camera)
    {
        if (!Frame.bHasCamera) return false;

        Camera.Read(Frame.CameraBlock);
        return Camera.HasInverseViewProjection();
    }
}

void UFFXBridgeComponent::SelectReleasedFrame(const FFFXEarlyFrame& Frame)
{
    FreshOnFrame = GFrameCounter;
    SelectedFrameId = Frame.FrameId;
    if (FFXStreamCamera Camera; TryReadCamera(Frame, Camera)) ShowCamera(Camera);
    MirrorFence.WaitOnGpu(Frame.FrameId, MirrorWaitCapSeconds);
}

void UFFXBridgeComponent::ShowCamera(const FFXStreamCamera& Camera)
{
    UFFXCameraSubsystem& FfxCamera = *GetWorld()->GetSubsystem<UFFXCameraSubsystem>();
    FfxCamera.Follow(Camera);
    if (bDriveCamera && TargetCamera) ApplyCameraSample(FfxCamera.GetPose());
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
