#include "Menu/FFXDefaultMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Input/CommonUIInputTypes.h"
#include "Menu/FFXSettingRow.h"
#include "Menu/FFXUIActionTags.h"
#include "Pause/FFXPauseSubsystem.h"
#include "Settings/FFXSettingsSubsystem.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "FFXDefaultMenu"

namespace
{
    bool SameValue(const FFFXSettingDefinition& Definition, const FFFXSettingValue& A, const FFFXSettingValue& B)
    {
        switch (Definition.Kind)
        {
        case EFFXSettingKind::Bool: return A.Bool == B.Bool;
        case EFFXSettingKind::Number: return FMath::IsNearlyEqual(A.Number, B.Number);
        case EFFXSettingKind::Choice: return A.Choice == B.Choice;
        }
        return false;
    }

    FText PageTitle(FName Page)
    {
        FString Title = Page.ToString().Replace(TEXT("_"), TEXT(" "));
        if (!Title.IsEmpty()) Title[0] = FChar::ToUpper(Title[0]);
        return FText::FromString(Title);
    }
}

void UFFXDefaultMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    Registry = UFFXSettingsSubsystem::Get(this);
    RegisterUIActionBinding(FBindUIActionArgs(FUIActionTag::ConvertChecked(TAG_UI_ACTION_PAUSE), false, FSimpleDelegate::CreateUObject(this, &UFFXDefaultMenu::HandlePauseAction)));
    RegisterUIActionBinding(FBindUIActionArgs(FUIActionTag::ConvertChecked(TAG_UI_ACTION_APPLY), false, FSimpleDelegate::CreateUObject(this, &UFFXDefaultMenu::ApplyPending)));
    RegisterUIActionBinding(FBindUIActionArgs(FUIActionTag::ConvertChecked(TAG_UI_ACTION_SELECT), false, FSimpleDelegate::CreateUObject(this, &UFFXDefaultMenu::HandleSelectAction)));
    const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 18);

    UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>();
    Title->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 32));
    Title->SetText(LOCTEXT("Paused", "Paused"));

    // Bot: Rows are the scroll box's own children: it moves focus between its children only, passing over nested ones.
    List = WidgetTree->ConstructWidget<UScrollBox>();
    USizeBox* ScrollArea = WidgetTree->ConstructWidget<USizeBox>();
    ScrollArea->SetMaxDesiredHeight(900.0f);
    ScrollArea->SetContent(List);

    UTextBlock* ApplyLabel = WidgetTree->ConstructWidget<UTextBlock>();
    ApplyLabel->SetFont(Font);
    ApplyLabel->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
    ApplyLabel->SetText(LOCTEXT("Apply", "Apply"));
    ApplyButton = WidgetTree->ConstructWidget<UButton>();
    ApplyButton->SetContent(ApplyLabel);
    ApplyButton->OnClicked.AddDynamic(this, &UFFXDefaultMenu::ApplyPending);

    UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
    Column->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 16.0f));
    Column->AddChildToVerticalBox(ScrollArea);
    UVerticalBoxSlot* ApplySlot = Column->AddChildToVerticalBox(ApplyButton);
    ApplySlot->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 0.0f));
    ApplySlot->SetHorizontalAlignment(HAlign_Left);

    USizeBox* ColumnWidth = WidgetTree->ConstructWidget<USizeBox>();
    ColumnWidth->SetWidthOverride(1000.0f);
    ColumnWidth->SetContent(Column);

    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f));
    Backdrop->SetHorizontalAlignment(HAlign_Center);
    Backdrop->SetVerticalAlignment(VAlign_Center);
    Backdrop->SetContent(ColumnWidth);
    WidgetTree->RootWidget = Backdrop;

    // Bot: A click beside the rows focuses the menu, which hands focus back to a row, so the keys keep working.
    SetIsFocusable(true);
}

void UFFXDefaultMenu::NativeOnActivated()
{
    Super::NativeOnActivated();
    Pending.Reset();
    BuildRows();
}

void UFFXDefaultMenu::HandlePauseAction()
{
    if (UFFXPauseSubsystem* Pause = GetWorld()->GetSubsystem<UFFXPauseSubsystem>()) Pause->SetPaused(false);
}

