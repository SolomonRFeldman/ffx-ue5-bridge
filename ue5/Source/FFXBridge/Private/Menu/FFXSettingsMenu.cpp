#include "Menu/FFXSettingsMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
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
#include "Menu/FFXMenuMotion.h"
#include "Menu/FFXMenuPage.h"
#include "Menu/FFXMenuSounds.h"
#include "Menu/FFXPromptBar.h"
#include "Menu/FFXSettingHelp.h"
#include "Menu/FFXSettingRow.h"
#include "Menu/FFXSettingsPage.h"
#include "Menu/FFXText.h"
#include "Settings/FFXSettingEntry.h"
#include "Settings/FFXSettingsSubsystem.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#define LOCTEXT_NAMESPACE "FFXSettingsMenu"

namespace
{
    const FVector2D ListPosition(440.0, 316.0);
    // Bot: Room for the first row's number disc, which stands above its row.
    constexpr float AboveRows = 4.0f;
    const FVector2D ListSize(1734.0, AboveRows + 9 * UFFXSettingRow::Pitch);
    constexpr double ScrollbarWidth = 13.0;
    constexpr float HeadingLeft = 215.0f;
    constexpr float ColumnHeadingY = 52.0f;

    FText PageTitle(FName Page)
    {
        if (Page.IsNone()) return LOCTEXT("General", "General");
        FString Title = Page.ToString().Replace(TEXT("_"), TEXT(" "));
        if (!Title.IsEmpty()) Title[0] = FChar::ToUpper(Title[0]);
        return FText::FromString(Title);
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

    BuildList();
    Page = CreateWidget<UFFXSettingsPage>(this, UFFXSettingsPage::StaticClass());
    Page->OnTabPicked.BindUObject(this, &UFFXSettingsMenu::PickTab);

    UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    FFXMenuPage::Place(*Canvas, *Page, FVector2D::ZeroVector, FFXMenuPage::Size);
    FFXMenuPage::Place(*Canvas, *List, ListPosition, ListSize);
    AddTabPrompt(*Canvas, UFFXMenuInputSettings::PreviousTab(), -1, 478.0);
    AddTabPrompt(*Canvas, UFFXMenuInputSettings::NextTab(), 1, 2082.0);
    AddPrompts(*Canvas);

    // Bot: Black beside the page where the screen isn't as wide, as FFX does.
    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(FLinearColor::Black);
    Backdrop->SetPadding(FMargin(0.0f));
    Backdrop->SetContent(FFXMenuPage::FitToScreen(*WidgetTree, *Canvas));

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
    Keys = &UFFXMenuKeys::Of(*this);
    Keys->OnChanged.AddUObject(this, &UFFXSettingsMenu::RefreshPrompts);
    WidgetTree->RootWidget = Root;

    // Bot: A click beside the rows focuses the menu, which hands focus back to a row, so the keys keep working.
    SetIsFocusable(true);
}

void UFFXSettingsMenu::BuildList()
{
    // Bot: Rows are the scroll box's own children: it moves focus between its children only, passing over nested ones.
    List = WidgetTree->ConstructWidget<UScrollBox>();
    const FSlateNoResource Nothing;
    List->SetWidgetStyle(FScrollBoxStyle().SetTopShadowBrush(Nothing).SetBottomShadowBrush(Nothing).SetLeftShadowBrush(Nothing).SetRightShadowBrush(Nothing));

    const FSlateColorBrush Track(FLinearColor::FromSRGBColor(FColor(18, 18, 22)));
    const FSlateRoundedBoxBrush Thumb(FLinearColor::FromSRGBColor(FColor(146, 143, 188)), 0.0f, FLinearColor::Black, 2.0f);
    List->SetWidgetBarStyle(FScrollBarStyle().SetVerticalBackgroundImage(Track).SetVerticalTopSlotImage(Nothing).SetVerticalBottomSlotImage(Nothing)
        .SetNormalThumbImage(Thumb).SetHoveredThumbImage(Thumb).SetDraggedThumbImage(Thumb));
    List->SetScrollbarThickness(FVector2D(ScrollbarWidth));
    List->SetScrollbarPadding(FMargin(0.0f));
    List->SetAllowOverscroll(false);
}

void UFFXSettingsMenu::AddTabPrompt(UCanvasPanel& Screen, const UInputAction* Action, int32 Direction, double Middle)
{
    UFFXKeyPrompt* Prompt = CreateWidget<UFFXKeyPrompt>(this, UFFXKeyPrompt::StaticClass());
    Prompt->SetActions({Action, Action});
    Prompt->OnChosen.BindUObject(this, &UFFXSettingsMenu::StepTab, Direction);
    FFXMenuPage::Place(Screen, *Prompt, FVector2D(Middle, 238.0), FVector2D::ZeroVector, FVector2D(0.5, 0.5));
}

void UFFXSettingsMenu::AddPrompts(UCanvasPanel& Screen)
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
    Page->SetHelp(FText::GetEmpty());
    BuildTabs();
    ShowTab(ActiveTab);
    UnfoldStart = FFXMenuMotion::Now();
    UnfoldRows(0.0f);
}

void UFFXSettingsMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!UnfoldStart) return;
    const float Unfolded = FFXMenuMotion::Unfolded(FFXMenuMotion::Now() - *UnfoldStart);
    UnfoldRows(Unfolded);
    if (Unfolded >= 1.0f) UnfoldStart.Reset();
}

void UFFXSettingsMenu::UnfoldRows(float Unfolded)
{
    for (int32 Index = 0; Index < List->GetChildrenCount(); ++Index)
    {
        UWidget* Row = List->GetChildAt(Index);
        Row->SetRenderTranslation(FVector2D(0.0, Index * UFFXSettingRow::Pitch * (Unfolded - 1.0f)));
        Row->SetRenderOpacity(Unfolded);
    }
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
    if (Definition.Kind != EFFXSettingKind::Key) return;
    if (IsShownAvailable(Definition)) StartListening(Definition.Key);
    else UFFXMenuSounds::Play(*this, EFFXMenuSound::Refused);
}

void UFFXSettingsMenu::StartListening(FName Key)
{
    StopListening();
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Confirm);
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
    const bool bAccepted = Definition && !bCancels && Definition->Accepts(Value);
    UFFXMenuSounds::Play(*this, bAccepted ? EFFXMenuSound::Confirm : bCancels ? EFFXMenuSound::Cancel : EFFXMenuSound::Refused);
    if (bAccepted) SetPending(*Definition, Value);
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
    if (LastFocused != INDEX_NONE) return RowWidgets[LastFocused];
    return RowWidgets.IsEmpty() ? nullptr : RowWidgets[0].Get();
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

    TArray<FText> Titles;
    for (const FFXMenuTab& Tab : Tabs) Titles.Add(Tab.Title);
    Page->SetTabs(Titles);
}

void UFFXSettingsMenu::StepTab(int32 Direction)
{
    if (!Tabs.IsEmpty() && !IsAsking()) PickTab((ActiveTab + Direction + Tabs.Num()) % Tabs.Num());
}

void UFFXSettingsMenu::PickTab(int32 Index)
{
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Move);
    ShowTab(Index);
}

void UFFXSettingsMenu::ShowTab(int32 Index)
{
    StopListening();
    ActiveTab = Tabs.IsValidIndex(Index) ? Index : 0;
    Page->SetActiveTab(ActiveTab);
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
        AddRows(Settings);
    }
    RefreshRows();
}

