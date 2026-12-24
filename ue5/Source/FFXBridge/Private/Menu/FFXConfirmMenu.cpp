#include "Menu/FFXConfirmMenu.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXMenuPainter.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSettings.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "ICommonInputModule.h"
#include "Menu/FFXDrawing.h"
#include "Menu/FFXMenuKeys.h"
#include "Menu/FFXMenuOption.h"
#include "Menu/FFXMenuPage.h"
#include "Menu/FFXMenuSounds.h"
#include "Menu/FFXText.h"

namespace
{
    const FMargin WindowPadding(72.0f, 62.0f, 72.0f, 38.0f);
    constexpr float GapAboveDetail = 44.0f;
    constexpr float GapAboveAnswers = 40.0f;

    // Bot: As FFX's code draws it.
    const FColor WindowTop(69, 44, 143, 192);
    const FColor WindowBottom(38, 24, 80, 192);
    const FColor WindowShadow(26, 26, 26, 128);
    const FColor WindowStone(255, 255, 255, 128);
    constexpr float ShadowOffset = 8.0f;

    // Bot: Measured from the window's edge inward.
    struct FFrameLine
    {
        float Inset;
        float Width;
        FColor Color;
    };
    const FFrameLine FrameLines[] = {{0.0f, 1.0f, FColor(40, 36, 50, 204)}, {1.0f, 2.0f, FColor(200, 190, 220, 160)}, {7.0f, 2.0f, FColor(190, 180, 215, 96)}};

    void DrawWindow(FFXMenuPainter& Painter, const FSlateBrush& Background)
    {
        const FVector2f Size = Painter.Size();
        const FBox2f Window = FFXMenuPainter::Box(0.0f, 0.0f, Size.X, Size.Y);
        Painter.Fill(Window.ShiftBy(FVector2f(ShadowOffset)), WindowShadow);

        // Bot: The menu background's stone, as large as it is there.
        FSlateBrush Stone = Background;
        const FBox2f UV = Background.GetUVRegion();
        Stone.SetUVRegion(FBox2f(UV.Min, UV.Min + UV.GetSize() * Size / FVector2f(FFXMenuPage::Size)));
        Painter.Picture(Stone, Window, WindowStone);
        Painter.Gradient(Window, WindowTop, WindowBottom);

        for (const FFrameLine& Line : FrameLines)
        {
            const float Width = Size.X - Line.Inset * 2.0f;
            const float Height = Size.Y - (Line.Inset + Line.Width) * 2.0f;
            for (const float Y : {Line.Inset, Size.Y - Line.Inset - Line.Width}) Painter.Fill(FFXMenuPainter::Box(Line.Inset, Y, Width, Line.Width), Line.Color);
            for (const float X : {Line.Inset, Size.X - Line.Inset - Line.Width}) Painter.Fill(FFXMenuPainter::Box(X, Line.Inset + Line.Width, Line.Width, Height), Line.Color);
        }
    }
}

void UFFXConfirmMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    YesOption = AddOption(FText::GetEmpty(), FSimpleDelegate::CreateUObject(this, &UFFXConfirmMenu::Answer, true));
    NoOption = AddOption(FText::GetEmpty(), FSimpleDelegate::CreateUObject(this, &UFFXConfirmMenu::Answer, false));
    Keys = &UFFXMenuKeys::Of(*this);
    Keys->OnChanged.AddUObject(this, &UFFXConfirmMenu::ShowKeys);
    ShowKeys();
}

