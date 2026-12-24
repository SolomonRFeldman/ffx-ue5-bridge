#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "FFXMenuKeys.generated.h"

class UInputMappingContext;

// Bot: Puts Click, Back and the tabs on the keys and buttons FFX's own bindings hold, so a rebind moves both: Click on FFX's
// Confirm, Back on Cancel, the tabs on Change character.
UCLASS()
class FFXBRIDGE_API UFFXMenuKeys : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    // Bot: So CommonUI finds the keys for this player, whose player controller may be new.
    void Activate();

    // Bot: Off while the settings menu is open: there Cancel's default key, X, reverts, so on the keyboard Escape alone
    // goes back.
    void SetCancelKeysGoBack(bool bGoBack);

private:
    UFUNCTION()
    void HandleSettingChanged(FName Key);

    void MapKeys();

    bool bCancelKeysGoBack = true;

    UPROPERTY()
    TObjectPtr<UInputMappingContext> Context;
};
