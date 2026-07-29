#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "FFXCoordinateConverter.h"
#include "FFXInputForwarder.h"
#include "FFXSharedData.h"
#include "FFXBridgeComponent.generated.h"

UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXBridgeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXBridgeComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(BlueprintReadOnly, Category = "FFX Bridge")
    FFXSharedData SharedData;

    UPROPERTY(BlueprintReadOnly, Category = "FFX Bridge")
    bool bIsConnected = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge")
    bool bDriveCamera = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge")
    bool bAutoCreateCamera = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Conversion")
    FFXCoordinateConverter Converter;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Bridge|Input")
    bool bForwardInput = true;

    UFUNCTION(BlueprintPure, Category = "FFX Bridge|Input")
    bool IsInputConnected() const { return InputForwarder.IsConnected(); }

    UFUNCTION(BlueprintCallable, Category = "FFX Bridge")
    bool GetLatestData(FFXSharedData& OutData);

private:
    FFXSharedMemoryReader Reader;
    FFXInputForwarder InputForwarder;

    UPROPERTY()
    TObjectPtr<UCameraComponent> TargetCamera;

    void EnsureCamera();
    void ActivateCamera();
    void DriveCameraFromData();
    void SpawnHUD();
    APlayerController* FindPlayerController() const;
};
