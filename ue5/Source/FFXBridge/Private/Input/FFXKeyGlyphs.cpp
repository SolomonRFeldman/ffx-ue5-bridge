#include "Input/FFXKeyGlyphs.h"

#include "Art/FFXArtSheet.h"
#include "FFXControllerModels.h"
#include "GameLaunch/FFXDataArchive.h"
#include "GameLaunch/FFXInstallLocator.h"
#include "Input/FFXKeyNames.h"

namespace
{
    constexpr const TCHAR* KeyboardSheet = TEXT("ffx_data/gamedata/ps3data/menu/d3d11/keyboard_icon.dds.phyre");
    constexpr const TCHAR* PadSheet = TEXT("ffx_data/gamedata/ps3data/menu/d3d11/pad_icon.dds.phyre");
    constexpr const TCHAR* IconSheet = TEXT("ffx_data/gamedata/ps3data/menu/d3d11/icon.dds.phyre");
    const FIntPoint KeySheetSize(408, 272);
    const FIntPoint IconSheetSize(1024, 512);

    constexpr int32 CellLength = 34;
    constexpr int32 CellsAcross = 12;
    constexpr float GlyphHeight = UFFXKeyGlyphs::Height;
    // Bot: The PlayStation buttons are drawn larger than the others; this brings them level.
    constexpr float PlayStationScale = 0.8f;

    // Bot: Drawn at most GlyphHeight tall, and never larger than the sheet's own pixels times Scale.
    FSlateBrush CutGlyph(const FFXArtSheet& Sheet, const FIntRect& Rect, float Scale = 1.0f)
    {
        FSlateBrush Glyph = Sheet.Cut(Rect);
        Glyph.ImageSize = FVector2f(Rect.Size()) * FMath::Min(Scale, GlyphHeight / Rect.Height());
        return Glyph;
    }

    FSlateBrush CutCell(const FFXArtSheet& Sheet, int32 Cell)
    {
        const FIntPoint Corner = FIntPoint(Cell % CellsAcross, Cell / CellsAcross) * CellLength;
        return CutGlyph(Sheet, FIntRect(Corner, Corner + FIntPoint(CellLength)));
    }

    void CutCells(const FFXArtSheet& Sheet, TConstArrayView<TPair<FKey, int32>> Cells, TMap<FKey, FSlateBrush>& OutGlyphs)
    {
        for (const TPair<FKey, int32>& Each : Cells) OutGlyphs.Add(Each.Key, CutCell(Sheet, Each.Value));
    }
}

const FSlateBrush* UFFXKeyGlyphs::Find(const FKey& Key)
{
    if (!bLoaded) Load();
    if (!Key.IsGamepadKey()) return Keyboard.Find(Key);
    if (Key == EKeys::Gamepad_LeftTriggerAxis) return Find(EKeys::Gamepad_LeftTrigger);
    if (Key == EKeys::Gamepad_RightTriggerAxis) return Find(EKeys::Gamepad_RightTrigger);

    const FName Controller = FFXKeyNames::ControllerUsedLast();
    if (Controller == FFXControllerModels::DualSense || Controller == FFXControllerModels::DualShock4) return PlayStation.Find(Key);
    if (Controller == FFXControllerModels::SwitchPro) return Switch.Find(Key);
    return Xbox.Find(Key);
}

void UFFXKeyGlyphs::Load()
{
    bLoaded = true;
    const TUniquePtr<FFXDataArchive> Archive = FFXInstallLocator::OpenDataArchive();
    if (!Archive) return;
    LoadKeyboard(*Archive);
    LoadPads(*Archive);
    LoadPlayStation(*Archive);
}

