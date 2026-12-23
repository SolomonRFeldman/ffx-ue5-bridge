#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "FFXMenuKeys.generated.h"

class UInputMappingContext;

// Bot: Puts the menus' actions but Pause on the keys and buttons FFX's own bindings hold, so a rebind moves both: Click on
// FFX's Confirm, Back on Cancel, Apply on Open menu, the tabs on Change character.
UCLASS()
class FFXBRIDGE_API UFFXMenuKeys : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    // Bot: So CommonUI finds the keys for this player, whose player controller may be new.
    void Activate();

private:
    UFUNCTION()
    void HandleSettingChanged(FName Key);

    void MapKeys();

    UPROPERTY()
    TObjectPtr<UInputMappingContext> Context;
};
