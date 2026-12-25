#include "Menu/FFXSettingsPage.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXMenuPainter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Menu/FFXDrawing.h"
#include "Menu/FFXMenuMotion.h"
#include "Menu/FFXMenuPage.h"
#include "Menu/FFXMenuTabButton.h"

namespace
{
    constexpr float HelpWidth = 2050.0f;

    constexpr float StripLeft = 281.0f;
    constexpr float StripTop = 204.0f;
    constexpr float StripWidth = 2000.0f;
    const FFXFade StripFade{330.0f, 330.0f};
    // Bot: FFX darkens the marble it puts behind its tabs.
    const FColor MarbleTint(79, 79, 79, 237);
    constexpr float MarbleWidth = 341.0f;

    constexpr float TabsMiddle = 1280.0f;
    constexpr float WidestTabPitch = 300.0f;
    constexpr float TabsWidth = 1500.0f;
    constexpr float TabTextY = 237.0f;

    constexpr float UpperRuleY = 299.0f;
    constexpr float LowerRuleY = 1253.0f;

    void PaintRule(FFXMenuPainter& Painter, float Y)
    {
        Painter.Fill(FFXMenuPainter::Box(StripLeft, Y, StripWidth, 1.0f), FColor(0, 0, 0, 90));
        Painter.Fill(FFXMenuPainter::Box(StripLeft, Y + 1.0f, StripWidth, 1.0f), FColor(255, 255, 255, 80));
    }
}

void UFFXSettingsPage::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    Art = &UFFXMenuArt::Of(*this);
    TabButtons = WidgetTree->ConstructWidget<UCanvasPanel>();

    UCanvasPanel* Layers = WidgetTree->ConstructWidget<UCanvasPanel>();
    UFFXDrawing* Drawing = UFFXDrawing::Make(*this, UFFXDrawing::FDraw::CreateUObject(this, &UFFXSettingsPage::Draw));
    FFXMenuPage::Place(*Layers, *Drawing, FVector2D::ZeroVector, FFXMenuPage::Size);
    FFXMenuPage::Place(*Layers, *TabButtons, FVector2D::ZeroVector, FFXMenuPage::Size);
    WidgetTree->RootWidget = Layers;
}

void UFFXSettingsPage::SetHelp(const FText& InHelp)
{
    const FString Shown = InHelp.ToString();
    if (Shown == Help) return;
    Help = Shown;
    HelpShownAt = FFXMenuMotion::Now();
}

void UFFXSettingsPage::SetTabs(TConstArrayView<FText> Titles)
{
    Tabs.Reset();
    for (const FText& Title : Titles) Tabs.Add(Title.ToString());

    TabButtons->ClearChildren();
    for (int32 Index = 0; Index < Tabs.Num(); ++Index)
    {
        UFFXMenuTabButton* Button = WidgetTree->ConstructWidget<UFFXMenuTabButton>();
        Button->Index = Index;
        Button->OnPicked.BindWeakLambda(this, [this](int32 Picked) { OnTabPicked.ExecuteIfBound(Picked); });
        FFXMenuPage::Place(*TabButtons, *Button, FVector2D(TabMiddle(Index), StripTop), FVector2D(TabPitch(), 76.0), FVector2D(0.5, 0.0));
    }
}

float UFFXSettingsPage::TabPitch() const
{
    return FMath::Min(WidestTabPitch, TabsWidth / FMath::Max(1, Tabs.Num()));
}

float UFFXSettingsPage::TabMiddle(int32 Index) const
{
    return TabsMiddle + TabPitch() * (Index - (Tabs.Num() - 1) / 2.0f);
}

void UFFXSettingsPage::Draw(FFXMenuPainter& Painter) const
{
    Painter.Picture(Art->Background, FFXMenuPainter::Box(0.0f, 0.0f, FFXMenuPage::Size.X, FFXMenuPage::Size.Y));
    PaintHelp(Painter);
    PaintTabs(Painter);
    PaintRule(Painter, UpperRuleY);
    PaintRule(Painter, LowerRuleY);
}

void UFFXSettingsPage::PaintHelp(FFXMenuPainter& Painter) const
{
    // Bot: The fade takes the strip out before its end.
    const FBox2f Strip = FFXMenuPainter::Box(193.0f, 129.0f, 1850.0f, 73.0f);
    FSlateBrush Shown = Art->HelpStrip;
    if (Shown.GetResourceObject())
    {
        const FBox2f UV = Shown.GetUVRegion();
        Shown.SetUVRegion(FBox2f(UV.Min, FVector2f(FMath::Lerp(UV.Min.X, UV.Max.X, 1850.0f / 2133.0f), UV.Max.Y)));
    }
    Painter.Picture(Shown, Strip, FColor::White, {0.0f, 1850.0f});
    Painter.Picture(Art->HelpLabel, FFXMenuPainter::Box(183.0f, 93.0f, 118.0f, 49.5f));
    Painter.ScrollingText(Help, FVector2f(311.0f, 161.0f), FFXTextStyle::Help(), HelpWidth, FFXMenuMotion::Now() - HelpShownAt);
}

void UFFXSettingsPage::PaintTabs(FFXMenuPainter& Painter) const
{
    const auto Line = [&Painter](float Top, float Height, FColor Color)
    {
        Painter.Fill(FFXMenuPainter::Box(StripLeft, StripTop + Top, StripWidth, Height), Color, StripFade);
    };
    Painter.Tiled(Art->TabMarble, FFXMenuPainter::Box(StripLeft, StripTop, StripWidth, 65.0f), MarbleWidth, MarbleTint, StripFade);
    Line(0.0f, 1.0f, FColor(0, 0, 0, 237));
    Line(1.0f, 2.0f, FColor(170, 170, 170, 237));
    Line(65.0f, 4.0f, FColor::Black);
    Line(69.0f, 7.0f, FColor(0, 0, 0, 74));

    for (int32 Index = 0; Index < Tabs.Num(); ++Index)
    {
        const float Middle = TabMiddle(Index);
        Painter.Text(Tabs[Index], FVector2f(Middle, TabTextY), FFXTextStyle::List(), HAlign_Center, TabPitch() - 40.0f);
        if (Index == ActiveTab) Painter.Picture(Art->TabUnderline, FFXMenuPainter::Box(Middle - 150.0f, 256.0f, 300.0f, 18.0f));
        if (Index + 1 < Tabs.Num()) Painter.Picture(Art->TabDivider, FFXMenuPainter::Box(Middle + TabPitch() / 2.0f - 20.0f, 218.0f, 40.0f, 42.0f));
    }
}
