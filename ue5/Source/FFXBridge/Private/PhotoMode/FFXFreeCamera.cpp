#include "PhotoMode/FFXFreeCamera.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "CommonInputSubsystem.h"
#include "EnhancedPlayerInput.h"
#include "FFXBridgeCameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Misc/App.h"
#include "PhotoMode/FFXPhotoModeInputSettings.h"

namespace
{
    constexpr double FlySpeed = 1200.0;
    constexpr double SlowFlySpeed = 50.0;
    constexpr float FlyAcceleration = 10.0f;
    constexpr double TurnDegreesPerMouseUnit = 2.0;
    constexpr double StickTurnDegreesPerSecond = 120.0;
    constexpr double SlowTurnShare = 0.06;
    constexpr double SteepestPitch = 89.0;
    constexpr float NarrowestFieldOfView = 5.0f;
    constexpr float WidestFieldOfView = 150.0f;
    constexpr float ZoomDegreesPerSecond = 40.0f;
    constexpr float SlowZoomDegreesPerSecond = 8.0f;
}

AFFXFreeCamera::AFFXFreeCamera()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    Camera = CreateDefaultSubobject<UFFXBridgeCameraComponent>(TEXT("Camera"));
    SetRootComponent(Camera);
}

void AFFXFreeCamera::TakeOver(APlayerController& InPlayer)
{
    Player = &InPlayer;
    ViewTargetBefore = InPlayer.GetViewTarget();
    // Bot: So it reads this frame's input.
    AddTickPrerequisiteActor(&InPlayer);

    const FMinimalViewInfo& View = InPlayer.PlayerCameraManager->GetCameraCacheView();
    Start = FTransform(View.Rotation, View.Location);
    SetActorTransform(Start);
    StartFieldOfView = View.FOV;
    Camera->SetFieldOfView(StartFieldOfView);
    Camera->SetProjectionOffset(View.OffCenterProjectionOffset);
    Camera->PostProcessSettings = View.PostProcessSettings;
    Camera->PostProcessBlendWeight = View.PostProcessBlendWeight;

    // Bot: So the renderer keeps its history up to date; a stale one smears the picture.
    GetWorld()->bIsCameraMoveableWhenPaused = true;
    InPlayer.SetViewTarget(this);
}

void AFFXFreeCamera::GiveBack()
{
    if (APlayerController* Flying = Player.Get())
    {
        Flying->SetViewTarget(ViewTargetBefore.Get());
        Flying->PlayerCameraManager->UpdateCamera(0.0f);
    }
    GivenBackAtFrame = GFrameCounter;
}

void AFFXFreeCamera::SetFieldOfView(float Degrees)
{
    Camera->SetFieldOfView(FMath::Clamp(Degrees, NarrowestFieldOfView, WidestFieldOfView));
}

float AFFXFreeCamera::GetFieldOfView() const
{
    return Camera->FieldOfView;
}

void AFFXFreeCamera::Reset()
{
    Velocity = FVector::ZeroVector;
    SetActorTransform(Start);
    Camera->SetFieldOfView(StartFieldOfView);
}

void AFFXFreeCamera::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GivenBackAtFrame)
    {
        // Bot: Only once the player's view was drawn, so the renderer's history is of that view and not of the flight.
        if (GFrameCounter < *GivenBackAtFrame + 2) return;
        GetWorld()->bIsCameraMoveableWhenPaused = false;
        Destroy();
        return;
    }
    const UEnhancedPlayerInput* Input = Player.IsValid() ? Cast<UEnhancedPlayerInput>(Player->PlayerInput) : nullptr;
    if (!Input) return;

    const float Seconds = FApp::GetDeltaTime();
    Turn(*Input, Seconds);
    Move(*Input, Seconds);
    Zoom(*Input, Seconds);
    // Bot: UE5 doesn't while paused.
    Player->PlayerCameraManager->UpdateCamera(Seconds);
}

void AFFXFreeCamera::Turn(const UEnhancedPlayerInput& Input, float Seconds)
{
    const UFFXPhotoModeInputSettings& Actions = *GetDefault<UFFXPhotoModeInputSettings>();
    // Bot: CommonUI moves the cursor out of sight as a controller comes into use, which is no look.
    const UCommonInputSubsystem* InputMethod = UCommonInputSubsystem::Get(Player->GetLocalPlayer());
    const bool bGamepad = InputMethod && InputMethod->GetCurrentInputType() == ECommonInputType::Gamepad;
    FVector2D Degrees = bGamepad ? Input.GetActionValue(Actions.TurnAction.Get()).Get<FVector2D>() * StickTurnDegreesPerSecond * Seconds
                                 : Input.GetActionValue(Actions.LookAction.Get()).Get<FVector2D>() * TurnDegreesPerMouseUnit;
    if (Degrees.IsZero()) return;
    if (Input.GetActionValue(Actions.SlowAction.Get()).Get<bool>()) Degrees *= SlowTurnShare;

    FRotator Rotation = GetActorRotation();
    Rotation.Yaw += Degrees.X;
    Rotation.Pitch = FMath::Clamp(Rotation.Pitch + Degrees.Y, -SteepestPitch, SteepestPitch);
    SetActorRotation(Rotation);
}

void AFFXFreeCamera::Move(const UEnhancedPlayerInput& Input, float Seconds)
{
    const UFFXPhotoModeInputSettings& Actions = *GetDefault<UFFXPhotoModeInputSettings>();
    const FVector2D Across = Input.GetActionValue(Actions.MoveAction.Get()).Get<FVector2D>();
    const float Up = Input.GetActionValue(Actions.RiseAction.Get()).Get<float>();
    const bool bSlow = Input.GetActionValue(Actions.SlowAction.Get()).Get<bool>();

    const FVector Direction = (GetActorForwardVector() * Across.Y + GetActorRightVector() * Across.X + FVector::UpVector * Up).GetClampedToMaxSize(1.0);
    Velocity = FMath::VInterpTo(Velocity, Direction * (bSlow ? SlowFlySpeed : FlySpeed), Seconds, FlyAcceleration);
    AddActorWorldOffset(Velocity * Seconds);
}

void AFFXFreeCamera::Zoom(const UEnhancedPlayerInput& Input, float Seconds)
{
    const UFFXPhotoModeInputSettings& Actions = *GetDefault<UFFXPhotoModeInputSettings>();
    const float Wider = Input.GetActionValue(Actions.FieldOfViewAction.Get()).Get<float>();
    if (Wider == 0.0f) return;

    const bool bSlow = Input.GetActionValue(Actions.SlowAction.Get()).Get<bool>();
    const float Change = Wider * (bSlow ? SlowZoomDegreesPerSecond : ZoomDegreesPerSecond) * Seconds;
    SetFieldOfView(GetFieldOfView() + Change);
}
