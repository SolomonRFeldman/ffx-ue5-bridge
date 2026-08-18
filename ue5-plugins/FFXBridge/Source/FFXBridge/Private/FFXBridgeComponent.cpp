#include "FFXBridgeComponent.h"

#include "FFXBridgeCameraComponent.h"
#include "UiCapture/FFXBridgeHud.h"
#include "SceneCapture/FFXSceneGeometryComponent.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

UFFXBridgeComponent::UFFXBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UFFXBridgeComponent::BeginPlay()
{
    Super::BeginPlay();

    InputForwarder.Open();
    ScreenFilters.Open();

    EnsureCamera();
    ActivateCamera();
    SpawnHUD();
}

void UFFXBridgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (bDriveCamera)
    {
        EnsureCamera();
        if (TargetCamera)
        {
            DriveCamera();
        }
    }

    if (bForwardInput && InputForwarder.IsConnected())
    {
        InputForwarder.Update(GetPlayerController());
    }

    ScreenFilters.Poll(PolledFilters);
    for (const FFXScreenFilter& Filter : PolledFilters)
    {
        ScreenFade.Handle(Filter);
    }

    ScreenFade.Tick(DeltaTime);

    if (APlayerController* PC = GetPlayerController())
    {
        if (AFFXBridgeHud* Hud = PC->GetHUD<AFFXBridgeHud>())
        {
            Hud->SetFadeCover(ScreenFade.Cover());
        }
    }
}

void UFFXBridgeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    InputForwarder.Close();
    ScreenFilters.Close();
    Super::EndPlay(EndPlayReason);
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

void UFFXBridgeComponent::DriveCamera()
{
    if (!bSearchedForStreamSource)
    {
        bSearchedForStreamSource = true;
        for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        {
            if (UFFXSceneGeometryComponent* Found = It->FindComponentByClass<UFFXSceneGeometryComponent>())
            {
                StreamCameraSource = Found;

                PrimaryComponentTick.AddPrerequisite(Found, Found->PrimaryComponentTick);
                break;
            }
        }
    }

    if (UFFXSceneGeometryComponent* Source = StreamCameraSource.Get())
    {
        const FFXStreamCamera& Camera = Source->GetStreamCamera();
        if (Camera.GetRevision() > StreamCameraRevision)
        {
            StreamCameraRevision = Camera.GetRevision();
            ApplyCameraSample(ConvertCameraSample(
                Camera.GetViewForward(), Camera.GetViewUp(), Camera.GetEyePosition(),
                Camera.GetProjectionM00(), Camera.GetProjectionOffset()));
        }
    }
}

UFFXBridgeComponent::FCameraSample UFFXBridgeComponent::ConvertCameraSample(
    const FVector& ViewForward, const FVector& ViewUp, const FVector& EyePosition,
    double ProjectionM00, const FVector2D& ProjectionOffset) const
{
    constexpr float DirectionSign = FFXWorldTransform::DirectionSign;

    const FQuat World = FFXWorldTransform::Rotation();
    const FVector FwdUe = World.RotateVector(ViewForward * DirectionSign);
    const FVector UpUe  = World.RotateVector(ViewUp * DirectionSign);

    FCameraSample Sample;
    Sample.Position = World.RotateVector(EyePosition * FFXWorldTransform::PositionScale);
    Sample.Rotation = FRotationMatrix::MakeFromXZ(FwdUe, UpUe).ToQuat();

    Sample.FieldOfView = ProjectionM00 > KINDA_SMALL_NUMBER
        ? static_cast<float>(2.0 * FMath::RadiansToDegrees(FMath::Atan(1.0 / ProjectionM00)))
        : 0.0f;

    Sample.ProjectionOffset = ProjectionOffset;

    return Sample;
}

void UFFXBridgeComponent::ApplyCameraSample(const FCameraSample& Sample)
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
