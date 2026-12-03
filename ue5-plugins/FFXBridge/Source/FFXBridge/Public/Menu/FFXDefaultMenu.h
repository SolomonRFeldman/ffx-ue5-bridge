#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXMenu.h"
#include "Settings/FFXSettingDefinition.h"
#include "FFXDefaultMenu.generated.h"

class IInputProcessor;
class UButton;
class UFFXSettingRow;
class UFFXSettingsSubsystem;
class UScrollBox;

// Bot: The framework's plain menu, shown when no mod claims the slot: every owner's settings from the registry in generic rows, Core first. No FFX art.
// Every change waits in the menu until Apply (Triangle); Cross steps a choice forward, or on a key binding takes the next
// keyboard key pressed (Start or any gamepad button cancels); Start and Circle resume, leaving any not applied.
UCLASS()
class FFXBRIDGE_API UFFXDefaultMenu : public UFFXMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnActivated() override;
    virtual UWidget* NativeGetDesiredFocusTarget() const override;
    virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnDeactivated() override;
    virtual void NativeDestruct() override;

private:
    void BuildRows();
    void AddOwner(FName Owner);
    void AddHeading(const FText& Heading, int32 Size);
    void AddRow(const FFFXSettingDefinition& Definition);
    void RefreshRows();

    FFFXSettingValue ShownValue(FName Key) const;
    FText ShownText(const FFFXSettingDefinition& Definition) const;
    bool IsShownAvailable(const FFFXSettingDefinition& Definition) const;
    void Step(const FFFXSettingDefinition& Definition, int32 Direction);
    void SetPending(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Next);
    bool IsPauseKey(const FKey& Key) const;
    void HandleSelectAction();
    void StartListening(FName Key);
    void HandleCapturedKey(const FKey& Pressed);
    void StopListening();

    UFUNCTION()
    void ApplyPending();

    UPROPERTY()
    TObjectPtr<UScrollBox> List;

    UPROPERTY()
    TObjectPtr<UButton> ApplyButton;

    // Bot: Parallel to RowDefinitions.
    UPROPERTY()
    TArray<TObjectPtr<UFFXSettingRow>> RowWidgets;

    TArray<FFFXSettingDefinition> RowDefinitions;
    TMap<FName, FFFXSettingValue> Pending;
    // Bot: The key binding waiting for its next key, or None.
    FName ListeningKey;
    TSharedPtr<IInputProcessor> KeyCapture;
    TWeakObjectPtr<UFFXSettingsSubsystem> Registry;
};
