#include "FFXBridgeComponent.h"

#include "FFXBridgeCameraComponent.h"
#include "Display/FFXScreenAspect.h"
#include "Effects/FFXEffectStreamSubsystem.h"
#include "Pause/FFXPauseSubsystem.h"
#include "SceneCapture/FFXCameraPose.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Kismet/GameplayStatics.h"

UFFXBridgeComponent::UFFXBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void UFFXBridgeComponent::BeginPlay()
{
    Super::BeginPlay();

    InputForwarder.Open();
    FrameClock.Open();
    WorldTickStartHandle = FWorldDelegates::OnWorldTickStart.AddUObject(this, &UFFXBridgeComponent::OnWorldTickStart);

    EnsureCamera();
    ActivateCamera();
}

void UFFXBridgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (bDriveCamera) EnsureCamera();

    FitFfxScreenToViewport();
}

namespace
{
    // Bot: UE truncates Origin and Size times the viewport's size to whole pixels; aiming half a pixel in keeps float
    // error from losing one.
    void PlaceView(ULocalPlayer& Player, const FIntRect& Screen, FIntPoint Viewport)
    {
        const FVector2D ViewportSize(Viewport);
        Player.Origin = (FVector2D(Screen.Min) + 0.5) / ViewportSize;
        Player.Size = (FVector2D(Screen.Size()) + 0.5) / ViewportSize;
    }
}

void UFFXBridgeComponent::FitFfxScreenToViewport()
{
    const UGameViewportClient* GameViewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (!GameViewport || !GameViewport->Viewport) return;

    const FIntPoint Viewport = GameViewport->Viewport->GetSizeXY();
    const FIntRect Screen = FFXScreenAspect::FitInside(Viewport);
    if (Screen.IsEmpty()) return;

    if (ULocalPlayer* Player = GetWorld()->GetFirstLocalPlayerFromController()) PlaceView(*Player, Screen, Viewport);

    if (const UFFXEffectStreamSubsystem* Effects = GetWorld()->GetSubsystem<UFFXEffectStreamSubsystem>())
        WindowSizeFollower.Follow(Effects->GetShownSession(), Screen.Size());
}

void UFFXBridgeComponent::ShowFrame(float DeltaSeconds)
{
    UFFXEffectStreamSubsystem* Effects = GetWorld()->GetSubsystem<UFFXEffectStreamSubsystem>();
    if (!Effects) return;

    Effects->ShowFrame(SelectedFrameId, DeltaSeconds);
}

void UFFXBridgeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    FWorldDelegates::OnWorldTickStart.Remove(WorldTickStartHandle);
    FrameClock.Close();
    InputForwarder.Close();
    Super::EndPlay(EndPlayReason);
}

void UFFXBridgeComponent::OnWorldTickStart(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld()) return;

    APlayerController* PlayerController = GetPlayerController();
    UFFXPauseSubsystem* Pause = World->GetSubsystem<UFFXPauseSubsystem>();
    TArray<FKey> PauseKeys;
    if (PlayerController && Pause)
    {
        PauseKey.Follow(*PlayerController, *Pause);
        PauseKeys = FFXPauseKey::OwnedKeys(*PlayerController, *Pause);
    }

    if (bForwardInput && InputForwarder.IsConnected())
    {
        InputForwarder.Update(PlayerController, PauseKeys);
    }

    // Bot: Before the release, so FFX draws the released frame knowing which textures UE5 may still read: the frame
    // picked last, which the render thread may not have shown yet, and those it has.
    FFXMirrorReadTracker::FHeldFrames HeldFrames;
    HeldFrames.Add(SelectedFrameId);
    if (const UFFXEffectStreamSubsystem* Effects = World->GetSubsystem<UFFXEffectStreamSubsystem>())
    {
        Effects->AddHeldMirrorFrames(HeldFrames);
    }
    FrameClock.HoldMirrorFrames(HeldFrames);
    if (FrameClock.TakeTickDue()) FrameClock.Release();

    // Bot: Waiting here, before anything ticks, means everything UE5 does this frame sees the FFX frame it shows.
    FFFXEarlyFrame Frame;
    if (FrameClock.AwaitReleasedFrame(EarlyFrames, Frame)) SelectReleasedFrame(Frame);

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
