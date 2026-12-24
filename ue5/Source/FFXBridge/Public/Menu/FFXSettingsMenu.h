#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "Menu/FFXMenu.h"
#include "Settings/FFXSettingDefinition.h"
#include "FFXSettingsMenu.generated.h"

class IInputProcessor;
class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;
class UHorizontalBox;
class UInputAction;
class UFFXSettingRow;
class UFFXSettingsSubsystem;
class UScrollBox;
struct FFXConfirmation;

// Bot: The tab the menu shows: one of Core's pages, or every mod's settings under their owners' names.
struct FFXMenuTab
{
    FText Title;
    FName CorePage;
    bool bMods = false;
};

// Bot: A tab's button, for the mouse only; L1 and R1 change tabs.
UCLASS()
class UFFXMenuTabButton : public UButton
{
    GENERATED_BODY()

public:
    UFFXMenuTabButton();

    int32 Index = INDEX_NONE;
    TDelegate<void(int32)> OnPicked;

private:
    UFUNCTION()
    void Pick();
};

// Bot: The settings screen the plain pause menu opens: the registry's settings in generic rows, a tab for each of Core's
// pages, then one for the mods; a key binding with a second key shows it in a second column. No FFX art.
// Left and Right change a value. Every change waits in the menu, on any tab, until F or Cross applies them all; X or
// Square drops the shown tab's, and R or Triangle sets that tab to its defaults, to be applied like any change. Each asks
// first. Cross (or a double click) on a key binding instead takes the next key pressed that it can take (any other, or a
// pause key that isn't its default, cancels). Escape, Start and Circle go back, asking about changes not applied.
UCLASS()
class FFXBRIDGE_API UFFXSettingsMenu : public UFFXMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnActivated() override;
    virtual UWidget* NativeGetDesiredFocusTarget() const override;
    virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnDeactivated() override;
    virtual bool NativeOnHandleBackAction() override;
    virtual void HandlePauseAction() override { GoBack(); }
    virtual void NativeDestruct() override;

private:
    void BuildTabs();
    void ShowTab(int32 Index);
    void StepTab(int32 Direction);
    void BuildRows();
    void AddOwner(FName Owner);
    void AddHeading(const FText& Heading, int32 Size);
    void AddRows(TConstArrayView<FFFXSettingDefinition> Settings);
    void AddColumnHeadings();
    void AddRow(const FFFXSettingDefinition& Definition, const FFFXSettingDefinition* Second);
    void RefreshRows();
    void StopFollowingController();

    const FFFXSettingDefinition* DefinitionOf(FName Key) const;
    FFFXSettingValue ShownValue(FName Key) const;
    FText ShownText(const FFFXSettingDefinition& Definition) const;
    bool IsShownAvailable(const FFFXSettingDefinition& Definition) const;
    void Step(const FFFXSettingDefinition& Definition, int32 Direction);
    void SetPending(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Next);
    void Hold(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Next);
    void DropUnavailable();
    TArray<FFFXSettingDefinition> ShownTabDefinitions() const;
    int32 FocusedRowIndex() const;
    bool IsPauseKey(const FKey& Key) const;
    void HandleSelectAction();
    void ActivateRow(int32 Row, int32 Column);
    void StartListening(FName Key);
    void HandleCapturedKey(const FKey& Pressed);
    void StopListening();

    void SetCancelKeysGoBack(bool bGoBack) const;

    // Bot: For the fixed keys: CommonUI gives a key also mapped to Confirm, Back or a tab to that instead.
    void BindBelowPlayersKeys(const UInputAction* Action, void (UFFXSettingsMenu::*Handler)());

    bool IsAsking() const;
    void Ask(FFXConfirmation Confirmation);
    void HandleQuestionChanged(UCommonActivatableWidget* Question);
    void AskToRevert();
    void AskToReset();
    void GoBack();
    void RevertShownTab();
    void ResetShownTab();
    bool ApplyPending();

    UFUNCTION()
    void AskToApply();

    // Bot: Holds the question being asked, over the rows.
    UPROPERTY()
    TObjectPtr<UCommonActivatableWidgetStack> Questions;

    UPROPERTY()
    TObjectPtr<UHorizontalBox> TabBar;

    UPROPERTY()
    TObjectPtr<UScrollBox> List;

    UPROPERTY()
    TObjectPtr<UButton> ApplyButton;

    // Bot: Parallel to RowDefinitions and RowSeconds.
    UPROPERTY()
    TArray<TObjectPtr<UFFXSettingRow>> RowWidgets;

    TArray<FFFXSettingDefinition> RowDefinitions;
    // Bot: A row's second key, shown in its second column.
    TArray<TOptional<FFFXSettingDefinition>> RowSeconds;
    // Bot: Every tab's, so a change on one tab can drop pending changes on another.
    TArray<FFFXSettingDefinition> AllDefinitions;
    TArray<FFXMenuTab> Tabs;
    int32 ActiveTab = 0;
    // Bot: The row to focus once a question closes.
    FName ReturnKey;
    TMap<FName, FFFXSettingValue> Pending;
    // Bot: The key binding waiting for its next key, or None.
    FName ListeningKey;
    TSharedPtr<IInputProcessor> KeyCapture;
    FDelegateHandle ControllerChangedHandle;
    TWeakObjectPtr<UFFXSettingsSubsystem> Registry;
};