void UFFXSettingsMenu::AddOwner(FName Owner)
{
    AddHeading(FText::FromName(Owner), 1.0f);

    const TArray<FFFXSettingDefinition> Settings = Registry->GetSettingsOf(Owner);
    // Bot: Settings of no page come first: they have no heading, so after a page they would look like part of it.
    TArray<FName> Pages = {NAME_None};
    for (const FFFXSettingDefinition& Definition : Settings) Pages.AddUnique(Definition.Page);

    for (const FName& ModPage : Pages)
    {
        if (!ModPage.IsNone()) AddHeading(PageTitle(ModPage), 0.85f);
        AddRows(Settings.FilterByPredicate([&ModPage](const FFFXSettingDefinition& Each) { return Each.Page == ModPage; }));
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
    UCanvasPanel* Headings = WidgetTree->ConstructWidget<UCanvasPanel>();
    const FText Columns[] = {LOCTEXT("KeyColumn", "Key"), LOCTEXT("SecondKeyColumn", "Second key")};
    for (int32 Column = 0; Column < UE_ARRAY_COUNT(Columns); ++Column)
    {
        UFFXText* Heading = UFFXText::Make(*this, FFXTextStyle::List().Scaled(0.85f), Columns[Column]);
        const FVector2D Middle(UFFXSettingRow::KeyColumnX(Column, UE_ARRAY_COUNT(Columns)), ColumnHeadingY);
        FFXMenuPage::Place(*Headings, *Heading, Middle, FVector2D::ZeroVector, FVector2D(0.5, 0.5));
    }

    USizeBox* Row = WidgetTree->ConstructWidget<USizeBox>();
    Row->SetHeightOverride(UFFXSettingRow::Pitch);
    Row->SetWidthOverride(ListSize.X - ScrollbarWidth);
    Row->SetContent(Headings);
    AddToList(*Row);
}

void UFFXSettingsMenu::AddHeading(const FText& Heading, float Scale)
{
    USizeBox* Row = WidgetTree->ConstructWidget<USizeBox>();
    Row->SetHeightOverride(UFFXSettingRow::Pitch);
    USizeBoxSlot* TextSlot = Cast<USizeBoxSlot>(Row->SetContent(UFFXText::Make(*this, FFXTextStyle::List().Scaled(Scale), Heading)));
    TextSlot->SetHorizontalAlignment(HAlign_Left);
    TextSlot->SetVerticalAlignment(VAlign_Center);
    TextSlot->SetPadding(FMargin(HeadingLeft, 0.0f, 0.0f, 0.0f));
    AddToList(*Row);
}

void UFFXSettingsMenu::AddRow(const FFFXSettingDefinition& Definition, const FFFXSettingDefinition* Second)
{
    UFFXSettingRow* Row = CreateWidget<UFFXSettingRow>(this, UFFXSettingRow::StaticClass());
    Row->SetName(Definition.DisplayName);
    if (Definition.Kind == EFFXSettingKind::Key) Row->ShowKeys(Second ? 2 : 1);
    if (Definition.Kind == EFFXSettingKind::Number) Row->SetSlider(Definition.Min, Definition.Max, Definition.Increment(), Definition.Units);
    Row->OnSlide.BindWeakLambda(this, [this, Definition](double Number) { SetPending(Definition, FFFXSettingValue::OfNumber(Definition.Snapped(Number))); });
    Row->OnStep.BindWeakLambda(this, [this, Definition](int32 Direction) { Step(Definition, Direction); });
    Row->OnActivate.BindWeakLambda(this, [this, Index = RowWidgets.Num()](int32 Column) { ActivateRow(Index, Column); });
    Row->OnFocused.BindWeakLambda(this, [this, Key = Definition.Key]
    {
        LastFocusedKey = Key;
        ShowHelp();
        RefreshPrompts();
    });

    AddToList(*Row);
    RowWidgets.Add(Row);
    RowDefinitions.Add(Definition);
    RowSeconds.Add(Second ? TOptional<FFFXSettingDefinition>(*Second) : TOptional<FFFXSettingDefinition>());
}

void UFFXSettingsMenu::AddToList(UWidget& Row)
{
    UScrollBoxSlot* Place = Cast<UScrollBoxSlot>(List->AddChild(&Row));
    Place->SetHorizontalAlignment(HAlign_Left);
    Place->SetPadding(FMargin(0.0f, List->GetChildrenCount() == 1 ? AboveRows : 0.0f, 0.0f, 0.0f));
}

void UFFXSettingsMenu::ShowHelp()
{
    const int32 Row = LastFocusedRowIndex();
    Page->SetHelp(Row == INDEX_NONE ? FText::GetEmpty() : FFXSettingHelp::Of(RowDefinitions[Row]));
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
    if (Definition.Key == ListeningKey) return {.Text = LOCTEXT("PressAKey", "Press a key"), .bAwaitsKey = true};
    const FFFXSettingValue Value = ShownValue(Definition.Key);
    if (Definition.Kind == EFFXSettingKind::Number) return {FText::AsNumber(Value.Number)};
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
    if (!Registry.IsValid()) return;
    if (!IsShownAvailable(Definition))
    {
        UFFXMenuSounds::Play(*this, EFFXMenuSound::Refused);
        return;
    }

    UFFXMenuSounds::Play(*this, EFFXMenuSound::Move);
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
    if (IsAsking()) return;
    if (Pending.IsEmpty())
    {
        UFFXMenuSounds::Play(*this, EFFXMenuSound::Refused);
        return;
    }
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Confirm);
    Ask({.Question = LOCTEXT("ApplyQuestion", "Apply settings?"), .OnYes = [this] { Apply(Pending); }});
}

