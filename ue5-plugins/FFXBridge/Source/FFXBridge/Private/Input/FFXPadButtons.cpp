#include "Input/FFXPadButtons.h"

TConstArrayView<FFXPadButtonKey> FFXPadButtons::All()
{
    static const FFXPadButtonKey Buttons[] = {
        {EKeys::Gamepad_FaceButton_Left, EFFXInputButton::Square},
        {EKeys::Gamepad_FaceButton_Bottom, EFFXInputButton::Cross},
        {EKeys::Gamepad_FaceButton_Right, EFFXInputButton::Circle},
        {EKeys::Gamepad_FaceButton_Top, EFFXInputButton::Triangle},
        {EKeys::Gamepad_LeftShoulder, EFFXInputButton::L1},
        {EKeys::Gamepad_RightShoulder, EFFXInputButton::R1},
        {EKeys::Gamepad_LeftTrigger, EFFXInputButton::L2},
        {EKeys::Gamepad_RightTrigger, EFFXInputButton::R2},
        {EKeys::Gamepad_Special_Left, EFFXInputButton::Select},
        {EKeys::Gamepad_Special_Right, EFFXInputButton::Start},
        {EKeys::Gamepad_LeftThumbstick, EFFXInputButton::L3},
        {EKeys::Gamepad_RightThumbstick, EFFXInputButton::R3},
        {EKeys::Gamepad_DPad_Up, EFFXInputButton::DPadUp},
        {EKeys::Gamepad_DPad_Right, EFFXInputButton::DPadRight},
        {EKeys::Gamepad_DPad_Down, EFFXInputButton::DPadDown},
        {EKeys::Gamepad_DPad_Left, EFFXInputButton::DPadLeft},
    };
    return Buttons;
}

FKey FFXPadButtons::KeyOf(int32 Semantic)
{
    const FFXPadButtonKey* Found = All().FindByPredicate([Semantic](const FFXPadButtonKey& Each)
    {
        return FirstSemantic + static_cast<int32>(Each.Button) == Semantic;
    });
    return Found ? Found->Key : EKeys::Invalid;
}

int32 FFXPadButtons::SemanticOf(const FKey& Key)
{
    const FFXPadButtonKey* Found = All().FindByPredicate([&Key](const FFXPadButtonKey& Each) { return Each.Key == Key; });
    return Found ? FirstSemantic + static_cast<int32>(Found->Button) : INDEX_NONE;
}