UWidget* UFFXConfirmMenu::BuildScreen()
{
    QuestionText = UFFXText::Make(*this, FFXTextStyle::Help());
    DetailText = UFFXText::Make(*this, FFXTextStyle::Help());
    OptionsRow = WidgetTree->ConstructWidget<UHorizontalBox>();

    UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>();
    const TPair<UWidget*, float> GapsAbove[] = {{QuestionText, 0.0f}, {DetailText, GapAboveDetail}, {OptionsRow, GapAboveAnswers}};
    for (const TPair<UWidget*, float>& Each : GapsAbove)
    {
        UVerticalBoxSlot* LineSlot = Lines->AddChildToVerticalBox(Each.Key);
        LineSlot->SetHorizontalAlignment(HAlign_Center);
        LineSlot->SetPadding(FMargin(0.0f, Each.Value, 0.0f, 0.0f));
    }

    UOverlay* Window = WidgetTree->ConstructWidget<UOverlay>();
    UOverlaySlot* DrawingSlot = Window->AddChildToOverlay(UFFXDrawing::Make(*this, UFFXDrawing::FDraw::CreateWeakLambda(this, [this](FFXMenuPainter& Painter)
    {
        DrawWindow(Painter, UFFXMenuArt::Of(*this).Background);
    })));
    DrawingSlot->SetHorizontalAlignment(HAlign_Fill);
    DrawingSlot->SetVerticalAlignment(VAlign_Fill);
    Window->AddChildToOverlay(Lines)->SetPadding(WindowPadding);

    Page = WidgetTree->ConstructWidget<UCanvasPanel>();
    FFXMenuPage::Place(*Page, *Window, FFXMenuPage::Size / 2.0, FVector2D::ZeroVector, FVector2D(0.5, 0.5));

    // Bot: Clear, as FFX's window stands out by itself, but it keeps the mouse off that menu.
    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
    Backdrop->SetBrushColor(FLinearColor::Transparent);
    Backdrop->SetPadding(FMargin(0.0f));
    Backdrop->SetContent(FFXMenuPage::FitToScreen(*WidgetTree, *Page));
    return Backdrop;
}

void UFFXConfirmMenu::PlaceOption(UFFXMenuOption& Option)
{
    Option.CenterLabel();
    OptionsRow->AddChildToHorizontalBox(&Option);
}

void UFFXConfirmMenu::Ask(FFXConfirmation InConfirmation)
{
    Confirmation = MoveTemp(InConfirmation);
    QuestionText->SetText(Confirmation.Question);
    DetailText->SetText(Confirmation.Detail);
    DetailText->SetVisibility(Confirmation.Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    YesOption->SetLabel(Confirmation.Yes);
    NoOption->SetLabel(Confirmation.No);
    StartOn(Confirmation.bStartOnYes ? *YesOption : *NoOption);
}

void UFFXConfirmMenu::Answer(bool bYes)
{
    // Bot: Taken first, since the answer can ask the next question in this same menu.
    const TFunction<void()> OnAnswer = MoveTemp(bYes ? Confirmation.OnYes : Confirmation.OnNo);
    DeactivateWidget();
    if (OnAnswer) OnAnswer();
}

void UFFXConfirmMenu::ShowKeys()
{
    const UCommonInputSettings& Actions = ICommonInputModule::GetSettings();
    const bool bGamepad = Keys->IsGamepadInUse();
    YesOption->SetKey(bGamepad ? Keys->KeyOf(Actions.GetEnhancedInputClickAction(), true) : FKey());
    NoOption->SetKey(bGamepad ? Keys->KeyOf(Actions.GetEnhancedInputBackAction(), true) : FKey());
    for (UFFXMenuOption* Option : {YesOption.Get(), NoOption.Get()}) Option->SetCursorShown(!bGamepad);
}

void UFFXConfirmMenu::HandleSelectAction()
{
    if (Keys->IsGamepadInUse()) YesOption->Choose();
    else Super::HandleSelectAction();
}

void UFFXConfirmMenu::HandlePauseAction()
{
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Cancel);
    DeactivateWidget();
}

bool UFFXConfirmMenu::NativeOnHandleBackAction()
{
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Cancel);
    if (Keys->IsGamepadInUse()) Answer(false);
    else DeactivateWidget();
    return true;
}

FNavigationReply UFFXConfirmMenu::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
    if (Keys->IsGamepadInUse()) return FNavigationReply::Explicit(nullptr);

    // Bot: Never by position, which would reach the menu behind.
    switch (InNavigationEvent.GetNavigationType())
    {
    case EUINavigation::Left: return FNavigationReply::Explicit(YesOption->TakeWidget());
    case EUINavigation::Right: return FNavigationReply::Explicit(NoOption->TakeWidget());
    default: return FNavigationReply::Explicit(nullptr);
    }
}
