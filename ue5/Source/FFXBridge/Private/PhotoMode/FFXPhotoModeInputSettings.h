#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "FFXPhotoModeInputSettings.generated.h"

class UInputAction;
class UInputMappingContext;

// Bot: The photo mode's Enhanced Input actions and the framework's keys for them, under Project Settings > FFX Photo
// Mode Input.
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "FFX Photo Mode Input"))
class UFFXPhotoModeInputSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    const UInputAction* Load(const TSoftObjectPtr<UInputAction>& Action) const;

    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputMappingContext> MappingContext;

    // Bot: X to the right, Y forward.
    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> MoveAction;

    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> RiseAction;

    // Bot: The mouse, by how far it moved.
    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> LookAction;

    // Bot: The stick, by how far it is held.
    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> TurnAction;

    // Bot: Wider is positive.
    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> FieldOfViewAction;

    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> SlowAction;

    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> ResetAction;

    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> ScreenshotAction;

    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> HidePromptsAction;

    UPROPERTY(config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> LeaveAction;
};
