#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "FFXMenuInputSettings.generated.h"

class UInputAction;
class UInputMappingContext;
class ULocalPlayer;

// Bot: The menus' Enhanced Input actions, under Project Settings > FFX Menu Input. CommonUI matches their keys against the
// player's mapping contexts itself, so a held key never presses twice: the one here holds the fixed keys
// of Pause, Apply, Revert and Reset, UFFXMenuKeys the rest, which follow FFX's bindings. Click and Back are CommonUI's own
// actions, set in its input data. While a game is in play FFX doesn't get the keys Pause is mapped to (FFXPauseKey).
// Blueprint API: append only, never rename.
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "FFX Menu Input"))
class FFXBRIDGE_API UFFXMenuInputSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    // Bot: So CommonUI finds the actions' keys for this player.
    static void AddMappingContext(const ULocalPlayer* LocalPlayer);

    static const UInputAction* Pause();
    static const UInputAction* Apply();
    static const UInputAction* Revert();
    static const UInputAction* Reset();
    static const UInputAction* NextTab();
    static const UInputAction* PreviousTab();

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputMappingContext> MappingContext;

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> PauseAction;

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> ApplyAction;

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> NextTabAction;

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> PreviousTabAction;

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> RevertAction;

    UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category = "Input")
    TSoftObjectPtr<UInputAction> ResetAction;
};
