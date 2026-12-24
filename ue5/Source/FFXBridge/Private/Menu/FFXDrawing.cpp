#include "Menu/FFXDrawing.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXMenuPainter.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Widgets/SLeafWidget.h"

class SFFXDrawing : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXDrawing) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&, const UFFXMenuArt& InArt, const UFFXDrawing::FDraw& InDraw)
    {
        Art = &InArt;
        Draw = InDraw;
        ForceVolatile(true);
    }

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
        int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
    {
        if (!Art.IsValid()) return LayerId;
        FFXMenuPainter Painter(*Art, AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
        Draw.ExecuteIfBound(Painter);
        return Painter.NextLayer();
    }

private:
    TWeakObjectPtr<const UFFXMenuArt> Art;
    UFFXDrawing::FDraw Draw;
};

UFFXDrawing* UFFXDrawing::Make(UUserWidget& Owner, FDraw InDraw)
{
    UFFXDrawing* Widget = Owner.WidgetTree->ConstructWidget<UFFXDrawing>();
    Widget->Art = &UFFXMenuArt::Of(Owner);
    Widget->Draw = MoveTemp(InDraw);
    Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Widget;
}

TSharedRef<SWidget> UFFXDrawing::RebuildWidget()
{
    return SNew(SFFXDrawing, *Art, Draw);
}
