#include "Menu/FFXSettingsMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "CommonInputSettings.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/SlateApplication.h"
#include "ICommonInputModule.h"
#include "Input/CommonUIInputTypes.h"
#include "Menu/FFXConfirmMenu.h"
#include "Menu/FFXKeyCapture.h"
#include "Menu/FFXKeyPrompt.h"
#include "Menu/FFXMenuInputSettings.h"
#include "Menu/FFXMenuKeys.h"
#include "Menu/FFXMenuTabButton.h"
#include "Menu/FFXPromptBar.h"
#include "Menu/FFXSettingRow.h"
#include "Settings/FFXSettingEntry.h"
#include "Settings/FFXSettingsSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#define LOCTEXT_NAMESPACE "FFXSettingsMenu"

namespace
{
    const FLinearColor ActiveTabColor(1.0f, 1.0f, 1.0f, 1.0f);
    const FLinearColor InactiveTabColor(0.5f, 0.5f, 0.5f, 1.0f);

    FText PageTitle(FName Page)
    {
        if (Page.IsNone()) return LOCTEXT("General", "General");
        FString Title = Page.ToString().Replace(TEXT("_"), TEXT(" "));
        if (!Title.IsEmpty()) Title[0] = FChar::ToUpper(Title[0]);
        return FText::FromString(Title);
    }

    FText CorePageHeading(FName Page)
    {
        if (Page == TEXT("graphics")) return LOCTEXT("GraphicsGeneral", "General");
        if (Page == TEXT("sound")) return LOCTEXT("SoundVolume", "Volume");
        return FText::GetEmpty();
    }
}

void UFFXSettingsMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    Registry = UFFXSettingsSubsystem::Get(this);
    if (const UInputAction* Next = UFFXMenuInputSettings::NextTab())
    {
        RegisterUIActionBinding(FBindUIActionArgs(Next, false, FSimpleDelegate::CreateUObject(this, &UFFXSettingsMenu::StepTab, 1)));
    }
    if (const UInputAction* Previous = UFFXMenuInputSettings::PreviousTab())
    {
        RegisterUIActionBinding(FBindUIActionArgs(Previous, false, FSimpleDelegate::CreateUObject(this, &UFFXSettingsMenu::StepTab, -1)));
    }
    if (const UInputAction* Click = ICommonInputModule::GetSettings().GetEnhancedInputClickAction())
    {
        RegisterUIActionBinding(FBindUIActionArgs(Click, false, FSimpleDelegate::CreateUObject(this, &UFFXSettingsMenu::HandleSelectAction)));
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: CommonUI has no click action: set Enhanced Input Click Action in its input data."));
    }
    BindBelowPlayersKeys(UFFXMenuInputSettings::Apply(), &UFFXSettingsMenu::AskToApply);
    BindBelowPlayersKeys(UFFXMenuInputSettings::Revert(), &UFFXSettingsMenu::AskToRevert);
    BindBelowPlayersKeys(UFFXMenuInputSettings::Reset(), &UFFXSettingsMenu::AskToReset);

    UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>();
    Title->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 32));
    Title->SetText(LOCTEXT("Settings", "Settings"));

    // Bot: Rows are the scroll box's own children: it moves focus between its children only, passing over nested ones.
    List = WidgetTree->ConstructWidget<UScrollBox>();
    USizeBox* ScrollArea = WidgetTree->ConstructWidget<USizeBox>();
    ScrollArea->SetMaxDesiredHeight(800.0f);
    ScrollArea->SetContent(List);

    UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
    Column->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 16.0f));
    Column->AddChildToVerticalBox(BuildTabHeader())->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
    Column->AddChildToVerticalBox(ScrollArea);

    USizeBox* ColumnWidth = WidgetTree->ConstructWidget<USizeBox>();
    ColumnWidth->SetWidthOverride(1000.0f);
    ColumnWidth->SetContent(Column);

    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f));
    Backdrop->SetHorizontalAlignment(HAlign_Center);
    // Bot: Top-anchored, so the title and tabs keep their place whatever the tab's row count.
    Backdrop->SetVerticalAlignment(VAlign_Top);
    Backdrop->SetPadding(FMargin(0.0f, 80.0f, 0.0f, 0.0f));
    Backdrop->SetContent(ColumnWidth);

    Questions = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>();
    Questions->SetTransitionDuration(0.0f);
    Questions->OnDisplayedWidgetChanged().AddUObject(this, &UFFXSettingsMenu::HandleQuestionChanged);

    UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
    for (UWidget* Layer : TArray<UWidget*>{Backdrop, Questions})
    {
        UOverlaySlot* LayerSlot = Root->AddChildToOverlay(Layer);
        LayerSlot->SetHorizontalAlignment(HAlign_Fill);
        LayerSlot->SetVerticalAlignment(VAlign_Fill);
    }
    AddPrompts(*Root);
    Keys = &UFFXMenuKeys::Of(*this);
    Keys->OnChanged.AddUObject(this, &UFFXSettingsMenu::RefreshPrompts);
    WidgetTree->RootWidget = Root;

    // Bot: A click beside the rows focuses the menu, which hands focus back to a row, so the keys keep working.
    SetIsFocusable(true);
}

