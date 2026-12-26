#pragma once

#include "CoreMinimal.h"

class FFXMenuPainter;
struct FSlateBrush;

// Bot: The purple window FFX's own menus ask and tell in.
namespace FFXWindow
{
    void Draw(FFXMenuPainter& Painter, const FSlateBrush& Background, const FBox2f& Window);
}
