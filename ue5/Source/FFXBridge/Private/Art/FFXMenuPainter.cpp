#include "Art/FFXMenuPainter.h"

#include "Art/FFXMenuArt.h"
#include "Art/FFXMenuFont.h"
#include "Art/FFXMenuMotion.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Clipping.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Styling/WidgetStyle.h"

namespace
{
    // Bot: A smooth fade is drawn as this many straight ones.
    constexpr int32 SmoothFadeSteps = 8;

    // Bot: FFX's glyphs are thin at the edges; drawn twice they weigh what they do in its menus.
    constexpr int32 LetterPasses = 2;

    constexpr float LettersStart = 2.0f;
    const FVector2f DropShadow[] = {{3.0f, 3.0f}};
    const FVector2f Outline[] = {{-3.0f, 0.0f}, {3.0f, 0.0f}, {0.0f, -3.0f}, {0.0f, 3.0f}, {-2.0f, -2.0f}, {2.0f, 2.0f}, {-2.0f, 2.0f}, {2.0f, -2.0f}};
    // Bot: Room for the outline past either end of a text's width.
    constexpr float TextOverhang = 6.0f;

    float FadeAt(float X, const FBox2f& Whole, const FFXFade& Fade)
    {
        const float Left = Fade.Left > 0.0f ? FMath::Clamp((X - Whole.Min.X) / Fade.Left, 0.0f, 1.0f) : 1.0f;
        const float Right = Fade.Right > 0.0f ? FMath::Clamp((Whole.Max.X - X) / Fade.Right, 0.0f, 1.0f) : 1.0f;
        return Fade.bSmooth ? FMath::SmoothStep(0.0f, 1.0f, Left) * FMath::SmoothStep(0.0f, 1.0f, Right) : FMath::Min(Left, Right);
    }

    FBox2f PartOf(const FBox2f& UV, float FromU, float ToU)
    {
        const float Width = UV.Max.X - UV.Min.X;
        return FBox2f(FVector2f(UV.Min.X + Width * FromU, UV.Min.Y), FVector2f(UV.Min.X + Width * ToU, UV.Max.Y));
    }
}

FFXMenuPainter::FFXMenuPainter(const UFFXMenuArt& InArt, const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer, const FWidgetStyle& Style)
    : Art(InArt)
    , Geometry(InGeometry)
    , Elements(InElements)
    , Layer(InLayer)
    , Opacity(Style.GetColorAndOpacityTint().A)
{
}

FColor FFXMenuPainter::Faded(FColor Color, float Alpha) const
{
    return Color.WithAlpha(FMath::RoundToInt32(Color.A * Alpha * Opacity));
}

void FFXMenuPainter::AddColumn(FVertices& Strip, float X, const FBox2f& Area, float U, const FBox2f& UV, FColor Color) const
{
    const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
    Strip.Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Area.Min.Y), FVector2f(U, UV.Min.Y), Color));
    Strip.Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Area.Max.Y), FVector2f(U, UV.Max.Y), Color));
}

void FFXMenuPainter::AddStrip(FVertices& Strip, const FBox2f& Part, const FBox2f& UV, FColor Color, const FBox2f& Whole, const FFXFade& Fade) const
{
    TArray<float> Columns = {Part.Min.X, Part.Max.X};
    const int32 Steps = Fade.bSmooth ? SmoothFadeSteps : 1;
    for (int32 Step = 0; Step <= Steps; ++Step)
    {
        for (const float X : {Whole.Min.X + Fade.Left * Step / Steps, Whole.Max.X - Fade.Right * Step / Steps})
        {
            if (X > Part.Min.X && X < Part.Max.X) Columns.AddUnique(X);
        }
    }
    Columns.Sort();

    for (int32 Index = 0; Index < Columns.Num(); ++Index)
    {
        const float X = Columns[Index];
        const float U = FMath::Lerp(UV.Min.X, UV.Max.X, (X - Part.Min.X) / (Part.Max.X - Part.Min.X));
        const SlateIndex First = Strip.Vertices.Num();
        AddColumn(Strip, X, Part, U, UV, Faded(Color, FadeAt(X, Whole, Fade)));
        if (Index > 0) Strip.Indexes.Append({First - 2, First, First - 1, First - 1, First, First + 1});
    }
}

void FFXMenuPainter::Draw(const FSlateBrush* Brush, FVertices& Strip, ESlateBatchDrawFlag Flags)
{
    if (Strip.Vertices.IsEmpty() || (Brush && !Brush->GetResourceObject())) return;
    const FSlateResourceHandle Handle = Brush ? FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush) : FSlateResourceHandle();
    FSlateDrawElement::MakeCustomVerts(Elements, Layer++, Handle, Strip.Vertices, Strip.Indexes, nullptr, 0, 0, ESlateDrawEffect::None, Flags);
}

void FFXMenuPainter::Fill(const FBox2f& Area, FColor Color, const FFXFade& Fade)
{
    FVertices Strip;
    AddStrip(Strip, Area, FBox2f(FVector2f::ZeroVector, FVector2f::UnitVector), Color, Area, Fade);
    Draw(nullptr, Strip);
}