UWidget* UFFXSettingsMenu::BuildTabHeader()
{
    const auto StepPrompt = [this](const UInputAction* Action, int32 Direction)
    {
        UFFXKeyPrompt* Prompt = CreateWidget<UFFXKeyPrompt>(this, UFFXKeyPrompt::StaticClass());
        Prompt->SetActions({Action, Action});
        Prompt->OnChosen.BindUObject(this, &UFFXSettingsMenu::StepTab, Direction);
        return Prompt;
    };
    TabBar = WidgetTree->ConstructWidget<UHorizontalBox>();

    UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    for (UWidget* Each : TArray<UWidget*>{StepPrompt(UFFXMenuInputSettings::PreviousTab(), -1), TabBar, StepPrompt(UFFXMenuInputSettings::NextTab(), 1)})
    {
        Header->AddChildToHorizontalBox(Each)->SetVerticalAlignment(VAlign_Center);
    }
    return Header;
}

void UFFXSettingsMenu::AddPrompts(UOverlay& Screen)
{
    const UInputAction* Click = ICommonInputModule::GetSettings().GetEnhancedInputClickAction();
    const UInputAction* Revert = UFFXMenuInputSettings::Revert();
    const UInputAction* Reset = UFFXMenuInputSettings::Reset();

    Prompts = CreateWidget<UFFXPromptBar>(this, UFFXPromptBar::StaticClass());
    ApplyPrompt = Prompts->AddPrompt(LOCTEXT("Apply", "Apply"), {UFFXMenuInputSettings::Apply(), Click}, FSimpleDelegate::CreateUObject(this, &UFFXSettingsMenu::HandleApplyPrompt));
    RevertPrompt = Prompts->AddPrompt(LOCTEXT("Revert", "Revert"), {Revert, Revert}, FSimpleDelegate::CreateUObject(this, &UFFXSettingsMenu::AskToRevert));
    Prompts->AddPrompt(LOCTEXT("Reset", "Reset"), {Reset, Reset}, FSimpleDelegate::CreateUObject(this, &UFFXSettingsMenu::AskToReset));
    Prompts->AddBackPrompt(FSimpleDelegate::CreateUObject(this, &UFFXSettingsMenu::GoBack));
    Prompts->PlaceIn(Screen);
}

void UFFXSettingsMenu::NativeOnActivated()
{
    Super::NativeOnActivated();
    Keys->SetCancelKeysGoBack(false);
    Pending.Reset();
    LastFocusedKey = NAME_None;
    BuildTabs();
    ShowTab(ActiveTab);
}

void UFFXSettingsMenu::NativeOnDeactivated()
{
    Keys->SetCancelKeysGoBack(true);
    StopListening();
    Super::NativeOnDeactivated();
}

void UFFXSettingsMenu::BindBelowPlayersKeys(const UInputAction* Action, void (UFFXSettingsMenu::*Handler)())
{
    if (!Action) return;
    FBindUIActionArgs Binding(Action, false, FSimpleDelegate::CreateUObject(this, Handler));
    Binding.PriorityWithinCollection = -1;
    RegisterUIActionBinding(Binding);
}

