#include "Menu/FFXText.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXMenuFont.h"
#include "Art/FFXMenuPainter.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Widgets/SLeafWidget.h"

class SFFXText : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXText) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, const UFFXMenuArt& InArt, const FFXTextStyle& InStyle)
    {
        Art = &InArt;
        Style = InStyle;
    }

    void SetText(const FString& Text)
    {
        Text.ParseIntoArrayLines(Lines);
        Invalidate(EInvalidateWidgetReason::Layout);
    }

    void SetStyle(const FFXTextStyle& InStyle)
    {
        Style = InStyle;
        Invalidate(EInvalidateWidgetReason::Layout);
    }

    virtual FVector2D ComputeDesiredSize(float) const override
    {
        if (!Art.IsValid() || Lines.IsEmpty()) return FVector2D::ZeroVector;
        const FFXMenuFont Font(*Art);
        float Width = 0.0f;
        for (const FString& Line : Lines) Width = FMath::Max(Width, Font.WidthOf(Line, Style));
        return FVector2D(Width, FFXMenuFont::CapitalHeight(Style) + LinePitch() * (Lines.Num() - 1));
    }

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
        int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
    {
        if (!Art.IsValid()) return LayerId;
        FFXMenuPainter Painter(*Art, AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
        const FFXTextStyle Shown = ShouldBeEnabled(bParentEnabled) ? Style : Style.Unavailable();
        FVector2f Middle(AllottedGeometry.GetLocalSize().X / 2.0f, FFXMenuFont::CapitalHeight(Style) / 2.0f);
        for (const FString& Line : Lines)
        {
            Painter.Text(Line, Middle, Shown, HAlign_Center);
            Middle.Y += LinePitch();
        }
        return Painter.NextLayer();
    }

private:
    float LinePitch() const { return FFXMenuFont::CellHeight * Style.Scale.Y * 1.2f; }

    TWeakObjectPtr<const UFFXMenuArt> Art;
    FFXTextStyle Style;
    TArray<FString> Lines;
};

UFFXText* UFFXText::Make(UUserWidget& Owner, const FFXTextStyle& InStyle, const FText& InText)
{
    UFFXText* Widget = Owner.WidgetTree->ConstructWidget<UFFXText>();
    Widget->Art = &UFFXMenuArt::Of(Owner);
    Widget->Style = InStyle;
    Widget->Text = InText;
    Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Widget;
}

void UFFXText::SetText(const FText& InText)
{
    Text = InText;
    if (Drawn) Drawn->SetText(Text.ToString());
}

void UFFXText::SetStyle(const FFXTextStyle& InStyle)
{
    Style = InStyle;
    if (Drawn) Drawn->SetStyle(Style);
}

TSharedRef<SWidget> UFFXText::RebuildWidget()
{
    Drawn = SNew(SFFXText, *Art, Style);
    Drawn->SetText(Text.ToString());
    return Drawn.ToSharedRef();
}

void UFFXText::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Drawn.Reset();
}
