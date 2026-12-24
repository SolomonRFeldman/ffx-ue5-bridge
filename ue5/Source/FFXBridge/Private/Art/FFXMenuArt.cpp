#include "Art/FFXMenuArt.h"

#include "Art/FFXArtSheet.h"
#include "Art/FFXMenuFont.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "GameLaunch/FFXDataArchive.h"
#include "GameLaunch/FFXInstall.h"
#include "GameLaunch/FFXInstallLocator.h"

namespace
{
    // Bot: Every character FFX's font draws that ours need.
    constexpr int32 LetterCount = 94;
    constexpr int32 LetterSheets = 2;
    constexpr int32 LettersAcross = 9;
    const FIntPoint LetterCell(56, 79);
    const FIntPoint LetterSheetSize(512, 1024);
    constexpr int64 LetterWidthsStart = 0x40;

    FString SheetPath(const TCHAR* Name)
    {
        return FString::Printf(TEXT("ffx_data/gamedata/ps3data/%s.dds.phyre"), Name);
    }

    TArray<FSlateBrush> CutLetters(const FFXDataArchive& Archive, const TCHAR* Sheet)
    {
        TArray<FFXArtSheet> Sheets;
        for (int32 Index = 0; Index < LetterSheets; ++Index)
        {
            const FString Name = SheetPath(*FString::Printf(TEXT("menu_us/base_ftc/d3d11/%s_0_%d"), Sheet, Index));
            TOptional<FFXArtSheet> Read = FFXArtSheet::Read(Archive, Name, LetterSheetSize, true);
            if (!Read) return {};
            Sheets.Add(MoveTemp(*Read));
        }

        // Bot: The sheets take the letters in turn.
        TArray<FSlateBrush> Letters;
        for (int32 Letter = 0; Letter < LetterCount; ++Letter)
        {
            const int32 Cell = Letter / LetterSheets;
            const FIntPoint Corner = FIntPoint(Cell % LettersAcross, Cell / LettersAcross) * LetterCell - FIntPoint(FFXMenuFont::LetterMargin, 0);
            Letters.Add(Sheets[Letter % LetterSheets].CutWhole(FIntRect(Corner, Corner + LetterCell)));
        }
        return Letters;
    }
}

const UFFXMenuArt& UFFXMenuArt::Of(const UUserWidget& Widget)
{
    UFFXMenuArt* Art = UGameInstance::GetSubsystem<UFFXMenuArt>(Widget.GetGameInstance());
    if (!Art->bLoaded) Art->Load();
    return *Art;
}

void UFFXMenuArt::Load()
{
    bLoaded = true;
    const TUniquePtr<FFXDataArchive> Archive = FFXDataArchive::Open(FFXInstallLocator::Locate().DataArchive());
    if (!Archive) return;
    LoadMenus(*Archive);
    LoadFont(*Archive);
}

void UFFXMenuArt::LoadMenus(const FFXDataArchive& Archive)
{
    const auto Sheet = [&Archive](const TCHAR* Name, FIntPoint Size) { return FFXArtSheet::Read(Archive, SheetPath(Name), Size); };

    if (const TOptional<FFXArtSheet> Stone = Sheet(TEXT("menu/d3d11/ffx_bg"), {2048, 1024})) Background = Stone->Cut(FIntRect(0, 0, 1920, 1024));
    if (const TOptional<FFXArtSheet> Marble = Sheet(TEXT("menu/d3d11/stonetexture"), {256, 256})) TabMarble = Marble->Cut(FIntRect(0, 60, 256, 117));
    if (const TOptional<FFXArtSheet> Title = Sheet(TEXT("map/titl/titl00/2d/tex/d3d11/0_13_512_448_0"), {2048, 2048}))
    {
        TitleBar = Title->Cut(FIntRect(1547, 1409, 1813, 1522));
    }
    if (const TOptional<FFXArtSheet> Window = Sheet(TEXT("menu_us/d3d11/meswin"), {1024, 1024}))
    {
        Cursor = Window->Cut(FIntRect(2, 778, 72, 826));
        LeftArrow = Window->Cut(FIntRect(776, 624, 878, 692));
        RightArrow = Window->Cut(FIntRect(24, 696, 124, 764));
        NumberDisc = Window->Cut(FIntRect(496, 602, 576, 680));
        TabUnderline = Window->Cut(FIntRect(0, 428, 300, 446));
        TabDivider = Window->Cut(FIntRect(832, 12, 868, 46));
        HelpLabel = Window->Cut(FIntRect(660, 955, 755, 995));
    }
    if (const TOptional<FFXArtSheet> Frames = Sheet(TEXT("menu/d3d11/battle_kuang"), {2048, 1024}))
    {
        HelpStrip = Frames->Cut(FIntRect(0, 545, 1600, 600));
        SliderTrack = Frames->Cut(FIntRect(0, 255, 432, 267));
        SliderFill = Frames->Cut(FIntRect(872, 260, 1330, 276));
        SliderFrame = Frames->Cut(FIntRect(432, 254, 866, 270));
        SelectedKey = Frames->Cut(FIntRect(1680, 0, 1721, 41));
    }
}

void UFFXMenuArt::LoadFont(const FFXDataArchive& Archive)
{
    TArray64<uint8> Metrics;
    if (!Archive.Read(TEXT("ffx_ps2/ffx/master/uspc/menu/base.ftc"), Metrics)) return;
    if (Metrics.Num() < LetterWidthsStart + LetterCount)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: FFX's font has too few letter widths."));
        return;
    }
    LetterWidths.Append(Metrics.GetData() + LetterWidthsStart, LetterCount);
    Letters = CutLetters(Archive, TEXT("font"));
    Shadows = CutLetters(Archive, TEXT("shadow"));
}