bool UFFXSettingsMenu::NativeOnHandleBackAction()
{
    GoBack();
    return true;
}

void UFFXSettingsMenu::NativeDestruct()
{
    StopListening();
    Super::NativeDestruct();
}

void UFFXSettingsMenu::HandleSelectAction()
{
    if (IsAsking()) return;
    const int32 FocusedRow = FocusedRowIndex();
    if (RowDefinitions.IsValidIndex(FocusedRow) && RowDefinitions[FocusedRow].Kind == EFFXSettingKind::Key)
    {
        ActivateRow(FocusedRow, RowWidgets[FocusedRow]->GetSelectedColumn());
        return;
    }
    if (Keys->IsGamepadInUse()) AskToApply();
}

void UFFXSettingsMenu::ActivateRow(int32 Row, int32 Column)
{
    const FFFXSettingDefinition& Definition = Column > 0 && RowSeconds[Row] ? *RowSeconds[Row] : RowDefinitions[Row];
    if (Definition.Kind == EFFXSettingKind::Key && IsShownAvailable(Definition)) StartListening(Definition.Key);
}

void UFFXSettingsMenu::StartListening(FName Key)
{
    StopListening();
    ListeningKey = Key;
    KeyCapture = MakeShared<FFXKeyCapture>([WeakThis = TWeakObjectPtr<UFFXSettingsMenu>(this)](const FKey& Pressed)
    {
        if (WeakThis.IsValid()) WeakThis->HandleCapturedKey(Pressed);
    });
    FSlateApplication::Get().RegisterInputPreProcessor(KeyCapture, 0);
    RefreshRows();
}

void UFFXSettingsMenu::HandleCapturedKey(const FKey& Pressed)
{
    if (ListeningKey.IsNone()) return;
    const FFFXSettingDefinition* Definition = DefinitionOf(ListeningKey);
    const FFFXSettingValue Value = FFFXSettingValue::OfKey(Pressed);
    // Bot: A pause key cancels, but FFX's own Pause defaults to Start, so its row can be put back on it.
    const bool bCancels = IsPauseKey(Pressed) && !(Definition && Definition->Default.Key == Pressed);
    if (Definition && !bCancels && Definition->Accepts(Value)) SetPending(*Definition, Value);
    StopListening();
    RefreshRows();
}

void UFFXSettingsMenu::StopListening()
{
    ListeningKey = NAME_None;
    if (!KeyCapture.IsValid()) return;
    if (FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(KeyCapture);
    KeyCapture.Reset();
}

bool UFFXSettingsMenu::IsPauseKey(const FKey& Key) const
{
    const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetOwningLocalPlayer());
    const UInputAction* Pause = UFFXMenuInputSettings::Pause();
    return Input && Pause && Input->QueryKeysMappedToAction(Pause).Contains(Key);
}

UWidget* UFFXSettingsMenu::NativeGetDesiredFocusTarget() const
{
    // Bot: CommonUI asks again when the player switches between keyboard and controller, which mustn't move the focus.
    const int32 Focused = FocusedRowIndex();
    if (Focused != INDEX_NONE) return RowWidgets[Focused];
    const int32 LastFocused = LastFocusedRowIndex();
    if (LastFocused != INDEX_NONE && IsShownAvailable(RowDefinitions[LastFocused])) return RowWidgets[LastFocused];
    for (int32 Index = 0; Index < RowDefinitions.Num(); ++Index)
    {
        if (IsShownAvailable(RowDefinitions[Index])) return RowWidgets[Index];
    }
    return nullptr;
}

FReply UFFXSettingsMenu::NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent)
{
    UWidget* Target = NativeGetDesiredFocusTarget();
    return Target ? FReply::Handled().SetUserFocus(Target->TakeWidget(), InFocusEvent.GetCause()) : FReply::Unhandled();
}