void UFFXKeyGlyphs::LoadKeyboard(const FFXDataArchive& Archive)
{
    const TOptional<FFXArtSheet> Sheet = FFXArtSheet::Read(Archive, KeyboardSheet, KeySheetSize);
    if (!Sheet) return;

    // Bot: In the sheet's order, a cell each.
    const FKey InOrder[] = {
        EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::K, EKeys::L,
        EKeys::M, EKeys::N, EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T, EKeys::U, EKeys::V, EKeys::W, EKeys::X,
        EKeys::Y, EKeys::Z, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven,
        EKeys::Eight, EKeys::Nine, EKeys::Zero,
        EKeys::Escape, EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4, EKeys::F5, EKeys::F6, EKeys::F7, EKeys::F8, EKeys::F9,
        EKeys::F10, EKeys::F11,
        EKeys::F12, EKeys::Enter, EKeys::BackSpace, EKeys::Tab, EKeys::SpaceBar, EKeys::Hyphen, EKeys::Equals,
        EKeys::LeftBracket, EKeys::RightBracket, EKeys::Backslash, EKeys::Semicolon, EKeys::Apostrophe,
        EKeys::Comma, EKeys::Period, EKeys::Slash, EKeys::Left, EKeys::Right, EKeys::Up, EKeys::Down, EKeys::Home, EKeys::End,
        EKeys::PageUp, EKeys::PageDown, EKeys::Insert,
        EKeys::Delete, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
        EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine, EKeys::NumPadZero, EKeys::Divide,
        EKeys::Multiply, EKeys::Subtract, EKeys::Add, EKeys::Decimal, EKeys::LeftShift, EKeys::LeftControl, EKeys::LeftAlt,
        EKeys::LeftMouseButton, EKeys::MiddleMouseButton, EKeys::RightMouseButton};
    for (int32 Cell = 0; Cell < UE_ARRAY_COUNT(InOrder); ++Cell) Keyboard.Add(InOrder[Cell], CutCell(*Sheet, Cell));

    // Bot: FFX draws a left and a right one alike.
    const TPair<FKey, FKey> Twins[] = {
        {EKeys::RightShift, EKeys::LeftShift}, {EKeys::RightControl, EKeys::LeftControl}, {EKeys::RightAlt, EKeys::LeftAlt}};
    for (const TPair<FKey, FKey>& Each : Twins)
    {
        const FSlateBrush Left = Keyboard[Each.Value];
        Keyboard.Add(Each.Key, Left);
    }
}

void UFFXKeyGlyphs::LoadPads(const FFXDataArchive& Archive)
{
    const TOptional<FFXArtSheet> Sheet = FFXArtSheet::Read(Archive, PadSheet, KeySheetSize);
    if (!Sheet) return;

    CutCells(*Sheet, {
        {EKeys::Gamepad_FaceButton_Left, 0},
        {EKeys::Gamepad_FaceButton_Bottom, 1},
        {EKeys::Gamepad_FaceButton_Right, 2},
        {EKeys::Gamepad_FaceButton_Top, 3},
        {EKeys::Gamepad_LeftShoulder, 4},
        {EKeys::Gamepad_RightShoulder, 5},
        {EKeys::Gamepad_LeftTrigger, 6},
        {EKeys::Gamepad_RightTrigger, 7},
        {EKeys::Gamepad_Special_Left, 8},
        {EKeys::Gamepad_Special_Right, 9},
        {EKeys::Gamepad_LeftThumbstick, 10},
        {EKeys::Gamepad_RightThumbstick, 11}}, Xbox);

    // Bot: The same letters, where Nintendo prints them.
    CutCells(*Sheet, {
        {EKeys::Gamepad_FaceButton_Top, 0},
        {EKeys::Gamepad_FaceButton_Right, 1},
        {EKeys::Gamepad_FaceButton_Bottom, 2},
        {EKeys::Gamepad_FaceButton_Left, 3}}, Switch);

    for (TMap<FKey, FSlateBrush>* Each : {&Xbox, &PlayStation, &Switch})
    {
        CutCells(*Sheet, {
            {EKeys::Gamepad_DPad_Up, 12},
            {EKeys::Gamepad_DPad_Right, 13},
            {EKeys::Gamepad_DPad_Down, 14},
            {EKeys::Gamepad_DPad_Left, 15},
            {EKeys::Gamepad_Left2D, 48},
            {EKeys::Gamepad_Right2D, 49}}, *Each);
    }
}

void UFFXKeyGlyphs::LoadPlayStation(const FFXDataArchive& Archive)
{
    const TOptional<FFXArtSheet> Sheet = FFXArtSheet::Read(Archive, IconSheet, IconSheetSize);
    if (!Sheet) return;

    const TPair<FKey, FIntRect> Buttons[] = {
        {EKeys::Gamepad_FaceButton_Top, FIntRect(0, 224, 44, 268)},
        {EKeys::Gamepad_FaceButton_Right, FIntRect(96, 224, 140, 268)},
        {EKeys::Gamepad_FaceButton_Bottom, FIntRect(193, 224, 237, 268)},
        {EKeys::Gamepad_FaceButton_Left, FIntRect(289, 224, 333, 268)},
        {EKeys::Gamepad_LeftShoulder, FIntRect(511, 223, 560, 256)},
        {EKeys::Gamepad_LeftTrigger, FIntRect(608, 223, 657, 256)},
        {EKeys::Gamepad_RightShoulder, FIntRect(704, 223, 752, 256)},
        {EKeys::Gamepad_RightTrigger, FIntRect(800, 223, 849, 256)},
        {EKeys::Gamepad_Special_Right, FIntRect(195, 298, 288, 356)}};
    for (const TPair<FKey, FIntRect>& Each : Buttons) PlayStation.Add(Each.Key, CutGlyph(*Sheet, Each.Value, PlayStationScale));
}
