#include "FFXCharacterDriver.h"

UFFXCharacterDriver::UFFXCharacterDriver()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UFFXCharacterDriver::BeginPlay()
{
    Super::BeginPlay();
    bIsConnected = Reader.Open();
    if (bIsConnected)
    {
        UE_LOG(LogTemp, Log, TEXT("FFXCharacterDriver: Connected to shared memory"));
    }
}

void UFFXCharacterDriver::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (bIsConnected)
    {
        bool bNewData = Reader.Read(SharedData);
        if (bNewData)
        {
            DriveActorFromData();
        }
    }
}

void UFFXCharacterDriver::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Reader.Close();
    bIsConnected = false;
    Super::EndPlay(EndPlayReason);
}

bool UFFXCharacterDriver::GetLatestData(FFXSharedData& OutData)
{
    if (!bIsConnected)
        return false;
    OutData = SharedData;
    return true;
}

void UFFXCharacterDriver::DriveActorFromData()
{
    AActor* Owner = GetOwner();
    if (!Owner)
        return;

    if (bDriveLocation)
    {
        FVector UE5Pos = Converter.ConvertPosition(SharedData.CharacterPosition);
        Owner->SetActorLocation(UE5Pos);
    }

    if (bDriveRotation)
    {
        FRotator UE5Rot = Converter.ConvertRotation(SharedData.ViewMatrix);
        Owner->SetActorRotation(FQuat(UE5Rot));
    }
}