void UFFXSettingsMenu::BuildTabs()
{
    const TOptional<FFXMenuTab> Shown = Tabs.IsValidIndex(ActiveTab) ? Tabs[ActiveTab] : TOptional<FFXMenuTab>();
    Tabs.Reset();
    AllDefinitions.Reset();
    if (!Registry.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: the menu found no settings registry."));
        return;
    }

    for (const FName& Owner : Registry->GetOwners())
    {
        const TArray<FFFXSettingDefinition> Settings = Registry->GetSettingsOf(Owner);
        AllDefinitions.Append(Settings);
        if (Owner != UFFXSettingsSubsystem::CoreOwner)
        {
            if (!Tabs.ContainsByPredicate([](const FFXMenuTab& Each) { return Each.bMods; })) Tabs.Add({LOCTEXT("Mods", "Mods"), NAME_None, true});
            continue;
        }
        for (const FFFXSettingDefinition& Definition : Settings)
        {
            if (!Tabs.ContainsByPredicate([&Definition](const FFXMenuTab& Each) { return !Each.bMods && Each.CorePage == Definition.Page; }))
            {
                Tabs.Add({PageTitle(Definition.Page), Definition.Page, false});
            }
        }
    }

    ActiveTab = Shown ? FMath::Max(0, Tabs.IndexOfByPredicate([&Shown](const FFXMenuTab& Each) { return Each.bMods == Shown->bMods && Each.CorePage == Shown->CorePage; })) : 0;

    TabBar->ClearChildren();
    for (int32 Index = 0; Index < Tabs.Num(); ++Index)
    {
        UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
        Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 20));
        Label->SetText(Tabs[Index].Title);

        UFFXMenuTabButton* Button = WidgetTree->ConstructWidget<UFFXMenuTabButton>();
        Button->SetContent(Label);
        Button->Index = Index;
        Button->OnPicked.BindUObject(this, &UFFXSettingsMenu::ShowTab);
        TabBar->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));
    }
}

void UFFXSettingsMenu::StepTab(int32 Direction)
{
    if (!Tabs.IsEmpty() && !IsAsking()) ShowTab((ActiveTab + Direction + Tabs.Num()) % Tabs.Num());
}

void UFFXSettingsMenu::ShowTab(int32 Index)
{
    StopListening();
    ActiveTab = Tabs.IsValidIndex(Index) ? Index : 0;
    for (int32 Each = 0; Each < TabBar->GetChildrenCount(); ++Each)
    {
        const UButton* Button = Cast<UButton>(TabBar->GetChildAt(Each));
        Cast<UTextBlock>(Button->GetContent())->SetColorAndOpacity(FSlateColor(Each == ActiveTab ? ActiveTabColor : InactiveTabColor));
    }
    BuildRows();
    if (UWidget* Target = NativeGetDesiredFocusTarget()) Target->SetFocus();
}

void UFFXSettingsMenu::BuildRows()
{
    List->ClearChildren();
    RowWidgets.Reset();
    RowDefinitions.Reset();
    RowSeconds.Reset();
    if (!Registry.IsValid() || !Tabs.IsValidIndex(ActiveTab)) return;

    const FFXMenuTab& Tab = Tabs[ActiveTab];
    if (Tab.bMods)
    {
        for (const FName& Owner : Registry->GetOwners())
        {
            if (Owner != UFFXSettingsSubsystem::CoreOwner) AddOwner(Owner);
        }
    }
    else
    {
        TArray<FFFXSettingDefinition> Settings = Registry->GetSettingsOf(UFFXSettingsSubsystem::CoreOwner);
        Settings.RemoveAll([&Tab](const FFFXSettingDefinition& Each) { return Each.Page != Tab.CorePage; });
        const FText Heading = CorePageHeading(Tab.CorePage);
        if (!Heading.IsEmpty()) AddHeading(Heading, 16);
        AddRows(Settings);
    }
    RefreshRows();
}

void UFFXSettingsMenu::AddOwner(FName Owner)
{
    AddHeading(FText::FromName(Owner), 22);

    const TArray<FFFXSettingDefinition> Settings = Registry->GetSettingsOf(Owner);
    TArray<FName> Pages;
    for (const FFFXSettingDefinition& Definition : Settings) Pages.AddUnique(Definition.Page);

    for (const FName& Page : Pages)
    {
        if (!Page.IsNone()) AddHeading(PageTitle(Page), 18);
        AddRows(Settings.FilterByPredicate([&Page](const FFFXSettingDefinition& Each) { return Each.Page == Page; }));
    }
}