void UFFXDefaultMenu::HandleSelectAction()
{
    const int32 FocusedRow = RowWidgets.IndexOfByPredicate([](const UFFXSettingRow* Row) { return Row->HasAnyUserFocus(); });
    if (RowDefinitions.IsValidIndex(FocusedRow) && RowDefinitions[FocusedRow].Kind != EFFXSettingKind::Number)
    {
        Step(RowDefinitions[FocusedRow], 1);
    }
}

TOptional<FUIInputConfig> UFFXDefaultMenu::GetDesiredInputConfig() const
{
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

UWidget* UFFXDefaultMenu::NativeGetDesiredFocusTarget() const
{
    for (int32 Index = 0; Index < RowDefinitions.Num(); ++Index)
    {
        if (IsShownAvailable(RowDefinitions[Index])) return RowWidgets[Index];
    }
    return nullptr;
}

FReply UFFXDefaultMenu::NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent)
{
    UWidget* Target = NativeGetDesiredFocusTarget();
    return Target ? FReply::Handled().SetUserFocus(Target->TakeWidget(), InFocusEvent.GetCause()) : FReply::Unhandled();
}

void UFFXDefaultMenu::BuildRows()
{
    List->ClearChildren();
    RowWidgets.Reset();
    RowDefinitions.Reset();
    if (!Registry.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: the menu found no settings registry."));
        return;
    }

    bool bModsHeadingAdded = false;
    for (const FName& Owner : Registry->GetOwners())
    {
        if (Owner != UFFXSettingsSubsystem::CoreOwner && !bModsHeadingAdded)
        {
            AddHeading(LOCTEXT("Mods", "Mods"), 24);
            bModsHeadingAdded = true;
        }
        AddOwner(Owner);
    }
    RefreshRows();
}

void UFFXDefaultMenu::AddOwner(FName Owner)
{
    const bool bCore = Owner == UFFXSettingsSubsystem::CoreOwner;
    if (!bCore) AddHeading(FText::FromName(Owner), 22);

    const TArray<FFFXSettingDefinition> Settings = Registry->GetSettingsOf(Owner);
    TArray<FName> Pages;
    for (const FFFXSettingDefinition& Definition : Settings) Pages.AddUnique(Definition.Page);

    for (const FName& Page : Pages)
    {
        if (!Page.IsNone()) AddHeading(PageTitle(Page), bCore ? 24 : 18);
        for (const FFFXSettingDefinition& Definition : Settings)
        {
            if (Definition.Page == Page) AddRow(Definition);
        }
    }
}

void UFFXDefaultMenu::AddHeading(const FText& Heading, int32 Size)
{
    UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
    Text->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", Size));
    Text->SetText(Heading);
    Cast<UScrollBoxSlot>(List->AddChild(Text))->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 4.0f));
}

void UFFXDefaultMenu::AddRow(const FFFXSettingDefinition& Definition)
{
    UFFXSettingRow* Row = CreateWidget<UFFXSettingRow>(this, UFFXSettingRow::StaticClass());
    Row->SetName(Definition.DisplayName);
    Row->OnStep.BindWeakLambda(this, [this, Definition](int32 Direction) { Step(Definition, Direction); });

    Cast<UScrollBoxSlot>(List->AddChild(Row))->SetPadding(FMargin(0.0f, 2.0f));
    RowWidgets.Add(Row);
    RowDefinitions.Add(Definition);
}

void UFFXDefaultMenu::RefreshRows()
{
    for (int32 Index = 0; Index < RowDefinitions.Num(); ++Index)
    {
        RowWidgets[Index]->Refresh(ShownText(RowDefinitions[Index]), IsShownAvailable(RowDefinitions[Index]));
    }
    ApplyButton->SetIsEnabled(!Pending.IsEmpty());
}

FFFXSettingValue UFFXDefaultMenu::ShownValue(FName Key) const
{
    if (const FFFXSettingValue* Waiting = Pending.Find(Key)) return *Waiting;
    return Registry.IsValid() ? Registry->GetValue(Key) : FFFXSettingValue();
}