bool UFFXSettingsMenu::IsShownTabChanged() const
{
    return ShownTabDefinitions().ContainsByPredicate([this](const FFFXSettingDefinition& Each) { return Pending.Contains(Each.Key); });
}

void UFFXSettingsMenu::AskToRevert()
{
    if (IsAsking()) return;
    if (!IsShownTabChanged())
    {
        UFFXMenuSounds::Play(*this, EFFXMenuSound::Refused);
        return;
    }
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Confirm);
    Ask({.Question = LOCTEXT("RevertQuestion", "Revert settings?"), .OnYes = [this] { RevertShownTab(); }});
}

void UFFXSettingsMenu::AskToReset()
{
    if (IsAsking() || !Registry.IsValid()) return;
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Confirm);
    Ask({.Question = LOCTEXT("ResetQuestion", "Reset settings to default?"), .OnYes = [this] { ResetShownTab(); }});
}

void UFFXSettingsMenu::GoBack()
{
    if (IsAsking()) return;
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Cancel);
    if (Pending.IsEmpty())
    {
        DeactivateWidget();
        return;
    }
    Ask({
        .Question = LOCTEXT("UnsavedQuestion", "Unsaved settings"),
        .Detail = LOCTEXT("UnsavedDetail", "You are about to exit with unsaved settings,\ndo you want to save them?"),
        .OnYes = [this] { if (Apply(Pending)) DeactivateWidget(); },
        .OnNo = [this] { DeactivateWidget(); },
        .bStartOnYes = true});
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

    TMap<FName, FFFXSettingValue> Defaults;
    for (const FFFXSettingDefinition& Each : ShownTabDefinitions())
    {
        if (const FFFXSettingValue* Default = Pending.Find(Each.Key)) Defaults.Add(Each.Key, *Default);
    }
    Apply(Defaults);
}

bool UFFXSettingsMenu::Apply(TMap<FName, FFFXSettingValue> Values)
{
    // Bot: A refused batch stays pending: the registry has logged which value it refused, and the player can change it.
    const bool bApplied = Registry.IsValid() && Registry->SetValues(Values);
    if (bApplied)
    {
        for (const TPair<FName, FFFXSettingValue>& Each : Values) Pending.Remove(Each.Key);
    }

    // Bot: Rebuilt, since a setting's options can follow its value, like Custom quality or a frame cap from the ini.
    BuildTabs();
    ShowTab(ActiveTab);
    return bApplied;
}

#undef LOCTEXT_NAMESPACE