void UFFXSettingsMenu::AddRows(TConstArrayView<FFFXSettingDefinition> Settings)
{
    TSet<FName> Seconds;
    for (const FFFXSettingDefinition& Each : Settings) Seconds.Add(Each.SecondKey);

    bool bColumnsHeaded = false;
    for (const FFFXSettingDefinition& Definition : Settings)
    {
        if (Seconds.Contains(Definition.Key)) continue;

        const FFFXSettingDefinition* Second = Definition.SecondKey.IsNone()
            ? nullptr
            : Settings.FindByPredicate([&Definition](const FFFXSettingDefinition& Each) { return Each.Key == Definition.SecondKey; });
        if (Second && !bColumnsHeaded)
        {
            AddColumnHeadings();
            bColumnsHeaded = true;
        }
        AddRow(Definition, Second);
    }
}

void UFFXSettingsMenu::AddColumnHeadings()
{
    UFFXSettingRow* Headings = CreateWidget<UFFXSettingRow>(this, UFFXSettingRow::StaticClass());
    Headings->SetSteppable(false);
    Headings->SetColumnCount(2);
    Headings->Refresh({{LOCTEXT("KeyColumn", "Key")}, {LOCTEXT("SecondKeyColumn", "Second key")}}, true);
    Headings->SetIsFocusable(false);
    List->AddChild(Headings);
}

void UFFXSettingsMenu::AddHeading(const FText& Heading, int32 Size)
{
    UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
    Text->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", Size));
    Text->SetText(Heading);
    Cast<UScrollBoxSlot>(List->AddChild(Text))->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 4.0f));
}

void UFFXSettingsMenu::AddRow(const FFFXSettingDefinition& Definition, const FFFXSettingDefinition* Second)
{
    UFFXSettingRow* Row = CreateWidget<UFFXSettingRow>(this, UFFXSettingRow::StaticClass());
    Row->SetName(Definition.DisplayName);
    Row->SetSteppable(Definition.Kind != EFFXSettingKind::Key);
    Row->SetColumnCount(Second ? 2 : 1);
    if (Definition.Kind == EFFXSettingKind::Number) Row->SetSlider(Definition.Min, Definition.Max, Definition.Increment());
    Row->OnSlide.BindWeakLambda(this, [this, Definition](double Number) { SetPending(Definition, FFFXSettingValue::OfNumber(Definition.Snapped(Number))); });
    Row->OnStep.BindWeakLambda(this, [this, Definition](int32 Direction) { Step(Definition, Direction); });
    Row->OnActivate.BindWeakLambda(this, [this, Index = RowWidgets.Num()](int32 Column) { ActivateRow(Index, Column); });
    Row->OnFocused.BindWeakLambda(this, [this, Key = Definition.Key]
    {
        LastFocusedKey = Key;
        RefreshPrompts();
    });

    Cast<UScrollBoxSlot>(List->AddChild(Row))->SetPadding(FMargin(0.0f, 2.0f));
    RowWidgets.Add(Row);
    RowDefinitions.Add(Definition);
    RowSeconds.Add(Second ? TOptional<FFFXSettingDefinition>(*Second) : TOptional<FFFXSettingDefinition>());
}

void UFFXSettingsMenu::RefreshRows()
{
    for (int32 Index = 0; Index < RowDefinitions.Num(); ++Index)
    {
        TArray<FFXSettingRowValue, TInlineAllocator<2>> Values = {ShownRowValue(RowDefinitions[Index])};
        if (RowSeconds[Index]) Values.Add(ShownRowValue(*RowSeconds[Index]));
        if (RowDefinitions[Index].Kind == EFFXSettingKind::Number) RowWidgets[Index]->SetNumber(ShownValue(RowDefinitions[Index].Key).Number);
        RowWidgets[Index]->Refresh(Values, IsShownAvailable(RowDefinitions[Index]));
    }
    RefreshPrompts();
}