void FFXMenuPainter::Gradient(const FBox2f& Area, FColor Top, FColor Bottom)
{
    FVertices Strip;
    AddStrip(Strip, Area, FBox2f(FVector2f::ZeroVector, FVector2f::UnitVector), Top, Area, {});
    // Bot: Each column is its top corner, then its bottom one.
    for (int32 Index = 1; Index < Strip.Vertices.Num(); Index += 2) Strip.Vertices[Index].Color = Faded(Bottom, 1.0f);
    Draw(nullptr, Strip);
}

void FFXMenuPainter::Picture(const FSlateBrush& Brush, const FBox2f& Area, FColor Tint, const FFXFade& Fade)
{
    FVertices Strip;
    AddStrip(Strip, Area, Brush.GetUVRegion(), Tint, Area, Fade);
    Draw(&Brush, Strip);
}

void FFXMenuPainter::Stretched(const FSlateBrush& Brush, const FBox2f& Area, float Cap, float DrawnCap, FColor Tint)
{
    const float CapU = Cap / Brush.ImageSize.X;
    const FBox2f UV = Brush.GetUVRegion();
    const float Left = Area.Min.X + DrawnCap;
    const float Right = Area.Max.X - DrawnCap;

    FVertices Strip;
    AddStrip(Strip, FBox2f(Area.Min, FVector2f(Left, Area.Max.Y)), PartOf(UV, 0.0f, CapU), Tint, Area, {});
    AddStrip(Strip, FBox2f(FVector2f(Left, Area.Min.Y), FVector2f(Right, Area.Max.Y)), PartOf(UV, CapU, 1.0f - CapU), Tint, Area, {});
    AddStrip(Strip, FBox2f(FVector2f(Right, Area.Min.Y), Area.Max), PartOf(UV, 1.0f - CapU, 1.0f), Tint, Area, {});
    Draw(&Brush, Strip);
}

void FFXMenuPainter::Cursor(FVector2f Tip, FVector2f CursorSize)
{
    Picture(Art.Cursor, Box(Tip.X - CursorSize.X + FFXMenuMotion::CursorSway(), Tip.Y - CursorSize.Y / 2.0f, CursorSize.X, CursorSize.Y));
}

void FFXMenuPainter::Tiled(const FSlateBrush& Brush, const FBox2f& Area, float TileWidth, FColor Tint, const FFXFade& Fade)
{
    FVertices Strip;
    for (float X = Area.Min.X; X < Area.Max.X; X += TileWidth)
    {
        const float End = FMath::Min(X + TileWidth, Area.Max.X);
        AddStrip(Strip, FBox2f(FVector2f(X, Area.Min.Y), FVector2f(End, Area.Max.Y)), PartOf(Brush.GetUVRegion(), 0.0f, (End - X) / TileWidth), Tint, Area, Fade);
    }
    Draw(&Brush, Strip);
}

void FFXMenuPainter::Text(const FString& String, FVector2f Position, FFXTextStyle Style, EHorizontalAlignment Alignment, float MaxWidth)
{
    const FFXMenuFont Font(Art);
    const float FullWidth = Font.WidthOf(String, Style);
    if (FullWidth <= 0.0f) return;
    const float Squeeze = MaxWidth > 0.0f ? FMath::Min(1.0f, MaxWidth / FullWidth) : 1.0f;
    const float Width = FullWidth * Squeeze;
    const float X = Position.X - (Alignment == HAlign_Center ? Width / 2.0f : Alignment == HAlign_Right ? Width : 0.0f);
    if (!Font.HasEvery(String))
    {
        EngineText(String, X, Position.Y, Style.Scaled(Squeeze));
        return;
    }
    Style.Scale.X *= Squeeze;
    Style.Tracking *= Squeeze;

    const FVector2f TopLeft(X + LettersStart, Position.Y - (FFXMenuFont::CapitalsTop + FFXMenuFont::CapitalsBottom) / 2.0f * Style.Scale.Y);
    FVertices ShadowVertices[FFXMenuFont::SheetCount];
    FVertices LetterVertices[FFXMenuFont::SheetCount];
    const TConstArrayView<FVector2f> Offsets = Style.bOutlined ? TConstArrayView<FVector2f>(Outline) : TConstArrayView<FVector2f>(DropShadow);
    for (const FVector2f& Offset : Offsets) AddLetters(Art.Shadows, String, TopLeft + Offset, Style, Style.Shadow, Style.Shadow, ShadowVertices);
    AddLetters(Art.Letters, String, TopLeft, Style, Style.Top, Style.Bottom, LetterVertices);
    // Bot: Tiled, as the margin of a sheet's first column is the empty end of its rows.
    for (int32 Sheet = 0; Sheet < FFXMenuFont::SheetCount; ++Sheet) Draw(&Art.Shadows[Sheet], ShadowVertices[Sheet], ESlateBatchDrawFlag::TileU);
    for (int32 Sheet = 0; Sheet < FFXMenuFont::SheetCount; ++Sheet) Draw(&Art.Letters[Sheet], LetterVertices[Sheet], ESlateBatchDrawFlag::TileU);
}

