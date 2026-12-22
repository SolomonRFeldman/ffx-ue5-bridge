#include "Menu/FFXPauseMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "ICommonInputModule.h"
#include "CommonInputSettings.h"
#include "Input/CommonUIInputTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Menu/FFXMenuOption.h"
#include "Menu/FFXSettingsMenu.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#define LOCTEXT_NAMESPACE "FFXPauseMenu"

namespace
{
    // Bot: Of the screen's width and height.
    const FVector2D OptionsPosition(0.05, 0.05);
    const FLinearColor BackdropColor(0.0f, 0.0f, 0.0f, 0.4f);

    void Fill(UOverlaySlot* Slot)
    {
        Slot->SetHorizontalAlignment(HAlign_Fill);
        Slot->SetVerticalAlignment(VAlign_Fill);
    }
}

void UFFXPauseMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (const UInputAction* Click = ICommonInputModule::GetSettings().GetEnhancedInputClickAction())
    {
        RegisterUIActionBinding(FBindUIActionArgs(Click, false, FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::HandleSelectAction)));
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: CommonUI has no click action: set Enhanced Input Click Action in its input data."));
    }

    UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
    AddOption(*Column, LOCTEXT("Resume", "Resume"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::Resume));
    AddOption(*Column, LOCTEXT("Settings", "Settings"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::OpenSettings));
    AddOption(*Column, LOCTEXT("Quit", "Quit"), FSimpleDelegate::CreateUObject(this, &UFFXPauseMenu::Quit));

    UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    UCanvasPanelSlot* ColumnSlot = Canvas->AddChildToCanvas(Column);
    ColumnSlot->SetAnchors(FAnchors(OptionsPosition.X, OptionsPosition.Y));
    ColumnSlot->SetPosition(FVector2D::ZeroVector);
    ColumnSlot->SetAutoSize(true);

    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(BackdropColor);
    Backdrop->SetPadding(FMargin(0.0f));
    Backdrop->SetContent(Canvas);
    OptionsScreen = Backdrop;

    Screens = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>();
    Screens->SetTransitionDuration(0.0f);
    Screens->OnDisplayedWidgetChanged().AddUObject(this, &UFFXPauseMenu::HandleScreenChanged);

    UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
    Fill(Root->AddChildToOverlay(OptionsScreen));
    Fill(Root->AddChildToOverlay(Screens));
    WidgetTree->RootWidget = Root;

    // Bot: A click beside the options focuses the menu, which hands focus back to an option, so the keys keep working.
    SetIsFocusable(true);
}

void UFFXPauseMenu::AddOption(UVerticalBox& Column, const FText& Label, FSimpleDelegate OnChosen)
{
    UFFXMenuOption* Option = CreateWidget<UFFXMenuOption>(this, UFFXMenuOption::StaticClass());
    Option->SetLabel(Label);
    Option->OnChosen = MoveTemp(OnChosen);
    Column.AddChildToVerticalBox(Option)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
    Options.Add(Option);
}

UWidget* UFFXPauseMenu::NativeGetDesiredFocusTarget() const
{
    return LastChosen.IsValid() ? LastChosen.Get() : Options[0].Get();
}

FReply UFFXPauseMenu::NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent)
{
    return FReply::Handled().SetUserFocus(NativeGetDesiredFocusTarget()->TakeWidget(), InFocusEvent.GetCause());
}

void UFFXPauseMenu::HandleSelectAction()
{
    const TObjectPtr<UFFXMenuOption>* Focused = Options.FindByPredicate([](const UFFXMenuOption* Option) { return Option->HasAnyUserFocus(); });
    if (Focused) (*Focused)->Choose();
}

void UFFXPauseMenu::OpenSettings()
{
    LastChosen = Options[1];
    Screens->AddWidget(UFFXSettingsMenu::StaticClass());
}

void UFFXPauseMenu::HandleScreenChanged(UCommonActivatableWidget* Screen)
{
    OptionsScreen->SetVisibility(Screen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (!Screen && IsActivated()) NativeGetDesiredFocusTarget()->SetFocus();
}

void UFFXPauseMenu::Quit()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

#undef LOCTEXT_NAMESPACE
