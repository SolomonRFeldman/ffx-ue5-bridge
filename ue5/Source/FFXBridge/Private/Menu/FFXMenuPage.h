#pragma once

#include "CoreMinimal.h"

class UCanvasPanel;
class UOverlay;
class UWidget;
class UWidgetTree;

// Bot: The page the menus are laid out on, fitted to the screen whatever its size. FFX's pictures keep their proportions.
namespace FFXMenuPage
{
    inline const FVector2D Size(2560.0, 1440.0);

    UWidget* FitToScreen(UWidgetTree& Tree, UWidget& Page);

    // Bot: Without a size the widget takes the one it asks for. The alignment is the point of it that Position places.
    void Place(UCanvasPanel& Page, UWidget& Widget, FVector2D Position, FVector2D Size = FVector2D::ZeroVector, FVector2D Alignment = FVector2D::ZeroVector);

    // Bot: Over what Layers already holds, as large as it is.
    void Fill(UOverlay& Layers, UWidget& Widget);
}
