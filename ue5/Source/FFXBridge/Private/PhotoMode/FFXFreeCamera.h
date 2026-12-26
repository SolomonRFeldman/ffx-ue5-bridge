#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FFXFreeCamera.generated.h"

class APlayerController;
class UEnhancedPlayerInput;
class UFFXBridgeCameraComponent;

// Bot: A camera the player flies while the game is paused, starting from the view on screen.
UCLASS(NotPlaceable, Transient)
class AFFXFreeCamera : public AActor
{
    GENERATED_BODY()

public:
    AFFXFreeCamera();

    void TakeOver(APlayerController& InPlayer);

    // Bot: Shows the player's view from before again, and is gone once that is drawn.
    void GiveBack();

    void SetFieldOfView(float Degrees);
    float GetFieldOfView() const;

    virtual void Reset() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    void Turn(const UEnhancedPlayerInput& Input, float Seconds);
    void Move(const UEnhancedPlayerInput& Input, float Seconds);
    void Zoom(const UEnhancedPlayerInput& Input, float Seconds);

    FTransform Start;
    float StartFieldOfView = 0.0f;
    FVector Velocity = FVector::ZeroVector;

    UPROPERTY()
    TObjectPtr<UFFXBridgeCameraComponent> Camera;

    TWeakObjectPtr<APlayerController> Player;
    TWeakObjectPtr<AActor> ViewTargetBefore;
    TOptional<uint64> GivenBackAtFrame;
};
