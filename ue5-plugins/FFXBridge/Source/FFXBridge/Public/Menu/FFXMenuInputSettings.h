#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "FFXMenuInputSettings.generated.h"

class UInputAction;
class UInputMappingContext;
class ULocalPlayer;

// Bot: The menus' Enhanced Input actions, under Project Settings > FFX Menu Input. CommonUI matches their keys against the
// mapping context itself, so a held key never presses twice. Cross and Circle are CommonUI's own click and back actions,
// set in its input data. The context must map Pause to Gamepad_Special_Right and Z, the keys FFXInputForwarder withholds
// from FFX as Start. Blueprint API: append only, never rename.
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "FFX Menu Input"))
class FFXBRIDGE_API UFFXMenuInputSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    // Bot: So CommonUI finds the actions' keys for this player.
    static void AddMappingContext(const ULocalPlayer* LocalPlayer);

    static const UInputAction* Pause();
    static const UInputAction* Apply();

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputMappingContext> MappingContext;

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> PauseAction;

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> ApplyAction;
};
