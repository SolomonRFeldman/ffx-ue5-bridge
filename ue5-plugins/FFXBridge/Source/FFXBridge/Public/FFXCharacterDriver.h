#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FFXCoordinateConverter.h"
#include "FFXSharedData.h"
#include "FFXCharacterDriver.generated.h"

UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXCharacterDriver : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXCharacterDriver();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(BlueprintReadOnly, Category = "FFX Character")
    FFXSharedData SharedData;

    UPROPERTY(BlueprintReadOnly, Category = "FFX Character")
    bool bIsConnected = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Character")
    bool bDriveLocation = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Character")
    bool bDriveRotation = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Character|Conversion")
    FFXCoordinateConverter Converter;

    UFUNCTION(BlueprintCallable, Category = "FFX Character")
    bool GetLatestData(FFXSharedData& OutData);

private:
    FFXSharedMemoryReader Reader;

    void DriveActorFromData();
};
