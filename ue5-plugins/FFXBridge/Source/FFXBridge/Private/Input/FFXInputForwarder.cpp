#include "Input/FFXInputForwarder.h"

#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Input/FFXKeyboardCodes.h"

namespace
{
    struct FPadButtonKey
    {
        FKey Key;
        EFFXInputButton Button;
    };

    const FPadButtonKey PadButtons[] = {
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
}

bool FFXInputForwarder::Open()
{
    bIsConnected = Writer.Open();
    return bIsConnected;
}

void FFXInputForwarder::Close()
{
    Writer.Close();
    bIsConnected = false;
}

void FFXInputForwarder::Update(APlayerController* PC, TConstArrayView<FKey> WithheldKeys)
{
    if (!bIsConnected || !PC || !PC->PlayerInput)
        return;

    const UPlayerInput& Input = *PC->PlayerInput;
    FFXInputState State;

    // Bot: Raw values, which update as input events arrive; a key's down state only updates when the PlayerController
    // ticks, after FFX's frame has been released.
    const auto IsForwarded = [&](const FKey& Key)
    {
        return Input.GetRawKeyValue(Key) != 0.0f && !WithheldKeys.Contains(Key);
    };

    for (const FPadButtonKey& Each : PadButtons)
    {
        if (IsForwarded(Each.Key)) State.PressButton(Each.Button);
    }

    // Bot: Processed values carry UE5's axis dead zone (Project Settings > Input), standing in for the one FFX's own stick
    // read applies. UE5's stick Y is +1 up, FFX's -1 up.
    State.SetStick(EFFXStickAxis::LeftX, Input.GetKeyValue(EKeys::Gamepad_LeftX));
    State.SetStick(EFFXStickAxis::LeftY, -Input.GetKeyValue(EKeys::Gamepad_LeftY));
    State.SetStick(EFFXStickAxis::RightX, Input.GetKeyValue(EKeys::Gamepad_RightX));
    State.SetStick(EFFXStickAxis::RightY, -Input.GetKeyValue(EKeys::Gamepad_RightY));

    for (const FFXKeyboardCode& Each : FFXKeyboardCodes::All())
    {
        if (IsForwarded(Each.Key)) State.PressKey(Each.Code - FFXKeyboardCodes::First);
    }

    Writer.Write(State);
}
