#include "Input/FFXKeyboardCodes.h"

TConstArrayView<FFXKeyboardCode> FFXKeyboardCodes::All()
{
    static const TArray<FFXKeyboardCode> Codes = []
    {
        TArray<FFXKeyboardCode> Built;
        const FKey Letters[] = {
            EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::K,
            EKeys::L, EKeys::M, EKeys::N, EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T, EKeys::U, EKeys::V,
            EKeys::W, EKeys::X, EKeys::Y, EKeys::Z};
        const FKey Digits[] = {
            EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight,
            EKeys::Nine, EKeys::Zero};
        const FKey FunctionKeys[] = {
            EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4, EKeys::F5, EKeys::F6, EKeys::F7, EKeys::F8, EKeys::F9,
            EKeys::F10, EKeys::F11, EKeys::F12};
        const FKey NumPadDigits[] = {
            EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
            EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine, EKeys::NumPadZero};

        const auto AddRun = [&Built](int32 FirstCode, TConstArrayView<FKey> Keys)
        {
            for (int32 Index = 0; Index < Keys.Num(); ++Index) Built.Add({Keys[Index], FirstCode + Index});
        };
        AddRun(0x1C, Letters);
        AddRun(0x36, Digits);
        AddRun(0x41, FunctionKeys);
        AddRun(0x4D, {
            EKeys::Enter, EKeys::BackSpace, EKeys::Tab, EKeys::SpaceBar, EKeys::Hyphen, EKeys::Equals,
            EKeys::LeftBracket, EKeys::RightBracket, EKeys::Backslash, EKeys::Semicolon, EKeys::Apostrophe,
            EKeys::Comma, EKeys::Period, EKeys::Slash, EKeys::Left, EKeys::Right, EKeys::Up, EKeys::Down,
            EKeys::Home, EKeys::End, EKeys::PageUp, EKeys::PageDown, EKeys::Insert, EKeys::Delete});
        AddRun(0x65, NumPadDigits);
        AddRun(0x6F, {EKeys::Divide, EKeys::Multiply, EKeys::Subtract, EKeys::Add});
        AddRun(0x74, {
            EKeys::Decimal, EKeys::LeftControl, EKeys::LeftShift, EKeys::LeftAlt, EKeys::RightControl,
            EKeys::RightShift, EKeys::RightAlt, EKeys::Tilde});
        return Built;
    }();
    return Codes;
}

FKey FFXKeyboardCodes::KeyOf(int32 Code)
{
    const FFXKeyboardCode* Found = All().FindByPredicate([Code](const FFXKeyboardCode& Each) { return Each.Code == Code; });
    return Found ? Found->Key : EKeys::Invalid;
}

int32 FFXKeyboardCodes::CodeOf(const FKey& Key)
{
    const FFXKeyboardCode* Found = All().FindByPredicate([&Key](const FFXKeyboardCode& Each) { return Each.Key == Key; });
    return Found ? Found->Code : INDEX_NONE;
}
