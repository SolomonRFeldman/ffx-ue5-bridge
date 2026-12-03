#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Settings/FFXSettingDefinition.h"
#include "FFXDefaultMenu.generated.h"

class UButton;
class UFFXSettingRow;
class UFFXSettingsSubsystem;
class UScrollBox;

// Bot: The framework's plain menu: every owner's settings from the registry in generic rows, Core first. No FFX art.
// Every change waits in the menu until Apply (Triangle); Cross steps a choice forward; Start resumes, leaving any not applied.
UCLASS()
class FFXBRIDGE_API UFFXDefaultMenu : public UCommonActivatableWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnActivated() override;
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
    virtual UWidget* NativeGetDesiredFocusTarget() const override;
    virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;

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
    void HandlePauseAction();
    void HandleSelectAction();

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
    TWeakObjectPtr<UFFXSettingsSubsystem> Registry;
};