FText UFFXDefaultMenu::ShownText(const FFFXSettingDefinition& Definition) const
{
    const FFFXSettingValue Value = ShownValue(Definition.Key);
    switch (Definition.Kind)
    {
    case EFFXSettingKind::Bool:
        return Value.Bool ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off");
    case EFFXSettingKind::Number:
        return Definition.Units.IsEmpty()
            ? FText::AsNumber(Value.Number)
            : FText::Format(LOCTEXT("NumberWithUnits", "{0} {1}"), FText::AsNumber(Value.Number), Definition.Units);
    case EFFXSettingKind::Choice:
    {
        const FFFXSettingOption* Option = Definition.Options.FindByPredicate([&Value](const FFFXSettingOption& Each) { return Each.Id == Value.Choice; });
        return Option ? Option->Label : FText::FromName(Value.Choice);
    }
    }
    return FText::GetEmpty();
}

bool UFFXDefaultMenu::IsShownAvailable(const FFFXSettingDefinition& Definition) const
{
    const FFFXSettingCondition& Condition = Definition.AvailableWhen;
    return Condition.Key.IsNone() || Condition.Choices.Contains(ShownValue(Condition.Key).Choice);
}

void UFFXDefaultMenu::Step(const FFFXSettingDefinition& Definition, int32 Direction)
{
    if (!Registry.IsValid() || !IsShownAvailable(Definition)) return;

    const FFFXSettingValue Current = Registry->GetValue(Definition.Key);
    FFFXSettingValue Next = ShownValue(Definition.Key);
    switch (Definition.Kind)
    {
    case EFFXSettingKind::Bool:
        Next.Bool = !Next.Bool;
        break;
    case EFFXSettingKind::Number:
    {
        const double Increment = Definition.Step > 0.0 ? Definition.Step : (Definition.Max - Definition.Min) / 20.0;
        Next.Number = FMath::Clamp(Next.Number + Direction * Increment, Definition.Min, Definition.Max);
        break;
    }
    case EFFXSettingKind::Choice:
    {
        int32 Index = Definition.Options.IndexOfByPredicate([&Next](const FFFXSettingOption& Each) { return Each.Id == Next.Choice; });
        for (Index += Direction; Definition.Options.IsValidIndex(Index); Index += Direction)
        {
            const FFFXSettingOption& Option = Definition.Options[Index];
            // Bot: An unchoosable option can still be stepped back to while it is the value, which undoes the change.
            if (!Option.bChoosable && Option.Id != Current.Choice) continue;
            Next.Choice = Option.Id;
            break;
        }
        break;
    }
    }

    if (SameValue(Definition, Next, Current))
    {
        Pending.Remove(Definition.Key);
    }
    else
    {
        Pending.Add(Definition.Key, Next);
    }
    // Bot: Until nothing more drops, since dropping one change can make an earlier row's condition fail.
    for (bool bDropped = true; bDropped;)
    {
        bDropped = false;
        for (const FFFXSettingDefinition& Each : RowDefinitions)
        {
            if (!IsShownAvailable(Each) && Pending.Remove(Each.Key) > 0) bDropped = true;
        }
    }
    RefreshRows();
}

void UFFXDefaultMenu::ApplyPending()
{
    const int32 FocusedRow = RowWidgets.IndexOfByPredicate([](const UFFXSettingRow* Row) { return Row->HasAnyUserFocus(); });
    const FName FocusedKey = RowDefinitions.IsValidIndex(FocusedRow) ? RowDefinitions[FocusedRow].Key : NAME_None;

    // Bot: A refused batch stays pending: the registry has logged which value it refused, and the player can change it.
    if (Registry.IsValid() && Registry->SetValues(Pending)) Pending.Reset();

    // Bot: Rebuilt, since a setting's options can follow its value, like Custom quality or a frame cap from the ini.
    BuildRows();
    const int32 Refocus = RowDefinitions.IndexOfByPredicate([FocusedKey](const FFFXSettingDefinition& Each) { return Each.Key == FocusedKey; });
    UWidget* Target = RowWidgets.IsValidIndex(Refocus) ? RowWidgets[Refocus] : NativeGetDesiredFocusTarget();
    if (Target) Target->SetFocus();
}

#undef LOCTEXT_NAMESPACE