void UFFXSettingsMenu::RefreshPrompts()
{
    const bool bRebinds = DoesConfirmRebind();
    ApplyPrompt->SetLabel(bRebinds ? LOCTEXT("Rebind", "Rebind") : LOCTEXT("Apply", "Apply"));
    ApplyPrompt->SetIsEnabled(bRebinds || !Pending.IsEmpty());
    RevertPrompt->SetIsEnabled(IsShownTabChanged());
}

bool UFFXSettingsMenu::DoesConfirmRebind() const
{
    const int32 Row = LastFocusedRowIndex();
    return Keys->IsGamepadInUse() && Row != INDEX_NONE && RowDefinitions[Row].Kind == EFFXSettingKind::Key;
}

void UFFXSettingsMenu::HandleApplyPrompt()
{
    if (!DoesConfirmRebind())
    {
        AskToApply();
        return;
    }
    const int32 Row = LastFocusedRowIndex();
    ActivateRow(Row, RowWidgets[Row]->GetSelectedColumn());
}

const FFFXSettingDefinition* UFFXSettingsMenu::DefinitionOf(FName Key) const
{
    return AllDefinitions.FindByPredicate([Key](const FFFXSettingDefinition& Each) { return Each.Key == Key; });
}

FFFXSettingValue UFFXSettingsMenu::ShownValue(FName Key) const
{
    if (const FFFXSettingValue* Waiting = Pending.Find(Key)) return *Waiting;
    const FFFXSettingDefinition* Definition = DefinitionOf(Key);
    if (Definition && Definition->IsDerived())
    {
        const double* Number = Definition->DerivedFrom.Numbers.Find(ShownValue(Definition->DerivedFrom.Key).Choice);
        if (Number) return FFFXSettingValue::OfNumber(*Number);
    }
    return Registry.IsValid() ? Registry->GetValue(Key) : FFFXSettingValue();
}

FFXSettingRowValue UFFXSettingsMenu::ShownRowValue(const FFFXSettingDefinition& Definition) const
{
    if (Definition.Key == ListeningKey) return {LOCTEXT("PressAKey", "Press a key")};
    const FFFXSettingValue Value = ShownValue(Definition.Key);
    return {UFFXSettingEntry::ValueText(Definition, Value), Definition.Kind == EFFXSettingKind::Key ? Value.Key : FKey()};
}

bool UFFXSettingsMenu::IsShownAvailable(const FFFXSettingDefinition& Definition) const
{
    if (Definition.IsDerived()) return false;
    const FFFXSettingCondition& Condition = Definition.AvailableWhen;
    return Condition.Key.IsNone() || Condition.Choices.Contains(ShownValue(Condition.Key).Choice);
}

void UFFXSettingsMenu::Step(const FFFXSettingDefinition& Definition, int32 Direction)
{
    if (!Registry.IsValid() || !IsShownAvailable(Definition)) return;

    const FFFXSettingValue Current = Registry->GetValue(Definition.Key);
    SetPending(Definition, UFFXSettingEntry::Stepped(Definition, ShownValue(Definition.Key), Current, Direction));
}

void UFFXSettingsMenu::SetPending(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Next)
{
    Hold(Definition, Next);
    DropUnavailable();
    RefreshRows();
}

void UFFXSettingsMenu::Hold(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Next)
{
    if (UFFXSettingEntry::SameValue(Definition, Next, Registry->GetValue(Definition.Key)))
    {
        Pending.Remove(Definition.Key);
    }
    else
    {
        Pending.Add(Definition.Key, Next);
    }
}

void UFFXSettingsMenu::DropUnavailable()
{
    // Bot: Until nothing more drops, since dropping one change can make an earlier row's condition fail.
    for (bool bDropped = true; bDropped;)
    {
        bDropped = false;
        for (const FFFXSettingDefinition& Each : AllDefinitions)
        {
            if (!IsShownAvailable(Each) && Pending.Remove(Each.Key) > 0) bDropped = true;
        }
    }
}

