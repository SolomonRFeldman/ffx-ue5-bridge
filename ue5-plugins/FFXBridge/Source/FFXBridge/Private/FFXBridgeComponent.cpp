#include "FFXBridgeComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

UFFXBridgeComponent::UFFXBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UFFXBridgeComponent::BeginPlay()
{
    Super::BeginPlay();
    bIsConnected = Reader.Open();
    if (bIsConnected)
    {
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: Component connected to shared memory"));
    }

    EnsureCamera();
    ActivateCamera();
}

void UFFXBridgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (bIsConnected)
    {
        bool bNewData = Reader.Read(SharedData);
        if (bNewData && bDriveCamera)
        {
            EnsureCamera();
            if (TargetCamera)
            {
                DriveCameraFromData();
            }
        }
    }
}

void UFFXBridgeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Reader.Close();
    bIsConnected = false;
    Super::EndPlay(EndPlayReason);
}

bool UFFXBridgeComponent::GetLatestData(FFXSharedData& OutData)
{
    if (!bIsConnected)
        return false;
    OutData = SharedData;
    return true;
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
        TargetCamera = NewObject<UCameraComponent>(Owner, TEXT("FFXBridgeCamera"));
        TargetCamera->SetupAttachment(Owner->GetRootComponent());
        TargetCamera->RegisterComponent();
        TargetCamera->SetActive(true);
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: Auto-created camera component"));
    }
}

void UFFXBridgeComponent::ActivateCamera()
{
    if (!TargetCamera)
        return;

    AActor* Owner = GetOwner();
    if (!Owner)
        return;

    APawn* Pawn = Cast<APawn>(Owner);
    if (Pawn)
    {
        APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
        if (PC)
        {
            PC->SetViewTarget(Owner);
            UE_LOG(LogTemp, Log, TEXT("FFXBridge: Set bridge camera as view target"));
        }
    }

    if (!Pawn)
    {
        APlayerController* PC = nullptr;
        for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            PC = It->Get();
            if (PC)
                break;
        }
        if (PC)
        {
            PC->SetViewTarget(Owner);
            UE_LOG(LogTemp, Log, TEXT("FFXBridge: Set bridge camera as view target (non-pawn)"));
        }
    }
}

float UFFXBridgeComponent::GetAxis(const FVector& V, EFFXAxis Axis)
{
    switch (Axis)
    {
        case EFFXAxis::X:    return V.X;
        case EFFXAxis::Y:    return V.Y;
        case EFFXAxis::Z:    return V.Z;
        case EFFXAxis::NegX: return -V.X;
        case EFFXAxis::NegY: return -V.Y;
        case EFFXAxis::NegZ: return -V.Z;
        default: return 0.f;
    }
}

FVector UFFXBridgeComponent::ConvertPos(const FVector& FfxPos) const
{
    return FVector(
        GetAxis(FfxPos, XAxisSource),
        GetAxis(FfxPos, YAxisSource),
        GetAxis(FfxPos, ZAxisSource)
    ) * PositionScale;
}

FVector UFFXBridgeComponent::ConvertDir(const FVector& FfxDir) const
{
    return FVector(
        GetAxis(FfxDir, XDirSource),
        GetAxis(FfxDir, YDirSource),
        GetAxis(FfxDir, ZDirSource)
    );
}

void UFFXBridgeComponent::DriveCameraFromData()
{
    FVector UE5Pos = ConvertPos(SharedData.WorldPosition);

    const FMatrix& V = SharedData.ViewMatrix;

    FVector FfxRight(V.M[0][0], V.M[0][1], V.M[0][2]);
    FVector FfxUp(V.M[1][0], V.M[1][1], V.M[1][2]);
    FVector FfxFwd(-V.M[2][0], -V.M[2][1], -V.M[2][2]);

    FVector UE5Right = ConvertDir(FfxRight);
    FVector UE5Up = ConvertDir(FfxUp);
    FVector UE5Fwd = ConvertDir(FfxFwd);

    FMatrix CamWorld = FMatrix::Identity;
    CamWorld.SetAxis(0, -UE5Fwd);
    CamWorld.SetAxis(1, UE5Right);
    CamWorld.SetAxis(2, UE5Up);
    CamWorld.SetOrigin(UE5Pos);

    FTransform CamTransform(CamWorld);
    TargetCamera->SetWorldTransform(CamTransform, false, nullptr, ETeleportType::TeleportPhysics);

    FRotator Rot = CamTransform.GetRotation().Rotator();
    if (bInvertPitch) Rot.Pitch = -Rot.Pitch;
    if (bInvertYaw) Rot.Yaw = -Rot.Yaw;
    TargetCamera->SetWorldRotation(FQuat(Rot));

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: pos=(%.3f, %.3f, %.3f) rot=(%.3f, %.3f, %.3f)"),
        UE5Pos.X, UE5Pos.Y, UE5Pos.Z,
        Rot.Pitch, Rot.Yaw, Rot.Roll);
}
