#include "Menu/FFXSettingsList.h"

#include "Art/FFXMenuMotion.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/CanvasPanel.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Menu/FFXMenuPage.h"
#include "Menu/FFXText.h"

namespace
{
    constexpr double ScrollbarWidth = 13.0;
    constexpr float HeadingLeft = 215.0f;
    constexpr float ColumnHeadingY = 52.0f;
}

void UFFXSettingsList::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    Rows = WidgetTree->ConstructWidget<UScrollBox>();
    const FSlateNoResource Nothing;
    Rows->SetWidgetStyle(FScrollBoxStyle().SetTopShadowBrush(Nothing).SetBottomShadowBrush(Nothing).SetLeftShadowBrush(Nothing).SetRightShadowBrush(Nothing));

    const FSlateColorBrush Track(FLinearColor::FromSRGBColor(FColor(18, 18, 22)));
    const FSlateRoundedBoxBrush Thumb(FLinearColor::FromSRGBColor(FColor(146, 143, 188)), 0.0f, FLinearColor::Black, 2.0f);
    Rows->SetWidgetBarStyle(FScrollBarStyle().SetVerticalBackgroundImage(Track).SetVerticalTopSlotImage(Nothing).SetVerticalBottomSlotImage(Nothing)
        .SetNormalThumbImage(Thumb).SetHoveredThumbImage(Thumb).SetDraggedThumbImage(Thumb));
    Rows->SetScrollbarThickness(FVector2D(ScrollbarWidth));
    Rows->SetScrollbarPadding(FMargin(0.0f));
    Rows->SetAllowOverscroll(false);
    WidgetTree->RootWidget = Rows;
}

void UFFXSettingsList::Clear()
{
    Rows->ClearChildren();
}

void UFFXSettingsList::AddRow(UFFXSettingRow& Row)
{
    Add(Row);
}

void UFFXSettingsList::AddHeading(const FText& Heading, float Scale)
{
    USizeBox* Row = WidgetTree->ConstructWidget<USizeBox>();
    Row->SetHeightOverride(UFFXSettingRow::Pitch);
    USizeBoxSlot* TextSlot = Cast<USizeBoxSlot>(Row->SetContent(UFFXText::Make(*this, FFXTextStyle::List().Scaled(Scale), Heading)));
    TextSlot->SetHorizontalAlignment(HAlign_Left);
    TextSlot->SetVerticalAlignment(VAlign_Center);
    TextSlot->SetPadding(FMargin(HeadingLeft, 0.0f, 0.0f, 0.0f));
    Add(*Row);
}

void UFFXSettingsList::AddColumnHeadings(TConstArrayView<FText> Columns)
{
    UCanvasPanel* Headings = WidgetTree->ConstructWidget<UCanvasPanel>();
    for (int32 Column = 0; Column < Columns.Num(); ++Column)
    {
        UFFXText* Heading = UFFXText::Make(*this, FFXTextStyle::List().Scaled(0.85f), Columns[Column]);
        const FVector2D Middle(UFFXSettingRow::KeyColumnX(Column, Columns.Num()), ColumnHeadingY);
        FFXMenuPage::Place(*Headings, *Heading, Middle, FVector2D::ZeroVector, FVector2D(0.5, 0.5));
    }

    USizeBox* Row = WidgetTree->ConstructWidget<USizeBox>();
    Row->SetHeightOverride(UFFXSettingRow::Pitch);
    Row->SetWidthOverride(Size.X - ScrollbarWidth);
    Row->SetContent(Headings);
    Add(*Row);
}

void UFFXSettingsList::Add(UWidget& Row)
{
    UScrollBoxSlot* Place = Cast<UScrollBoxSlot>(Rows->AddChild(&Row));
    Place->SetHorizontalAlignment(HAlign_Left);
    Place->SetPadding(FMargin(0.0f, Rows->GetChildrenCount() == 1 ? AboveRows : 0.0f, 0.0f, 0.0f));
}

void UFFXSettingsList::Unfold()
{
    UnfoldStart = FFXMenuMotion::Now();
    ShowUnfolded(0.0f);
}

void UFFXSettingsList::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!UnfoldStart) return;
    const float Unfolded = FFXMenuMotion::Unfolded(FFXMenuMotion::Now() - *UnfoldStart);
    ShowUnfolded(Unfolded);
    if (Unfolded >= 1.0f) UnfoldStart.Reset();
}

void UFFXSettingsList::ShowUnfolded(float Unfolded)
{
    for (int32 Index = 0; Index < Rows->GetChildrenCount(); ++Index)
    {
        UWidget* Row = Rows->GetChildAt(Index);
        Row->SetRenderTranslation(FVector2D(0.0, Index * UFFXSettingRow::Pitch * (Unfolded - 1.0f)));
        Row->SetRenderOpacity(Unfolded);
        if (UFFXSettingRow* Setting = Cast<UFFXSettingRow>(Row)) Setting->SetCursorShown(Unfolded >= 1.0f);
    }
}
