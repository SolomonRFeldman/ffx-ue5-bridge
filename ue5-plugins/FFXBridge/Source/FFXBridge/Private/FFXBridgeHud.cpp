#include "FFXBridgeHud.h"
#include "Engine/Canvas.h"

static constexpr float FFX_UI_WIDTH = 512.0f;
static constexpr float FFX_UI_HEIGHT = 416.0f;

static const FLinearColor ShapeColors[] = {
    FLinearColor(1.0f, 0.2f, 0.2f, 0.4f), // menu 0
    FLinearColor(0.2f, 1.0f, 0.2f, 0.4f),
    FLinearColor(0.2f, 0.2f, 1.0f, 0.4f),
    FLinearColor(1.0f, 1.0f, 0.2f, 0.4f),
    FLinearColor(1.0f, 0.2f, 1.0f, 0.4f),
    FLinearColor(0.2f, 1.0f, 1.0f, 0.4f),
    FLinearColor(1.0f, 0.6f, 0.2f, 0.4f),
    FLinearColor(0.6f, 0.2f, 1.0f, 0.4f),
};

void AFFXBridgeHud::DrawHUD()
{
    Super::DrawHUD();

    if (!Reader)
        return;

    FFXUIElement Elements[256];
    int32 Count = Reader->ScanUIElements(Elements, 256);
    if (Count == 0)
        return;

    float ScaleX = Canvas ? Canvas->SizeX / FFX_UI_WIDTH : 1.0f;
    float ScaleY = Canvas ? Canvas->SizeY / FFX_UI_HEIGHT : 1.0f;

    for (int32 i = 0; i < Count; i++)
    {
        if (Elements[i].Kind == FFX_EK_SHAPE)
            DrawElement(Elements[i], ScaleX, ScaleY);
    }
}

FLinearColor AFFXBridgeHud::GetColorForElement(const FFXUIElement& Elem) const
{
    int32 Index = Elem.Arg0 % 8;
    return ShapeColors[Index];
}

void AFFXBridgeHud::DrawElement(const FFXUIElement& Elem, float ScaleX, float ScaleY)
{
    float X = Elem.A0 * ScaleX;
    float Y = Elem.A1 * ScaleY;
    float W = Elem.A2 * ScaleX;
    float H = Elem.A3 * ScaleY;

    FLinearColor FillColor = GetColorForElement(Elem);
    FLinearColor BorderColor(0.0f, 0.0f, 0.0f, 1.0f);

    DrawRect(FillColor, X, Y, W, H);

    float T = 1.5f;
    DrawLine(X, Y, X + W, Y, BorderColor, T);
    DrawLine(X + W, Y, X + W, Y + H, BorderColor, T);
    DrawLine(X + W, Y + H, X, Y + H, BorderColor, T);
    DrawLine(X, Y + H, X, Y, BorderColor, T);
}
