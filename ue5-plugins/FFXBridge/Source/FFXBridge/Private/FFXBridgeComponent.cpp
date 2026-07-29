#include "FFXBridgeComponent.h"
#include "FFXBridgeHud.h"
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

    InputForwarder.Open();

    EnsureCamera();
    ActivateCamera();
    SpawnHUD();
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

    if (bForwardInput && InputForwarder.IsConnected())
    {
        InputForwarder.Update(FindPlayerController());
    }
}

void UFFXBridgeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Reader.Close();
    bIsConnected = false;
    InputForwarder.Close();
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

APlayerController* UFFXBridgeComponent::FindPlayerController() const
{
    AActor* Owner = GetOwner();
    if (Owner)
    {
        if (APawn* Pawn = Cast<APawn>(Owner))
        {
            if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
                return PC;
        }
    }

    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (APlayerController* PC = It->Get())
            return PC;
    }

    return nullptr;
}

void UFFXBridgeComponent::ActivateCamera()
{
    if (!TargetCamera)
        return;

    AActor* Owner = GetOwner();
    if (!Owner)
        return;

    APlayerController* PC = FindPlayerController();
    if (PC)
    {
        PC->SetViewTarget(Owner);
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: Set bridge camera as view target"));
    }
}

void UFFXBridgeComponent::DriveCameraFromData()
{
    FVector UE5Pos = Converter.ConvertPosition(SharedData.WorldPosition);
    FRotator UE5Rot = Converter.ConvertRotation(SharedData.ViewMatrix);

    TargetCamera->SetWorldLocation(UE5Pos);
    TargetCamera->SetWorldRotation(FQuat(UE5Rot));
}

void UFFXBridgeComponent::SpawnHUD()
{
    APlayerController* PC = FindPlayerController();
    if (PC)
    {
        AFFXBridgeHud* Hud = PC->GetHUD<AFFXBridgeHud>();
        if (!Hud)
        {
            Hud = PC->GetWorld()->SpawnActor<AFFXBridgeHud>();
            if (Hud)
            {
                Hud->SetReader(&Reader);
                PC->MyHUD = Hud;
                UE_LOG(LogTemp, Log, TEXT("FFXBridge: HUD spawned"));
            }
        }
        else
        {
            Hud->SetReader(&Reader);
        }
    }
}
