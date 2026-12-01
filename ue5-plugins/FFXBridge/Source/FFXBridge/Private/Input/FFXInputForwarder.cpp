#include "Input/FFXInputForwarder.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"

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

void FFXInputForwarder::Update(APlayerController* PC, bool bSendStart)
{
    if (!bIsConnected || !PC || !PC->PlayerInput)
        return;

    const UPlayerInput& Input = *PC->PlayerInput;
    FFXInputState State;

    // Bot: Raw values, which update as input events arrive; a key's down state only updates when the PlayerController
    // ticks, after FFX's frame has been released.
    auto IsDown = [&](const FKey& Key)
    {
        return Input.GetRawKeyValue(Key) != 0.0f;
    };

    // KeyboardKeys is checked in addition to GamepadKey, never in place of it, so a real
    // gamepad and keyboard both work at once.
    auto SetBtn = [&](EFFXInputButton Button, const FKey& GamepadKey, std::initializer_list<FKey> KeyboardKeys)
    {
        bool bDown = IsDown(GamepadKey);
        for (const FKey& Key : KeyboardKeys)
        {
            if (Key.IsValid() && IsDown(Key))
            {
                bDown = true;
                break;
            }
        }
        State.SetButton(Button, bDown);
    };

    SetBtn(EFFXInputButton::Cross, EKeys::Gamepad_FaceButton_Bottom, {EKeys::Enter, EKeys::E});
    SetBtn(EFFXInputButton::Circle, EKeys::Gamepad_FaceButton_Right, {EKeys::BackSpace, EKeys::B});
    SetBtn(EFFXInputButton::Square, EKeys::Gamepad_FaceButton_Left, {EKeys::R});
    SetBtn(EFFXInputButton::Triangle, EKeys::Gamepad_FaceButton_Top, {EKeys::SpaceBar, EKeys::I});
    SetBtn(EFFXInputButton::L1, EKeys::Gamepad_LeftShoulder, {EKeys::Q});
    SetBtn(EFFXInputButton::R1, EKeys::Gamepad_RightShoulder, {});
    SetBtn(EFFXInputButton::Select, EKeys::Gamepad_Special_Left, {EKeys::X});
    if (bSendStart) SetBtn(EFFXInputButton::Start, EKeys::Gamepad_Special_Right, {EKeys::Z});
    SetBtn(EFFXInputButton::L3, EKeys::Gamepad_LeftThumbstick, {});
    SetBtn(EFFXInputButton::R3, EKeys::Gamepad_RightThumbstick, {});
    // Keyboard movement maps to the d-pad (digital), not the stick - this is what most PS2-era
    // menus/fields actually read, and it avoids synthesizing a fake analog value from a key
    // that's fundamentally either-on-or-off.
    SetBtn(EFFXInputButton::DPadUp, EKeys::Gamepad_DPad_Up, {EKeys::W, EKeys::Up});
    SetBtn(EFFXInputButton::DPadRight, EKeys::Gamepad_DPad_Right, {EKeys::D, EKeys::Right});
    SetBtn(EFFXInputButton::DPadDown, EKeys::Gamepad_DPad_Down, {EKeys::S, EKeys::Down});
    SetBtn(EFFXInputButton::DPadLeft, EKeys::Gamepad_DPad_Left, {EKeys::A, EKeys::Left});

    float LeftTrigger = Input.GetRawKeyValue(EKeys::Gamepad_LeftTriggerAxis);
    float RightTrigger = Input.GetRawKeyValue(EKeys::Gamepad_RightTriggerAxis);
    State.SetButton(EFFXInputButton::L2, LeftTrigger > 0.3f);
    State.SetButton(EFFXInputButton::R2, RightTrigger > 0.3f);

    Writer.Write(State);
}