TArray<FFFXSettingDefinition> UFFXSettingsMenu::ShownTabDefinitions() const
{
    TArray<FFFXSettingDefinition> Definitions = RowDefinitions;
    for (const TOptional<FFFXSettingDefinition>& Second : RowSeconds)
    {
        if (Second) Definitions.Add(*Second);
    }
    return Definitions;
}

int32 UFFXSettingsMenu::FocusedRowIndex() const
{
    return RowWidgets.IndexOfByPredicate([](const UFFXSettingRow* Row) { return Row->HasAnyUserFocus(); });
}

int32 UFFXSettingsMenu::LastFocusedRowIndex() const
{
    return RowDefinitions.IndexOfByPredicate([this](const FFFXSettingDefinition& Each) { return Each.Key == LastFocusedKey; });
}

bool UFFXSettingsMenu::IsAsking() const
{
    const UCommonActivatableWidget* Question = Questions->GetActiveWidget();
    return Question && Question->IsActivated();
}

void UFFXSettingsMenu::Ask(FFXConfirmation Confirmation)
{
    Questions->AddWidget<UFFXConfirmMenu>(UFFXConfirmMenu::StaticClass(), [&Confirmation](UFFXConfirmMenu& Menu) { Menu.Ask(MoveTemp(Confirmation)); });
}

void UFFXSettingsMenu::HandleQuestionChanged(UCommonActivatableWidget* Question)
{
    Prompts->SetShown(!Question);
    if (Question || !IsActivated()) return;
    if (UWidget* Target = NativeGetDesiredFocusTarget()) Target->SetFocus();
}

void UFFXSettingsMenu::AskToApply()
{
    if (IsAsking() || Pending.IsEmpty()) return;
    Ask({.Question = LOCTEXT("ApplyQuestion", "Apply settings?"), .OnYes = [this] { ApplyPending(); }});
}

bool UFFXSettingsMenu::IsShownTabChanged() const
{
    return ShownTabDefinitions().ContainsByPredicate([this](const FFFXSettingDefinition& Each) { return Pending.Contains(Each.Key); });
}

void UFFXSettingsMenu::AskToRevert()
{
    if (IsAsking() || !IsShownTabChanged()) return;
    Ask({.Question = LOCTEXT("RevertQuestion", "Revert settings?"), .OnYes = [this] { RevertShownTab(); }});
}

void UFFXSettingsMenu::AskToReset()
{
    if (IsAsking() || !Registry.IsValid()) return;
    Ask({.Question = LOCTEXT("ResetQuestion", "Reset settings to default?"), .OnYes = [this] { ResetShownTab(); }});
}

void UFFXSettingsMenu::GoBack()
{
    if (IsAsking()) return;
    if (Pending.IsEmpty())
    {
        DeactivateWidget();
        return;
    }
    Ask({
        .Question = LOCTEXT("UnsavedQuestion", "Unsaved settings"),
        .Detail = LOCTEXT("UnsavedDetail", "You are about to exit with unsaved settings, do you want to save them?"),
        .OnYes = [this] { if (ApplyPending()) DeactivateWidget(); },
        .OnNo = [this] { DeactivateWidget(); }});
}

void UFFXSettingsMenu::RevertShownTab()
{
    for (const FFFXSettingDefinition& Each : ShownTabDefinitions()) Pending.Remove(Each.Key);
    DropUnavailable();
    RefreshRows();
}

void UFFXSettingsMenu::ResetShownTab()
{
    for (const FFFXSettingDefinition& Each : ShownTabDefinitions()) Hold(Each, Each.Default);
    DropUnavailable();
    RefreshRows();
}

bool UFFXSettingsMenu::ApplyPending()
{
    // Bot: A refused batch stays pending: the registry has logged which value it refused, and the player can change it.
    const bool bApplied = Registry.IsValid() && Registry->SetValues(Pending);
    if (bApplied) Pending.Reset();

    // Bot: Rebuilt, since a setting's options can follow its value, like Custom quality or a frame cap from the ini.
    BuildTabs();
    ShowTab(ActiveTab);
    return bApplied;
}

#undef LOCTEXT_NAMESPACE
