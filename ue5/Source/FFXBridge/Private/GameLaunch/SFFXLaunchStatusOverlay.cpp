#include "GameLaunch/SFFXLaunchStatusOverlay.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

void SFFXLaunchStatusOverlay::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SNew(SBorder)
        .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor::Black)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [
            SNew(SBox)
            .MaxDesiredWidth(1100.0f)
            [
                SNew(STextBlock)
                .Text(InArgs._Message)
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 22))
                .ColorAndOpacity(FLinearColor(0.85f, 0.88f, 0.92f))
                .Justification(ETextJustify::Center)
                .AutoWrapText(true)
                .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
            ]
        ]
    ];
}
