#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "FFXMenuKeys.generated.h"

class UInputAction;
class UInputMappingContext;
class UUserWidget;

// Bot: Puts Click, Back and the tabs on the keys and buttons FFX's own bindings hold, so a rebind moves both: Click on FFX's
// Confirm, Back on Cancel, the tabs on Change character.
UCLASS()
class FFXBRIDGE_API UFFXMenuKeys : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    // Bot: To ask for while a widget is made: as the game shuts down, a widget loses its player before it is gone.
    static UFFXMenuKeys& Of(const UUserWidget& Widget);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // Bot: So CommonUI finds the keys for this player, whose player controller may be new.
    void Activate();

    // Bot: Off while the settings menu is open: there Cancel's default key, X, reverts, so on the keyboard Escape alone
    // goes back.
    void SetCancelKeysGoBack(bool bGoBack);

    // Bot: The first key, or controller button, that does the action now; none when it has none, or when Confirm, Back or a
    // tab, which come first, took it.
    FKey KeyOf(const UInputAction* Action, bool bGamepad) const;

    bool IsGamepadInUse() const;

    // Bot: A rebind, or a switch between controller and keyboard or mouse: what KeyOf and IsGamepadInUse say may differ.
    FSimpleMulticastDelegate OnChanged;

private:
    UFUNCTION()
    void HandleSettingChanged(FName Key);

    void MapKeys();

    bool bCancelKeysGoBack = true;

    UPROPERTY()
    TObjectPtr<UInputMappingContext> Context;
};
