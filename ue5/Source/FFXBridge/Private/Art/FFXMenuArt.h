#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FFXMenuArt.generated.h"

class FFXDataArchive;
class UUserWidget;

// Bot: FFX's own menu pictures and font, cut from the sheets in the player's install the first time a menu opens. They live
// in memory only: FFX's art is never saved or shipped. A picture that couldn't be read is logged and draws nothing.
UCLASS()
class UFFXMenuArt : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    static const UFFXMenuArt& Of(const UUserWidget& Widget);

    UPROPERTY()
    FSlateBrush Background;

    UPROPERTY()
    FSlateBrush Cursor;

    UPROPERTY()
    FSlateBrush LeftArrow;

    UPROPERTY()
    FSlateBrush RightArrow;

    // Bot: Behind a row's number.
    UPROPERTY()
    FSlateBrush NumberDisc;

    UPROPERTY()
    FSlateBrush TabUnderline;

    UPROPERTY()
    FSlateBrush TabDivider;

    UPROPERTY()
    FSlateBrush TabMarble;

    UPROPERTY()
    FSlateBrush HelpLabel;

    UPROPERTY()
    FSlateBrush HelpStrip;

    UPROPERTY()
    FSlateBrush SliderTrack;

    UPROPERTY()
    FSlateBrush SliderFill;

    UPROPERTY()
    FSlateBrush SliderFrame;

    UPROPERTY()
    FSlateBrush SelectedKey;

    // Bot: The bar behind the title screen's New Game and Load.
    UPROPERTY()
    FSlateBrush TitleBar;

    // Bot: In the font's own order, as Shadows and LetterWidths are.
    UPROPERTY()
    TArray<FSlateBrush> Letters;

    UPROPERTY()
    TArray<FSlateBrush> Shadows;

    TArray<uint8> LetterWidths;

private:
    void Load();
    void LoadMenus(const FFXDataArchive& Archive);
    void LoadFont(const FFXDataArchive& Archive);

    bool bLoaded = false;
};
