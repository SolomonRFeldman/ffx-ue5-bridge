#include "Menu/FFXMenuPage.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Menu/FFXFittedPage.h"

UWidget* FFXMenuPage::FitToScreen(UWidgetTree& Tree, UWidget& Page)
{
    USizeBox* Box = Tree.ConstructWidget<USizeBox>();
    Box->SetWidthOverride(Size.X);
    Box->SetHeightOverride(Size.Y);
    Box->SetContent(&Page);

    UFFXFittedPage* Fitted = Tree.ConstructWidget<UFFXFittedPage>();
    Fitted->SetStretch(EStretch::ScaleToFit);
    Fitted->SetContent(Box);
    return Fitted;
}

void FFXMenuPage::Place(UCanvasPanel& Page, UWidget& Widget, FVector2D Position, FVector2D WidgetSize, FVector2D Alignment)
{
    UCanvasPanelSlot* Slot = Page.AddChildToCanvas(&Widget);
    Slot->SetPosition(Position);
    Slot->SetAlignment(Alignment);
    if (WidgetSize.IsZero()) Slot->SetAutoSize(true);
    else Slot->SetSize(WidgetSize);
}

void FFXMenuPage::Fill(UOverlay& Layers, UWidget& Widget)
{
    UOverlaySlot* Slot = Layers.AddChildToOverlay(&Widget);
    Slot->SetHorizontalAlignment(HAlign_Fill);
    Slot->SetVerticalAlignment(VAlign_Fill);
}
