#include "Menu/FFXOptionsMenu.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSettings.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "ICommonInputModule.h"
#include "Input/CommonUIInputTypes.h"
#include "Menu/FFXMenuOption.h"
#include "Styling/CoreStyle.h"

namespace
{
    // Bot: Of the screen's width and height.
    const FVector2D OptionsPosition(0.05, 0.05);
    const FLinearColor OptionsBackdropColor(0.0f, 0.0f, 0.0f, 0.4f);
}

void UFFXOptionsMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (const UInputAction* Click = ICommonInputModule::GetSettings().GetEnhancedInputClickAction())
    {
        RegisterUIActionBinding(FBindUIActionArgs(Click, false, FSimpleDelegate::CreateUObject(this, &UFFXOptionsMenu::HandleSelectAction)));
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: CommonUI has no click action: set Enhanced Input Click Action in its input data."));
    }

    Column = WidgetTree->ConstructWidget<UVerticalBox>();

    UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    UCanvasPanelSlot* ColumnSlot = Canvas->AddChildToCanvas(Column);
    ColumnSlot->SetAnchors(FAnchors(OptionsPosition.X, OptionsPosition.Y));
    ColumnSlot->SetPosition(FVector2D::ZeroVector);
    ColumnSlot->SetAutoSize(true);

    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(OptionsBackdropColor);
    Backdrop->SetPadding(FMargin(0.0f));
    Backdrop->SetContent(Canvas);
    OptionsScreen = Backdrop;
    WidgetTree->RootWidget = OptionsScreen;

    // Bot: A click beside the options focuses the menu, which hands focus back to an option, so the keys keep working.
    SetIsFocusable(true);
}

void UFFXOptionsMenu::AddHeading(const FText& Heading)
{
    UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
    Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 28));
    Text->SetText(Heading);
    // Bot: Makes a heading of two lines as tall as two options.
    Column->AddChildToVerticalBox(Text)->SetPadding(FMargin(16.0f, 6.0f, 0.0f, 34.0f));
}

void UFFXOptionsMenu::AddOption(const FText& Label, FSimpleDelegate OnChosen)
{
    UFFXMenuOption* Option = CreateWidget<UFFXMenuOption>(this, UFFXMenuOption::StaticClass());
    Option->SetLabel(Label);
    Option->OnChosen.BindWeakLambda(this, [this, Option, OnChosen = MoveTemp(OnChosen)]
    {
        LastChosen = Option;
        OnChosen.ExecuteIfBound();
    });
    Column->AddChildToVerticalBox(Option)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
    Options.Add(Option);
}

UWidget* UFFXOptionsMenu::NativeGetDesiredFocusTarget() const
{
    return LastChosen.IsValid() ? LastChosen.Get() : Options[0].Get();
}

FReply UFFXOptionsMenu::NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent)
{
    return FReply::Handled().SetUserFocus(NativeGetDesiredFocusTarget()->TakeWidget(), InFocusEvent.GetCause());
}

void UFFXOptionsMenu::HandleSelectAction()
{
    const TObjectPtr<UFFXMenuOption>* Focused = Options.FindByPredicate([](const UFFXMenuOption* Option) { return Option->HasAnyUserFocus(); });
    if (Focused) (*Focused)->Choose();
}