void FFXMenuPainter::ScrollingText(const FString& String, FVector2f Position, const FFXTextStyle& Style, float MaxWidth, double Seconds)
{
    const float Width = FFXMenuFont(Art).WidthOf(String, Style);
    if (Width <= MaxWidth)
    {
        Text(String, Position, Style);
        return;
    }

    const float Height = FFXMenuFont::CellHeight * Style.Scale.Y;
    PushClip(Box(Position.X - TextOverhang, Position.Y - Height / 2.0f, MaxWidth + 2.0f * TextOverhang, Height));
    Text(String, FVector2f(Position.X - FFXMenuMotion::TextScrolled(Seconds, Width - MaxWidth), Position.Y), Style);
    PopClip();
}

void FFXMenuPainter::PushClip(const FBox2f& Area)
{
    Elements.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(Area.GetSize(), FSlateLayoutTransform(Area.Min))));
}

void FFXMenuPainter::PopClip()
{
    Elements.PopClip();
}

void FFXMenuPainter::AddLetters(const TArray<FSlateBrush>& Letters, const FString& String, FVector2f TopLeft, const FFXTextStyle& Style, FColor Top, FColor Bottom, FVertices (&Sheets)[FFXMenuFont::SheetCount]) const
{
    const FFXMenuFont Font(Art);
    // Bot: The colour changes over the capitals only.
    const TPair<float, FColor> Rows[] = {
        {0.0f, Faded(Top, 1.0f)}, {FFXMenuFont::CapitalsTop, Faded(Top, 1.0f)},
        {FFXMenuFont::CapitalsBottom, Faded(Bottom, 1.0f)}, {FFXMenuFont::CellHeight, Faded(Bottom, 1.0f)}};
    const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();

    for (int32 Pass = 0; Pass < LetterPasses; ++Pass)
    {
        float X = TopLeft.X - FFXMenuFont::LetterMargin * Style.Scale.X;
        for (const TCHAR Each : String)
        {
            const int32 Letter = FFXMenuFont::LetterOf(Each);
            const FBox2f UV = Letters[Letter].GetUVRegion();
            const float Width = Letters[Letter].ImageSize.X * Style.Scale.X;
            FVertices& Sheet = Sheets[Letter % FFXMenuFont::SheetCount];
            for (int32 Row = 0; Row < UE_ARRAY_COUNT(Rows); ++Row)
            {
                const float Y = TopLeft.Y + Rows[Row].Key * Style.Scale.Y;
                const float V = FMath::Lerp(UV.Min.Y, UV.Max.Y, Rows[Row].Key / FFXMenuFont::CellHeight);
                const SlateIndex First = Sheet.Vertices.Num();
                Sheet.Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X, Y), FVector2f(UV.Min.X, V), Rows[Row].Value));
                Sheet.Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(X + Width, Y), FVector2f(UV.Max.X, V), Rows[Row].Value));
                if (Row > 0) Sheet.Indexes.Append({First - 2, First - 1, First, First, First - 1, First + 1});
            }
            X += Font.WidthOf(Each, Style);
        }
    }
}

void FFXMenuPainter::EngineText(const FString& String, float X, float MiddleY, const FFXTextStyle& Style)
{
    const FSlateFontInfo Font = FFXMenuFont::EngineFont(Style);
    const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const float Baseline = Measure->GetMaxCharacterHeight(Font) + Measure->GetBaseline(Font);
    const float Y = MiddleY + FFXMenuFont::CapitalHeight(Style) / 2.0f - Baseline;
    const FVector2f Size = FVector2f(Measure->Measure(String, Font));
    const TPair<FVector2f, FColor> Copies[] = {{DropShadow[0], Style.Shadow}, {FVector2f::ZeroVector, Style.Top}};
    for (const TPair<FVector2f, FColor>& Copy : Copies)
    {
        FSlateDrawElement::MakeText(Elements, Layer++, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(X, Y) + Copy.Key)),
            String, Font, ESlateDrawEffect::None, FLinearColor(Faded(Copy.Value, 1.0f)));
    }
}

FVector2f FFXMenuPainter::Size() const
{
    return FVector2f(Geometry.GetLocalSize());
}

void FFXMenuPainter::Blur(float Radius)
{
    // Bot: The blur runs on the picture at half its size.
    constexpr int32 Downsampling = 2;
    const FSlateRect Bounds = Geometry.GetRenderBoundingRect();
    const FVector2f Pixels = FVector2f(Bounds.GetSize());
    const float Strength = FMath::Max(0.5f, Radius * Pixels.Y / Size().Y / Downsampling);
    // Bot: The kernel has to be odd.
    const int32 Kernel = FMath::CeilToInt32(Strength * 3.0f) | 1;
    FSlateDrawElement::MakePostProcessBlur(Elements, Layer++, FPaintGeometry(Bounds.GetTopLeft(), Bounds.GetSize(), Geometry.GetAccumulatedLayoutTransform().GetScale()),
        FVector4f(Kernel, Strength, FMath::RoundToFloat(Pixels.X / Downsampling), FMath::RoundToFloat(Pixels.Y / Downsampling)), Downsampling);
}
