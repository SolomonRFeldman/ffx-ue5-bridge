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

void UFFXBridgeComponent::DriveCameraFromData()
{
    FVector UE5Pos = Converter.ConvertPosition(SharedData.WorldPosition);
    FRotator UE5Rot = Converter.ConvertRotation(SharedData.ViewMatrix);

    TargetCamera->SetWorldLocation(UE5Pos);
    TargetCamera->SetWorldRotation(FQuat(UE5Rot));

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: pos=(%.3f, %.3f, %.3f) rot=(%.3f, %.3f, %.3f)"),
        UE5Pos.X, UE5Pos.Y, UE5Pos.Z,
        UE5Rot.Pitch, UE5Rot.Yaw, UE5Rot.Roll);
}
