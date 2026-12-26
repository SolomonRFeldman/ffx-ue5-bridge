#pragma once

#include "CoreMinimal.h"
#include "Art/FFXMenuFont.h"
#include "Art/FFXTextStyle.h"
#include "Rendering/RenderingCommon.h"
#include "Types/SlateEnums.h"

class FSlateWindowElementList;
class FWidgetStyle;
class UFFXMenuArt;
struct FGeometry;
struct FSlateBrush;

// Bot: How far in from its left and right ends a strip fades out.
struct FFXFade
{
    float Left = 0.0f;
    float Right = 0.0f;
    bool bSmooth = false;
};

// Bot: Paints a widget as FFX draws its menus, each call over the one before: strips of colour or of a picture that fade out
// at their ends, pictures, and text in FFX's font. In the widget's own units.
class FFXMenuPainter
{
public:
    FFXMenuPainter(const UFFXMenuArt& InArt, const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer, const FWidgetStyle& Style);

    static FBox2f Box(float X, float Y, float Width, float Height) { return FBox2f(FVector2f(X, Y), FVector2f(X + Width, Y + Height)); }
    static FBox2f Centered(float X, float Y, float Width, float Height) { return Box(X - Width / 2.0f, Y - Height / 2.0f, Width, Height); }

    void Fill(const FBox2f& Area, FColor Color, const FFXFade& Fade = {});
    void Gradient(const FBox2f& Area, FColor Top, FColor Bottom);
    void Picture(const FSlateBrush& Brush, const FBox2f& Area, FColor Tint = FColor::White, const FFXFade& Fade = {});

    // Bot: Its ends, Cap wide in the picture, keep their width as DrawnCap while the middle stretches.
    void Stretched(const FSlateBrush& Brush, const FBox2f& Area, float Cap, float DrawnCap, FColor Tint = FColor::White);

    // Bot: FFX's cursor, swaying, with the tip of its finger at Tip.
    void Cursor(FVector2f Tip, FVector2f CursorSize);

    // Bot: Side by side from the left, each TileWidth wide.
    void Tiled(const FSlateBrush& Brush, const FBox2f& Area, float TileWidth, FColor Tint, const FFXFade& Fade);

    // Bot: Y is the middle of the capitals. Text wider than MaxWidth is squeezed into it; 0 sets no limit.
    void Text(const FString& String, FVector2f Position, FFXTextStyle Style, EHorizontalAlignment Alignment = HAlign_Left, float MaxWidth = 0.0f);

    // Bot: From Position on. Text wider than MaxWidth slides within it to show its end, Seconds after it showed.
    void ScrollingText(const FString& String, FVector2f Position, const FFXTextStyle& Style, float MaxWidth, double Seconds);

    // Bot: What is drawn until PopClip shows only within Area.
    void PushClip(const FBox2f& Area);
    void PopClip();

    // Bot: Blurs everything behind the widget by Radius, in the widget's units.
    void Blur(float Radius);

    // Bot: For what is drawn after it.
    void BlendOpacity(float InOpacity) { Opacity *= InOpacity; }

    FVector2f Size() const;
    FBox2f Whole() const { return FBox2f(FVector2f::ZeroVector, Size()); }

    int32 NextLayer() const { return Layer; }

private:
    struct FVertices
    {
        TArray<FSlateVertex> Vertices;
        TArray<SlateIndex> Indexes;
    };

    void AddColumn(FVertices& Strip, float X, const FBox2f& Area, float U, const FBox2f& UV, FColor Color) const;
    void AddStrip(FVertices& Strip, const FBox2f& Part, const FBox2f& UV, FColor Color, const FBox2f& Whole, const FFXFade& Fade) const;
    void AddLetters(const TArray<FSlateBrush>& Letters, const FString& String, FVector2f TopLeft, const FFXTextStyle& Style, FColor Top, FColor Bottom, FVertices (&Sheets)[FFXMenuFont::SheetCount]) const;
    void Draw(const FSlateBrush* Brush, FVertices& Strip, ESlateBatchDrawFlag Flags = ESlateBatchDrawFlag::None);
    void EngineText(const FString& String, float X, float MiddleY, const FFXTextStyle& Style);
    FColor Faded(FColor Color, float Alpha) const;

    const UFFXMenuArt& Art;
    const FGeometry& Geometry;
    FSlateWindowElementList& Elements;
    int32 Layer;
    float Opacity;
};
