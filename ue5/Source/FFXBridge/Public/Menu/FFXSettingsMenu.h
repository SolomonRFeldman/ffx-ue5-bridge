#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXMenu.h"
#include "Settings/FFXSettingDefinition.h"
#include "FFXSettingsMenu.generated.h"

class IInputProcessor;
class UCanvasPanel;
class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;
class UInputAction;
class UFFXKeyPrompt;
class UFFXMenuKeys;
class UFFXPromptBar;
class UFFXSettingRow;
class UFFXSettingsPage;
class UFFXSettingsSubsystem;
class UScrollBox;
struct FFXConfirmation;
struct FFXSettingRowValue;

// Bot: The tab the menu shows: one of Core's pages, or every mod's settings under their owners' names.
struct FFXMenuTab
{
    FText Title;
    FName CorePage;
    bool bMods = false;
};

// Bot: The settings screen the plain pause menu opens, looking like FFX's Items screen, whose rows unfold as FFX's lists do
// when it opens: the registry's settings in generic rows with what the focused one does above, a tab for each of Core's
// pages, then one for the mods; a key binding with a second key shows it in a second column. Keys show as FFX draws them,
// and prompts in the bottom right corner and beside the tabs show which key does what.
// Left and Right change a value. Every change waits in the menu, on any tab, until F or Cross applies them all; X or
// Square drops the shown tab's, and R or Triangle puts that tab back to its defaults at once. Each asks first.
// Cross (or a double click) on a key binding instead takes the next key pressed that it can take (any other, or a pause key
// that isn't its default, cancels). Escape, Start and Circle go back, asking about changes not applied.
UCLASS()
class FFXBRIDGE_API UFFXSettingsMenu : public UFFXMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnActivated() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual UWidget* NativeGetDesiredFocusTarget() const override;
    virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnDeactivated() override;
    virtual bool NativeOnHandleBackAction() override;
    virtual void HandlePauseAction() override { GoBack(); }
    virtual void NativeDestruct() override;

private:
    void BuildTabs();
    void ShowTab(int32 Index);
    void PickTab(int32 Index);
    void StepTab(int32 Direction);
    void BuildRows();
    void AddOwner(FName Owner);
    void AddHeading(const FText& Heading, float Scale);
    void AddRows(TConstArrayView<FFFXSettingDefinition> Settings);
    void AddColumnHeadings();
    void AddToList(UWidget& Row);
    void AddRow(const FFFXSettingDefinition& Definition, const FFFXSettingDefinition* Second);
    void RefreshRows();
    void RefreshPrompts();
    void AddPrompts(UCanvasPanel& Screen);
    void AddTabPrompt(UCanvasPanel& Screen, const UInputAction* Action, int32 Direction, double Middle);
    void BuildList();
    void UnfoldRows(float Unfolded);
    void ShowHelp();

    const FFFXSettingDefinition* DefinitionOf(FName Key) const;
    FFFXSettingValue ShownValue(FName Key) const;
    FFXSettingRowValue ShownRowValue(const FFFXSettingDefinition& Definition) const;
    bool IsShownAvailable(const FFFXSettingDefinition& Definition) const;
    void Step(const FFFXSettingDefinition& Definition, int32 Direction);
    void SetPending(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Next);
    void Hold(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Next);
    void DropUnavailable();
    TArray<FFFXSettingDefinition> ShownTabDefinitions() const;
    int32 FocusedRowIndex() const;
    int32 LastFocusedRowIndex() const;
    bool DoesConfirmRebind() const;
    void HandleApplyPrompt();
    bool IsPauseKey(const FKey& Key) const;
    void HandleSelectAction();
    void ActivateRow(int32 Row, int32 Column);
    void StartListening(FName Key);
    void HandleCapturedKey(const FKey& Pressed);
    void StopListening();

    // Bot: For the fixed keys: CommonUI gives a key also mapped to Confirm, Back or a tab to that instead.
    void BindBelowPlayersKeys(const UInputAction* Action, void (UFFXSettingsMenu::*Handler)());

    bool IsAsking() const;
    bool IsShownTabChanged() const;
    void Ask(FFXConfirmation Confirmation);
    void HandleQuestionChanged(UCommonActivatableWidget* Question);
    void AskToRevert();
    void AskToReset();
    void GoBack();
    void RevertShownTab();
    void ResetShownTab();
    bool Apply(TMap<FName, FFFXSettingValue> Values);
    void AskToApply();

    UPROPERTY()
    TObjectPtr<UFFXMenuKeys> Keys;

    // Bot: Holds the question being asked, over the rows.
    UPROPERTY()
    TObjectPtr<UCommonActivatableWidgetStack> Questions;

    UPROPERTY()
    TObjectPtr<UFFXSettingsPage> Page;

    UPROPERTY()
    TObjectPtr<UScrollBox> List;

    UPROPERTY()
    TObjectPtr<UFFXPromptBar> Prompts;

    UPROPERTY()
    TObjectPtr<UFFXKeyPrompt> ApplyPrompt;

    UPROPERTY()
    TObjectPtr<UFFXKeyPrompt> RevertPrompt;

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
    // Bot: The setting of the row focused last, which takes the focus back after a question or a click beside the rows.
    FName LastFocusedKey;
    TMap<FName, FFFXSettingValue> Pending;
    // Bot: Unset once the rows have unfolded.
    TOptional<double> UnfoldStart;
    // Bot: The key binding waiting for its next key, or None.
    FName ListeningKey;
    TSharedPtr<IInputProcessor> KeyCapture;
    TWeakObjectPtr<UFFXSettingsSubsystem> Registry;
};
